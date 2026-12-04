#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QAtomicInteger>
#include <QHash>
#include <QJsonObject>
#include <QMutex>
#include <QSemaphore>
#include <QTcpServer>
#include <QThreadPool>

class ServerWorker;

class ChatServer : public QTcpServer
{
    Q_OBJECT
public:
    static constexpr int kMaxClients = 32;

    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool startServer(quint16 port);
    void stopServer();
    int activeWorkerCount() const;

signals:
    void logMessage(const QString &msg);
    void onlineUsersChanged(const QStringList &users);
    void activeThreadCountChanged(int count);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private slots:
    void handleJsonReceived(quint64 clientId, const QJsonObject &docObj);
    void handleClientDisconnected(quint64 clientId);

private:
    friend class ClientSessionTask;

    struct ClientEntry {
        ServerWorker *worker = nullptr;
        QString userName;
    };

    void registerWorker(quint64 clientId, ServerWorker *worker);
    void unregisterWorker(quint64 clientId);
    void sendJsonToClient(quint64 clientId, const QJsonObject &docObj);
    void broadcast(const QJsonObject &message, quint64 excludeClientId = 0);
    void broadcastUserList();
    QStringList currentOnlineUsersLocked() const;
    void handleLoginRequest(quint64 clientId, const QJsonObject &docObj);
    void handlePublicMessage(quint64 clientId, const QJsonObject &docObj);
    void handlePrivateMessage(quint64 clientId, const QJsonObject &docObj);

    QThreadPool m_threadPool;
    QSemaphore m_connectionSemaphore;
    mutable QMutex m_clientsMutex;
    QHash<quint64, ClientEntry> m_clients;
    QAtomicInteger<quint64> m_nextClientId{0};
    QAtomicInteger<int> m_activeWorkers{0};
    QAtomicInteger<bool> m_stopping{false};
};

#endif // CHATSERVER_H
