#ifndef GOMOKU_NETWORK_MANAGER_H
#define GOMOKU_NETWORK_MANAGER_H

#include <QObject>
#include <QTcpSocket>
#include <QTimer>
#include <cstdint>
#include <vector>
#include <memory>
#include <string>

// Forward declarations
class CryptoSession;
class SessionCipher;
struct PacketHeader;

class NetworkManager : public QObject {
    Q_OBJECT

public:
    enum class State {
        Disconnected,
        Connecting,
        Handshaking,
        Connected,
        Closing
    };

    explicit NetworkManager(QObject* parent = nullptr);
    ~NetworkManager() override;

    void setServerFingerprint(const std::string& fingerprint);
    void connectToServer(const QString& host, uint16_t port);
    void disconnect();
    void sendPacket(uint16_t cmdId, const std::vector<uint8_t>& body);

    State state() const { return state_; }
    uint32_t nextSendSeqNum() const { return nextSendSeqNum_; }
    uint32_t maxAcceptedSeqNum() const { return maxAcceptedSeqNum_; }
    bool isEncrypted() const { return isEncrypted_; }

signals:
    void connected();
    void handshakeDone();
    void disconnected();
    void packetReceived(quint16 cmdId, const QByteArray& body);
    void errorOccurred(const QString& errorMsg);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError error);
    void onHeartbeat();

private:
    void processBuffer();
    bool acceptSeqNum(uint32_t seqNum);
    void processHandshakeMessage(uint16_t cmdId, const std::vector<uint8_t>& body);
    void processEncryptedMessage(uint16_t cmdId, uint32_t seqNum, const std::vector<uint8_t>& body);

    void sendRawPacket(uint16_t cmdId, const std::vector<uint8_t>& body);
    void startHandshake();
    void sendClientHello();
    void handleServerHello(const std::vector<uint8_t>& body);

    QTcpSocket* socket_;
    QTimer* heartbeatTimer_;
    State state_ = State::Disconnected;

    std::vector<uint8_t> recvBuffer_;
    uint32_t nextSendSeqNum_ = 1;
    uint32_t maxAcceptedSeqNum_ = 0;

    // Crypto
    std::unique_ptr<CryptoSession> cryptoSession_;
    std::unique_ptr<SessionCipher> cipher_;
    std::string serverFingerprint_;
    bool isEncrypted_ = false;
    std::vector<uint8_t> clientNonce_;
    std::vector<uint8_t> serverNonce_;
    std::vector<uint8_t> serverEphemeralPubKey_;
};

#endif
