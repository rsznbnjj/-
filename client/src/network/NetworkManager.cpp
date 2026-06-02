#include "NetworkManager.h"
#include "ProtocolCodec.h"
#include "crypto/CryptoSession.h"
#include "crypto/SessionCipher.h"
#include "crypto/HandshakeCrypto.h"
#include <cstring>
#include <QTimer>

// Handshake command IDs
static constexpr uint16_t CMD_CLIENT_HELLO   = 9001;
static constexpr uint16_t CMD_SERVER_HELLO   = 9002;
static constexpr uint16_t CMD_HANDSHAKE_FINISH = 9003;

NetworkManager::NetworkManager(QObject* parent)
    : QObject(parent)
    , socket_(new QTcpSocket(this))
    , heartbeatTimer_(new QTimer(this))
    , state_(State::Disconnected) {

    connect(socket_, &QTcpSocket::connected,
            this, &NetworkManager::onConnected);
    connect(socket_, &QTcpSocket::disconnected,
            this, &NetworkManager::onDisconnected);
    connect(socket_, &QTcpSocket::readyRead,
            this, &NetworkManager::onReadyRead);
    connect(socket_, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::errorOccurred),
            this, &NetworkManager::onError);

    heartbeatTimer_->setInterval(15000);
    connect(heartbeatTimer_, &QTimer::timeout,
            this, &NetworkManager::onHeartbeat);
}

NetworkManager::~NetworkManager() {
    disconnect();
}

void NetworkManager::setServerFingerprint(const std::string& fingerprint) {
    serverFingerprint_ = fingerprint;
}

void NetworkManager::connectToServer(const QString& host, uint16_t port) {
    if (state_ != State::Disconnected) return;

    state_ = State::Connecting;
    recvBuffer_.clear();
    nextSendSeqNum_ = 1;
    maxAcceptedSeqNum_ = 0;
    isEncrypted_ = false;
    cryptoSession_.reset();
    cipher_.reset();
    clientNonce_.clear();
    serverNonce_.clear();
    serverEphemeralPubKey_.clear();

    socket_->connectToHost(host, port);
}

void NetworkManager::disconnect() {
    if (state_ == State::Disconnected) return;

    state_ = State::Closing;
    heartbeatTimer_->stop();
    socket_->disconnectFromHost();
}

void NetworkManager::sendPacket(uint16_t cmdId, const std::vector<uint8_t>& body) {
    if (state_ != State::Connected && state_ != State::Handshaking) return;

    uint32_t seqNum = nextSendSeqNum_++;

    if (isEncrypted_ && cipher_) {
        std::vector<uint8_t> ciphertext = cipher_->encrypt(body, cmdId, seqNum);
        if (ciphertext.empty()) {
            emit errorOccurred("AES-GCM encryption failed");
            return;
        }
        auto packet = ProtocolCodec::encode(cmdId, seqNum, ciphertext);
        socket_->write(reinterpret_cast<const char*>(packet.data()),
                       static_cast<qint64>(packet.size()));
    } else {
        auto packet = ProtocolCodec::encode(cmdId, seqNum, body);
        socket_->write(reinterpret_cast<const char*>(packet.data()),
                       static_cast<qint64>(packet.size()));
    }
}

void NetworkManager::onConnected() {
    state_ = State::Handshaking;
    heartbeatTimer_->start();
    emit connected();

    // Qt on Windows: writing to QTcpSocket inside connected() signal handler
    // may not trigger the socket's internal write mechanisms properly.
    // Defer the handshake to the next event loop iteration.
    QTimer::singleShot(0, this, [this]() {
        startHandshake();
    });
}

void NetworkManager::onDisconnected() {
    state_ = State::Disconnected;
    heartbeatTimer_->stop();
    isEncrypted_ = false;
    cryptoSession_.reset();
    cipher_.reset();
    emit disconnected();
}

void NetworkManager::onReadyRead() {
    QByteArray data = socket_->readAll();
    recvBuffer_.insert(recvBuffer_.end(), data.begin(), data.end());
    processBuffer();
}

void NetworkManager::onError(QAbstractSocket::SocketError error) {
    (void)error;
    emit errorOccurred(socket_->errorString());
}

void NetworkManager::onHeartbeat() {
    // Don't send heartbeat during handshake - server will disconnect on cmdId=0
    if (state_ != State::Connected) return;
    sendPacket(0, std::vector<uint8_t>());
}

void NetworkManager::processBuffer() {
    while (true) {
        PacketHeader header;
        if (!ProtocolCodec::decodeHeader(recvBuffer_.data(),
                                          recvBuffer_.size(), header)) {
            break;
        }

        if (!ProtocolCodec::validateHeader(header)) {
            recvBuffer_.clear();
            emit errorOccurred("Invalid packet header");
            disconnect();
            return;
        }

        size_t totalLen = HEADER_SIZE + header.length;
        if (recvBuffer_.size() < totalLen) break;

        std::vector<uint8_t> body(recvBuffer_.begin() + HEADER_SIZE,
                                   recvBuffer_.begin() + totalLen);
        recvBuffer_.erase(recvBuffer_.begin(),
                          recvBuffer_.begin() + static_cast<ptrdiff_t>(totalLen));

        if (!acceptSeqNum(header.seqNum)) {
            emit errorOccurred("Duplicate or out-of-order seqNum");
            disconnect();
            return;
        }

        if (state_ == State::Handshaking && !isEncrypted_) {
            processHandshakeMessage(header.cmdId, body);
        } else if (isEncrypted_ && cipher_) {
            processEncryptedMessage(header.cmdId, header.seqNum, body);
        } else {
            emit packetReceived(static_cast<quint16>(header.cmdId),
                                QByteArray(reinterpret_cast<const char*>(body.data()),
                                           static_cast<int>(body.size())));
        }
    }
}

bool NetworkManager::acceptSeqNum(uint32_t seqNum) {
    int32_t diff = static_cast<int32_t>(seqNum - maxAcceptedSeqNum_);
    if (diff > 0) {
        maxAcceptedSeqNum_ = seqNum;
        return true;
    }
    return false;
}

void NetworkManager::processHandshakeMessage(uint16_t cmdId, const std::vector<uint8_t>& body) {
    if (cmdId == CMD_SERVER_HELLO) {
        handleServerHello(body);
    } else if (cmdId == 0) {
        return;
    } else {
        emit errorOccurred("Unexpected command during handshake");
        disconnect();
    }
}

void NetworkManager::processEncryptedMessage(uint16_t cmdId, uint32_t seqNum,
                                              const std::vector<uint8_t>& body) {
    std::vector<uint8_t> plaintext = cipher_->decrypt(body, cmdId, seqNum);
    if (plaintext.empty()) {
        emit errorOccurred("AES-GCM decryption failed or tampered packet");
        disconnect();
        return;
    }

    emit packetReceived(static_cast<quint16>(cmdId),
                        QByteArray(reinterpret_cast<const char*>(plaintext.data()),
                                   static_cast<int>(plaintext.size())));
}

void NetworkManager::sendRawPacket(uint16_t cmdId, const std::vector<uint8_t>& body) {
    uint32_t seqNum = nextSendSeqNum_++;
    auto packet = ProtocolCodec::encode(cmdId, seqNum, body);
    qint64 written = socket_->write(reinterpret_cast<const char*>(packet.data()),
                                   static_cast<qint64>(packet.size()));
    socket_->flush();
    if (written < 0) {
        emit errorOccurred(QString("write() failed: %1 (state=%2)")
                          .arg(socket_->errorString())
                          .arg(static_cast<int>(socket_->state())));
        disconnect();
        return;
    }
}

void NetworkManager::startHandshake() {
    cryptoSession_ = std::make_unique<CryptoSession>();
    if (!cryptoSession_->generateKeyPair()) {
        emit errorOccurred("Failed to generate ECDH key pair");
        disconnect();
        return;
    }
    sendClientHello();
}

void NetworkManager::sendClientHello() {
    std::vector<uint8_t> pubKey = cryptoSession_->getPublicKey();
    clientNonce_ = HandshakeCrypto::generateNonce(16);

    std::vector<uint8_t> body;
    uint16_t keyLen = static_cast<uint16_t>(pubKey.size());
    body.push_back(static_cast<uint8_t>(keyLen >> 8));
    body.push_back(static_cast<uint8_t>(keyLen & 0xFF));
    body.insert(body.end(), pubKey.begin(), pubKey.end());
    body.insert(body.end(), clientNonce_.begin(), clientNonce_.end());

    sendRawPacket(CMD_CLIENT_HELLO, body);
}

static uint16_t readU16BE(const uint8_t* data) {
    return static_cast<uint16_t>((data[0] << 8) | data[1]);
}

void NetworkManager::handleServerHello(const std::vector<uint8_t>& body) {
    if (body.size() < 2 + 65 + 2 + 65 + 2 + 1 + 16) {
        emit errorOccurred("ServerHello too short");
        disconnect();
        return;
    }

    const uint8_t* p = body.data();
    const uint8_t* end = body.data() + body.size();

    uint16_t ephKeyLen = readU16BE(p); p += 2;
    if (p + ephKeyLen > end) {
        emit errorOccurred("ServerHello malformed: ephemeral key");
        disconnect();
        return;
    }
    serverEphemeralPubKey_.assign(p, p + ephKeyLen);
    p += ephKeyLen;

    uint16_t servKeyLen = readU16BE(p); p += 2;
    if (p + servKeyLen > end) {
        emit errorOccurred("ServerHello malformed: server pub key");
        disconnect();
        return;
    }
    std::vector<uint8_t> serverPubKey(p, p + servKeyLen);
    p += servKeyLen;

    uint16_t sigLen = readU16BE(p); p += 2;
    if (p + sigLen + 16 != end) {
        emit errorOccurred("ServerHello malformed: signature/nonce length");
        disconnect();
        return;
    }
    std::vector<uint8_t> signature(p, p + sigLen);
    p += sigLen;

    serverNonce_.assign(p, p + 16);

    if (!serverFingerprint_.empty()) {
        std::string actualFp = HandshakeCrypto::keyFingerprint(serverPubKey);
        if (actualFp != serverFingerprint_) {
            emit errorOccurred("Server fingerprint mismatch! Expected: " +
                               QString::fromStdString(serverFingerprint_) +
                               " Got: " + QString::fromStdString(actualFp));
            disconnect();
            return;
        }
    }

    if (!HandshakeCrypto::verifyServerSignature(serverPubKey, signature,
                                                 cryptoSession_->getPublicKey(),
                                                 serverEphemeralPubKey_,
                                                 clientNonce_, serverNonce_)) {
        emit errorOccurred("Server ECDSA signature verification failed");
        disconnect();
        return;
    }

    std::vector<uint8_t> sharedSecret = cryptoSession_->computeSharedSecret(serverEphemeralPubKey_);
    if (sharedSecret.empty()) {
        emit errorOccurred("ECDH shared secret computation failed");
        disconnect();
        return;
    }

    std::vector<uint8_t> sessionKey = HandshakeCrypto::deriveSessionKey(sharedSecret);
    if (sessionKey.size() != 32) {
        emit errorOccurred("HKDF session key derivation failed");
        disconnect();
        return;
    }
    cryptoSession_->setSessionKey(sessionKey);

    std::vector<uint8_t> proof = HandshakeCrypto::computeProof(
        sessionKey,
        cryptoSession_->getPublicKey(),
        serverEphemeralPubKey_,
        clientNonce_,
        serverNonce_);

    if (proof.size() != 32) {
        emit errorOccurred("Proof computation failed");
        disconnect();
        return;
    }

    sendRawPacket(CMD_HANDSHAKE_FINISH, proof);

    cipher_ = std::make_unique<SessionCipher>(sessionKey);
    isEncrypted_ = true;
    state_ = State::Connected;

    emit handshakeDone();
}
