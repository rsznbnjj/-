#include <QtTest>
#include <QSignalSpy>
#include "crypto/CryptoSession.h"
#include "crypto/SessionCipher.h"
#include "crypto/HandshakeCrypto.h"

class TestCryptoSession : public QObject {
    Q_OBJECT

private slots:
    void testGenerateKeyPair() {
        CryptoSession session;
        QVERIFY(session.generateKeyPair());

        auto pubKey = session.getPublicKey();
        QCOMPARE(pubKey.size(), static_cast<size_t>(65));
        QCOMPARE(pubKey[0], static_cast<uint8_t>(0x04)); // uncompressed point
    }

    void testMultipleKeyPairsUnique() {
        CryptoSession s1, s2;
        QVERIFY(s1.generateKeyPair());
        QVERIFY(s2.generateKeyPair());

        auto k1 = s1.getPublicKey();
        auto k2 = s2.getPublicKey();
        QVERIFY(k1 != k2);
    }

    void testSharedSecret() {
        CryptoSession alice, bob;
        QVERIFY(alice.generateKeyPair());
        QVERIFY(bob.generateKeyPair());

        auto alicePub = alice.getPublicKey();
        auto bobPub = bob.getPublicKey();

        auto secret1 = alice.computeSharedSecret(bobPub);
        auto secret2 = bob.computeSharedSecret(alicePub);

        QVERIFY(!secret1.empty());
        QVERIFY(!secret2.empty());
        QCOMPARE(secret1.size(), secret2.size());
        QCOMPARE(secret1, secret2);
    }

    void testSessionKeyStorage() {
        CryptoSession session;
        QVERIFY(!session.hasSessionKey());

        std::vector<uint8_t> key(32, 0xAB);
        session.setSessionKey(key);
        QVERIFY(session.hasSessionKey());
        QCOMPARE(session.sessionKey(), key);
    }
};

class TestSessionCipher : public QObject {
    Q_OBJECT

private slots:
    void testEncryptDecryptRoundtrip() {
        std::vector<uint8_t> key(32, 0xCC);
        SessionCipher cipher(key);

        std::vector<uint8_t> plaintext = {0x48, 0x65, 0x6C, 0x6C, 0x6F}; // "Hello"

        auto encrypted = cipher.encrypt(plaintext, 0x1001, 1);
        QVERIFY(!encrypted.empty());
        QCOMPARE(encrypted.size(), static_cast<size_t>(12 + plaintext.size() + 16)); // IV+ct+tag

        auto decrypted = cipher.decrypt(encrypted, 0x1001, 1);
        QCOMPARE(decrypted, plaintext);
    }

    void testDecryptWrongAAD() {
        std::vector<uint8_t> key(32, 0xDD);
        SessionCipher cipher(key);

        std::vector<uint8_t> plaintext = {0x01, 0x02, 0x03};
        auto encrypted = cipher.encrypt(plaintext, 0x1001, 5);

        // Try decrypting with wrong cmdId
        auto decrypted = cipher.decrypt(encrypted, 0x1002, 5);
        QVERIFY(decrypted.empty());

        // Try decrypting with wrong seqNum
        decrypted = cipher.decrypt(encrypted, 0x1001, 6);
        QVERIFY(decrypted.empty());
    }

    void testDecryptTamperedData() {
        std::vector<uint8_t> key(32, 0xEE);
        SessionCipher cipher(key);

        std::vector<uint8_t> plaintext = {0xAA, 0xBB, 0xCC};
        auto encrypted = cipher.encrypt(plaintext, 0x0001, 1);

        // Tamper with ciphertext
        encrypted[16] ^= 0x01;
        auto decrypted = cipher.decrypt(encrypted, 0x0001, 1);
        QVERIFY(decrypted.empty());
    }

    void testEmptyPlaintext() {
        std::vector<uint8_t> key(32, 0xFF);
        SessionCipher cipher(key);

        std::vector<uint8_t> empty;
        auto encrypted = cipher.encrypt(empty, 0x0001, 1);
        QCOMPARE(encrypted.size(), static_cast<size_t>(12 + 0 + 16)); // IV + tag only

        auto decrypted = cipher.decrypt(encrypted, 0x0001, 1);
        QVERIFY(decrypted.empty());
    }
};

class TestHandshakeCrypto : public QObject {
    Q_OBJECT

private slots:
    void testDeriveSessionKey() {
        std::vector<uint8_t> sharedSecret(32, 0x42);
        auto sessionKey = HandshakeCrypto::deriveSessionKey(sharedSecret);
        QCOMPARE(sessionKey.size(), static_cast<size_t>(32));

        // Deterministic: same input gives same output
        auto sessionKey2 = HandshakeCrypto::deriveSessionKey(sharedSecret);
        QCOMPARE(sessionKey, sessionKey2);
    }

    void testComputeProof() {
        std::vector<uint8_t> sessionKey(32, 0x42);
        std::vector<uint8_t> clientPub(65, 0x01);
        std::vector<uint8_t> serverPub(65, 0x02);
        std::vector<uint8_t> clientNonce(16, 0x03);
        std::vector<uint8_t> serverNonce(16, 0x04);

        auto proof = HandshakeCrypto::computeProof(
            sessionKey, clientPub, serverPub, clientNonce, serverNonce);

        QCOMPARE(proof.size(), static_cast<size_t>(32));

        // Deterministic
        auto proof2 = HandshakeCrypto::computeProof(
            sessionKey, clientPub, serverPub, clientNonce, serverNonce);
        QCOMPARE(proof, proof2);
    }

    void testProofChangesWithDifferentInput() {
        std::vector<uint8_t> sessionKey(32, 0x42);
        std::vector<uint8_t> clientPub(65, 0x01);
        std::vector<uint8_t> serverPub(65, 0x02);
        std::vector<uint8_t> nonce1(16, 0x03);
        std::vector<uint8_t> nonce2(16, 0x04);

        auto proof1 = HandshakeCrypto::computeProof(
            sessionKey, clientPub, serverPub, nonce1, nonce2);

        // Change server nonce
        std::vector<uint8_t> nonce2B(16, 0x05);
        auto proof2 = HandshakeCrypto::computeProof(
            sessionKey, clientPub, serverPub, nonce1, nonce2B);

        QVERIFY(proof1 != proof2);
    }

    void testGenerateNonce() {
        auto n1 = HandshakeCrypto::generateNonce(16);
        auto n2 = HandshakeCrypto::generateNonce(16);
        QCOMPARE(n1.size(), static_cast<size_t>(16));
        QCOMPARE(n2.size(), static_cast<size_t>(16));
        QVERIFY(n1 != n2); // Extremely unlikely to collide
    }

    void testKeyFingerprint() {
        std::vector<uint8_t> key(65, 0x11);
        auto fp = HandshakeCrypto::keyFingerprint(key);
        QVERIFY(fp.find("SHA256:") == 0);
        QCOMPARE(fp.size(), static_cast<size_t>(7 + 64)); // "SHA256:" + 64 hex chars
    }
};

QTEST_MAIN(TestCryptoSession)
// Individual test classes need separate compilation units
// This file runs TestCryptoSession; other classes tested via separate test executables.
#include "test_crypto.moc"
