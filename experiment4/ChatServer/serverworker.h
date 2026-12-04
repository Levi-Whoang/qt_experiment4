#ifndef SERVERWORKER_H
#define SERVERWORKER_H

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QTcpSocket>

class ServerWorker : public QObject
{
    Q_OBJECT
public:
    explicit ServerWorker(quint64 clientId, QObject *parent = nullptr);
    ~ServerWorker() override;

    bool setSocketDescriptor(qintptr socketDescriptor);
    quint64 clientId() const { return m_clientId; }
    QString peerAddressString() const { return m_peerAddress; }

public slots:
    void sendJson(const QJsonObject &json);
    void disconnectFromClient();

signals:
    void jsonReceived(quint64 clientId, const QJsonObject &jsonDoc);
    void disconnectedFromClient(quint64 clientId);
    void logMessage(const QString &msg);
    void finished();

private slots:
    void onReadyRead();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    static constexpr int kMaxLineBytes = 64 * 1024;

    quint64 m_clientId;
    QTcpSocket *m_serverSocket = nullptr;
    QByteArray m_recvBuffer;
    QString m_peerAddress;
    bool m_disconnectedEmitted = false;
};

#endif // SERVERWORKER_H
