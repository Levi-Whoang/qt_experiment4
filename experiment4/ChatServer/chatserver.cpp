#include "chatserver.h"
#include "serverworker.h"

#include <QEventLoop>
#include <QJsonDocument>
#include <QMetaObject>
#include <QMutexLocker>
#include <QRunnable>
#include <QThread>

class ClientSessionTask : public QRunnable
{
public:
    ClientSessionTask(ChatServer *server, quint64 clientId, qintptr socketDescriptor)
        : m_server(server)
        , m_clientId(clientId)
        , m_socketDescriptor(socketDescriptor)
    {
        setAutoDelete(true);
    }

    void run() override
    {
        QEventLoop loop;
        ServerWorker worker(m_clientId);

        QObject::connect(&worker, &ServerWorker::logMessage,
                         m_server, &ChatServer::logMessage, Qt::QueuedConnection);
        QObject::connect(&worker, &ServerWorker::jsonReceived,
                         m_server, &ChatServer::handleJsonReceived, Qt::QueuedConnection);
        QObject::connect(&worker, &ServerWorker::disconnectedFromClient,
                         m_server, &ChatServer::handleClientDisconnected, Qt::QueuedConnection);
        QObject::connect(&worker, &ServerWorker::finished,
                         &loop, &QEventLoop::quit, Qt::DirectConnection);

        if (worker.setSocketDescriptor(m_socketDescriptor)) {
            m_server->registerWorker(m_clientId, &worker);
            loop.exec();
            m_server->unregisterWorker(m_clientId);
        }

        m_server->m_connectionSemaphore.release(1);
    }

private:
    ChatServer *m_server;
    quint64 m_clientId;
    qintptr m_socketDescriptor;
};

ChatServer::ChatServer(QObject *parent)
    : QTcpServer(parent)
    , m_connectionSemaphore(kMaxClients)
{
    m_threadPool.setMaxThreadCount(kMaxClients);
    m_threadPool.setExpiryTimeout(30000);
}

ChatServer::~ChatServer()
{
    stopServer();
}

bool ChatServer::startServer(quint16 port)
{
    if (isListening()) {
        return true;
    }

    if (!listen(QHostAddress::Any, port)) {
        emit logMessage(QStringLiteral("启动服务器失败（端口 %1）：%2").arg(port).arg(errorString()));
        return false;
    }

    emit logMessage(QStringLiteral("服务器已启动，监听端口 %1（线程池最大并发：%2）")
                        .arg(port)
                        .arg(m_threadPool.maxThreadCount()));
    return true;
}

void ChatServer::stopServer()
{
    if (isListening()) {
        close();
        emit logMessage(QStringLiteral("服务器已停止监听，正在断开所有在线客户端..."));
    }

    {
        QMutexLocker locker(&m_clientsMutex);
        for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
            if (it.value().worker) {
                QMetaObject::invokeMethod(it.value().worker, "disconnectFromClient",
                                          Qt::QueuedConnection);
            }
        }
    }

    m_threadPool.waitForDone(3000);

    {
        QMutexLocker locker(&m_clientsMutex);
        m_clients.clear();
    }

    emit onlineUsersChanged({});
    emit activeThreadCountChanged(0);
}

int ChatServer::activeWorkerCount() const
{
    return m_activeWorkers.loadRelaxed();
}

void ChatServer::incomingConnection(qintptr socketDescriptor)
{
    if (!m_connectionSemaphore.tryAcquire(1)) {
        emit logMessage(QStringLiteral("已达到最大并发连接数上限(%1)，拒绝新连接。").arg(kMaxClients));
        QTcpSocket tempSocket;
        if (tempSocket.setSocketDescriptor(socketDescriptor)) {
            tempSocket.disconnectFromHost();
        }
        return;
    }

    const quint64 clientId = m_nextClientId.fetchAndAddRelaxed(1) + 1;
    auto *task = new ClientSessionTask(this, clientId, socketDescriptor);
    m_threadPool.start(task);
}

void ChatServer::registerWorker(quint64 clientId, ServerWorker *worker)
{
    {
        QMutexLocker locker(&m_clientsMutex);
        m_clients.insert(clientId, ClientEntry{worker, QString()});
    }
    const int active = m_activeWorkers.fetchAndAddRelaxed(1) + 1;
    emit activeThreadCountChanged(active);
}

void ChatServer::unregisterWorker(quint64 clientId)
{
    QStringList users;
    {
        QMutexLocker locker(&m_clientsMutex);
        m_clients.remove(clientId);
        users = currentOnlineUsersLocked();
    }
    const int active = qMax(0, m_activeWorkers.fetchAndSubRelaxed(1) - 1);
    emit activeThreadCountChanged(active);
    emit onlineUsersChanged(users);
}

void ChatServer::sendJsonToClient(quint64 clientId, const QJsonObject &docObj)
{
    QMutexLocker locker(&m_clientsMutex);
    auto it = m_clients.find(clientId);
    if (it != m_clients.end() && it.value().worker) {
        QMetaObject::invokeMethod(it.value().worker, "sendJson",
                                  Qt::QueuedConnection,
                                  Q_ARG(QJsonObject, docObj));
    }
}

void ChatServer::broadcast(const QJsonObject &message, quint64 excludeClientId)
{
    QMutexLocker locker(&m_clientsMutex);
    for (auto it = m_clients.cbegin(); it != m_clients.cend(); ++it) {
        if (it.key() == excludeClientId) {
            continue;
        }
        if (it.value().worker && !it.value().userName.isEmpty()) {
            QMetaObject::invokeMethod(it.value().worker, "sendJson",
                                      Qt::QueuedConnection,
                                      Q_ARG(QJsonObject, message));
        }
    }
}

QStringList ChatServer::currentOnlineUsersLocked() const
{
    QStringList users;
    for (auto it = m_clients.cbegin(); it != m_clients.cend(); ++it) {
        if (!it.value().userName.isEmpty()) {
            users.append(it.value().userName);
        }
    }
    users.sort();
    return users;
}

void ChatServer::handleJsonReceived(quint64 clientId, const QJsonObject &docObj)
{
    const QString compact = QString::fromUtf8(QJsonDocument(docObj).toJson(QJsonDocument::Compact));
    emit logMessage(QStringLiteral("[客户端#%1] 收到 JSON: %2").arg(clientId).arg(compact));
}

void ChatServer::handleClientDisconnected(quint64 clientId)
{
    emit logMessage(QStringLiteral("[客户端#%1] 会话已结束。").arg(clientId));
}
