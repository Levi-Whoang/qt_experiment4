#include "serverworker.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QThread>

ServerWorker::ServerWorker(quint64 clientId, QObject *parent)
    : QObject(parent)
    , m_clientId(clientId)
    , m_serverSocket(new QTcpSocket(this))
{
    connect(m_serverSocket, &QTcpSocket::readyRead, this, &ServerWorker::onReadyRead);
    connect(m_serverSocket, &QTcpSocket::disconnected, this, &ServerWorker::onDisconnected);
    connect(m_serverSocket, &QTcpSocket::errorOccurred, this, &ServerWorker::onSocketError);
}

ServerWorker::~ServerWorker()
{
    if (m_serverSocket && m_serverSocket->state() != QAbstractSocket::UnconnectedState) {
        m_serverSocket->abort();
    }
}

bool ServerWorker::setSocketDescriptor(qintptr socketDescriptor)
{
    if (!m_serverSocket->setSocketDescriptor(socketDescriptor)) {
        emit logMessage(QStringLiteral("[客户端#%1] 绑定 Socket 失败: %2")
                            .arg(m_clientId)
                            .arg(m_serverSocket->errorString()));
        return false;
    }

    m_peerAddress = QStringLiteral("%1:%2")
                        .arg(m_serverSocket->peerAddress().toString())
                        .arg(m_serverSocket->peerPort());
    emit logMessage(QStringLiteral("[客户端#%1] 新连接建立 (%2)，工作线程 ID: 0x%3")
                        .arg(m_clientId)
                        .arg(m_peerAddress)
                        .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16));
    return true;
}

void ServerWorker::sendJson(const QJsonObject &json)
{
    if (!m_serverSocket || m_serverSocket->state() != QAbstractSocket::ConnectedState) {
        return;
    }

    const QByteArray payload = QJsonDocument(json).toJson(QJsonDocument::Compact) + '\n';
    m_serverSocket->write(payload);
    m_serverSocket->flush();
}

void ServerWorker::disconnectFromClient()
{
    if (!m_serverSocket) {
        emit finished();
        return;
    }

    if (m_serverSocket->state() == QAbstractSocket::ConnectedState) {
        m_serverSocket->disconnectFromHost();
        if (m_serverSocket->state() != QAbstractSocket::UnconnectedState) {
            m_serverSocket->waitForDisconnected(1000);
        }
    }

    if (!m_disconnectedEmitted) {
        m_disconnectedEmitted = true;
        emit disconnectedFromClient(m_clientId);
        emit finished();
    }
}

void ServerWorker::onReadyRead()
{
    m_recvBuffer.append(m_serverSocket->readAll());

    while (true) {
        const int newlineIdx = m_recvBuffer.indexOf('\n');
        if (newlineIdx < 0) {
            if (m_recvBuffer.size() > kMaxLineBytes) {
                emit logMessage(QStringLiteral("[客户端#%1] 单条数据超过上限(%2字节)，断开连接。")
                                    .arg(m_clientId)
                                    .arg(kMaxLineBytes));
                m_recvBuffer.clear();
                m_serverSocket->disconnectFromHost();
            }
            break;
        }

        const QByteArray line = m_recvBuffer.left(newlineIdx).trimmed();
        m_recvBuffer.remove(0, newlineIdx + 1);
        if (line.isEmpty()) {
            continue;
        }

        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            emit logMessage(QStringLiteral("[客户端#%1] 收到无效 JSON: %2")
                                .arg(m_clientId)
                                .arg(QString::fromUtf8(line)));
            continue;
        }

        emit jsonReceived(m_clientId, doc.object());
    }
}

void ServerWorker::onDisconnected()
{
    if (!m_disconnectedEmitted) {
        m_disconnectedEmitted = true;
        emit logMessage(QStringLiteral("[客户端#%1] 连接已断开 (%2)")
                            .arg(m_clientId)
                            .arg(m_peerAddress));
        emit disconnectedFromClient(m_clientId);
        emit finished();
    }
}

void ServerWorker::onSocketError(QAbstractSocket::SocketError socketError)
{
    if (socketError == QAbstractSocket::RemoteHostClosedError) {
        emit logMessage(QStringLiteral("[客户端#%1] 对端关闭连接 (%2)")
                            .arg(m_clientId)
                            .arg(m_peerAddress));
        return;
    }

    emit logMessage(QStringLiteral("[客户端#%1] Socket 异常(%2): %3")
                        .arg(m_clientId)
                        .arg(static_cast<int>(socketError))
                        .arg(m_serverSocket->errorString()));
}
