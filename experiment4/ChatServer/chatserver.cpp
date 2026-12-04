#include "chatserver.h"
#include "serverworker.h"

#include <QEventLoop>
#include <QJsonArray>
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

    m_stopping.storeRelaxed(false);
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
    m_stopping.storeRelaxed(true);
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
    if (m_stopping.loadRelaxed()) {
        QTcpSocket tempSocket;
        if (tempSocket.setSocketDescriptor(socketDescriptor)) {
            tempSocket.disconnectFromHost();
        }
        return;
    }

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
    QString departedUser;
    QStringList users;
    {
        QMutexLocker locker(&m_clientsMutex);
        auto it = m_clients.find(clientId);
        if (it != m_clients.end()) {
            departedUser = it.value().userName;
            m_clients.erase(it);
        }
        users = currentOnlineUsersLocked();
    }

    const int active = qMax(0, m_activeWorkers.fetchAndSubRelaxed(1) - 1);
    emit activeThreadCountChanged(active);
    emit onlineUsersChanged(users);

    if (!departedUser.isEmpty() && !m_stopping.loadRelaxed()) {
        emit logMessage(QStringLiteral("用户 %1 已离开聊天室，同步最新在线列表（当前在线：%2）")
                            .arg(departedUser)
                            .arg(users.size()));
        QJsonObject leftNotice;
        leftNotice[QStringLiteral("type")] = QStringLiteral("userdisconnected");
        leftNotice[QStringLiteral("username")] = departedUser;
        broadcast(leftNotice);
        broadcastUserList();
    }
}

void ChatServer::sendJsonToClient(quint64 clientId, const QJsonObject &docObj)
{
    QString targetName;
    {
        QMutexLocker locker(&m_clientsMutex);
        auto it = m_clients.find(clientId);
        if (it != m_clients.end() && it.value().worker) {
            targetName = it.value().userName.isEmpty()
                             ? QStringLiteral("#%1").arg(clientId)
                             : it.value().userName;
            QMetaObject::invokeMethod(it.value().worker, "sendJson",
                                      Qt::QueuedConnection,
                                      Q_ARG(QJsonObject, docObj));
        }
    }

    if (!targetName.isEmpty()) {
        emit logMessage(QStringLiteral("Sending to %1 - %2")
                            .arg(targetName,
                                 QString::fromUtf8(QJsonDocument(docObj).toJson(QJsonDocument::Compact))));
    }
}

void ChatServer::broadcast(const QJsonObject &message, quint64 excludeClientId)
{
    QStringList sentTargets;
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
                sentTargets.append(it.value().userName);
            }
        }
    }

    const QString compact = QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact));
    for (const QString &name : sentTargets) {
        emit logMessage(QStringLiteral("Sending to %1 - %2").arg(name, compact));
    }
}

void ChatServer::broadcastUserList()
{
    QList<QPair<QString, QJsonObject>> payloads;
    {
        QMutexLocker locker(&m_clientsMutex);
        const QStringList allUsers = currentOnlineUsersLocked();
        for (auto it = m_clients.cbegin(); it != m_clients.cend(); ++it) {
            if (!it.value().worker || it.value().userName.isEmpty()) {
                continue;
            }
            QJsonArray arr;
            for (const QString &u : allUsers) {
                if (u == it.value().userName) {
                    arr.append(u + QLatin1Char('*'));
                } else {
                    arr.append(u);
                }
            }
            QJsonObject userListMsg;
            userListMsg[QStringLiteral("type")] = QStringLiteral("userlist");
            userListMsg[QStringLiteral("userlist")] = arr;

            QMetaObject::invokeMethod(it.value().worker, "sendJson",
                                      Qt::QueuedConnection,
                                      Q_ARG(QJsonObject, userListMsg));
            payloads.append({it.value().userName, userListMsg});
        }
    }

    for (const auto &entry : payloads) {
        emit logMessage(QStringLiteral("Sending to %1 - %2")
                            .arg(entry.first,
                                 QString::fromUtf8(QJsonDocument(entry.second).toJson(QJsonDocument::Compact))));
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
    emit logMessage(QStringLiteral("JSON received [#%1]: %2").arg(clientId).arg(compact));

    const QString type = docObj.value(QStringLiteral("type")).toString();
    if (type == QLatin1String("login")) {
        handleLoginRequest(clientId, docObj);
    } else if (type == QLatin1String("message")) {
        handlePublicMessage(clientId, docObj);
    } else if (type == QLatin1String("private")) {
        handlePrivateMessage(clientId, docObj);
    } else {
        QJsonObject err;
        err[QStringLiteral("type")] = QStringLiteral("error");
        err[QStringLiteral("reason")] = QStringLiteral("不支持的消息类型: %1").arg(type);
        sendJsonToClient(clientId, err);
    }
}

void ChatServer::handleLoginRequest(quint64 clientId, const QJsonObject &docObj)
{
    const QString requestedName = docObj.value(QStringLiteral("text")).toString().trimmed();
    if (requestedName.isEmpty() || requestedName.contains('*')) {
        QJsonObject resp;
        resp[QStringLiteral("type")] = QStringLiteral("login");
        resp[QStringLiteral("success")] = false;
        resp[QStringLiteral("reason")] = QStringLiteral("昵称不能为空且不能包含 '*'。");
        sendJsonToClient(clientId, resp);
        return;
    }

    QStringList users;
    bool duplicate = false;
    bool found = false;
    {
        QMutexLocker locker(&m_clientsMutex);
        for (auto it = m_clients.cbegin(); it != m_clients.cend(); ++it) {
            if (it.key() != clientId && it.value().userName.compare(requestedName, Qt::CaseInsensitive) == 0) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            auto selfIt = m_clients.find(clientId);
            if (selfIt != m_clients.end()) {
                selfIt.value().userName = requestedName;
                found = true;
                users = currentOnlineUsersLocked();
            }
        }
    }

    if (duplicate) {
        QJsonObject resp;
        resp[QStringLiteral("type")] = QStringLiteral("login");
        resp[QStringLiteral("success")] = false;
        resp[QStringLiteral("reason")] = QStringLiteral("昵称“%1”已被占用，请更换昵称。").arg(requestedName);
        sendJsonToClient(clientId, resp);
        emit logMessage(QStringLiteral("[客户端#%1] 登录被拒绝：昵称 %2 已存在。").arg(clientId).arg(requestedName));
        return;
    }

    if (!found) {
        return;
    }

    emit onlineUsersChanged(users);

    QJsonObject loginOk;
    loginOk[QStringLiteral("type")] = QStringLiteral("login");
    loginOk[QStringLiteral("success")] = true;
    loginOk[QStringLiteral("username")] = requestedName;
    sendJsonToClient(clientId, loginOk);

    QJsonObject joinNotice;
    joinNotice[QStringLiteral("type")] = QStringLiteral("newuser");
    joinNotice[QStringLiteral("username")] = requestedName;
    emit logMessage(QStringLiteral("broadcast received (newuser: %1)").arg(requestedName));
    broadcast(joinNotice, clientId);
    broadcastUserList();
}

void ChatServer::handlePublicMessage(quint64 clientId, const QJsonObject &docObj)
{
    const QString text = docObj.value(QStringLiteral("text")).toString().trimmed();
    if (text.isEmpty()) {
        return;
    }

    QString senderName;
    {
        QMutexLocker locker(&m_clientsMutex);
        auto it = m_clients.find(clientId);
        if (it != m_clients.end()) {
            senderName = it.value().userName;
        }
    }

    if (senderName.isEmpty()) {
        QJsonObject err;
        err[QStringLiteral("type")] = QStringLiteral("error");
        err[QStringLiteral("reason")] = QStringLiteral("请先登录后再发送消息。");
        sendJsonToClient(clientId, err);
        return;
    }

    QJsonObject message;
    message[QStringLiteral("type")] = QStringLiteral("message");
    message[QStringLiteral("sender")] = senderName;
    message[QStringLiteral("text")] = text;

    emit logMessage(QStringLiteral("broadcast received (from %1)").arg(senderName));
    broadcast(message);
}

void ChatServer::handlePrivateMessage(quint64 clientId, const QJsonObject &docObj)
{
    const QString targetName = docObj.value(QStringLiteral("target")).toString().trimmed();
    const QString text = docObj.value(QStringLiteral("text")).toString().trimmed();
    if (targetName.isEmpty() || text.isEmpty()) {
        return;
    }

    QString senderName;
    quint64 targetClientId = 0;
    {
        QMutexLocker locker(&m_clientsMutex);
        auto selfIt = m_clients.find(clientId);
        if (selfIt != m_clients.end()) {
            senderName = selfIt.value().userName;
        }
        for (auto it = m_clients.cbegin(); it != m_clients.cend(); ++it) {
            if (it.value().userName == targetName) {
                targetClientId = it.key();
                break;
            }
        }
    }

    if (senderName.isEmpty()) {
        QJsonObject err;
        err[QStringLiteral("type")] = QStringLiteral("error");
        err[QStringLiteral("reason")] = QStringLiteral("请先登录后再发送私聊消息。");
        sendJsonToClient(clientId, err);
        return;
    }

    if (targetName == senderName) {
        QJsonObject err;
        err[QStringLiteral("type")] = QStringLiteral("error");
        err[QStringLiteral("reason")] = QStringLiteral("不能给自己发送私聊消息。");
        sendJsonToClient(clientId, err);
        return;
    }

    if (targetClientId == 0) {
        QJsonObject err;
        err[QStringLiteral("type")] = QStringLiteral("error");
        err[QStringLiteral("reason")] = QStringLiteral("目标用户“%1”当前不在线。").arg(targetName);
        sendJsonToClient(clientId, err);
        return;
    }

    QJsonObject privMsg;
    privMsg[QStringLiteral("type")] = QStringLiteral("private");
    privMsg[QStringLiteral("sender")] = senderName;
    privMsg[QStringLiteral("target")] = targetName;
    privMsg[QStringLiteral("text")] = text;

    emit logMessage(QStringLiteral("Private relay: %1 -> %2").arg(senderName, targetName));
    sendJsonToClient(targetClientId, privMsg);
    sendJsonToClient(clientId, privMsg);
}

void ChatServer::handleClientDisconnected(quint64 clientId)
{
    emit logMessage(QStringLiteral("[客户端#%1] 断开信号已处理。").arg(clientId));
}
