#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QByteArray>
#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

class ChatClient : public QObject
{
    Q_OBJECT
public:
    explicit ChatClient(QObject *parent = nullptr);
    ~ChatClient() override;

    void connectToServer(const QString &host, quint16 port);
    void disconnectFromHost();
    bool isConnected() const;

    void sendJson(const QJsonObject &json);
    void sendLogin(const QString &username);
    void sendMessage(const QString &text);
    void sendPrivateMessage(const QString &targetUser, const QString &text);

signals:
    void connected();
    void disconnected();
    void jsonReceived(const QJsonObject &docObj);
    void errorOccurred(const QString &reason);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError socketError);
    void onConnectTimeout();

private:
    static constexpr int kConnectTimeoutMs = 5000;
    static constexpr int kMaxLineBytes = 64 * 1024;

    QTcpSocket *m_clientSocket = nullptr;
    QTimer *m_connectTimer = nullptr;
    QByteArray m_recvBuffer;
};

#endif // CHATCLIENT_H
