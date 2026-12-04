#include "chatclient.h"

#include <QJsonDocument>
#include <QJsonParseError>

ChatClient::ChatClient(QObject *parent)
    : QObject(parent)
    , m_clientSocket(new QTcpSocket(this))
    , m_connectTimer(new QTimer(this))
{
    m_connectTimer->setSingleShot(true);
    m_connectTimer->setInterval(kConnectTimeoutMs);

    connect(m_clientSocket, &QTcpSocket::connected, this, &ChatClient::onConnected);
    connect(m_clientSocket, &QTcpSocket::disconnected, this, &ChatClient::onDisconnected);
    connect(m_clientSocket, &QTcpSocket::readyRead, this, &ChatClient::onReadyRead);
    connect(m_clientSocket, &QTcpSocket::errorOccurred, this, &ChatClient::onSocketError);
    connect(m_connectTimer, &QTimer::timeout, this, &ChatClient::onConnectTimeout);
}

ChatClient::~ChatClient()
{
    disconnectFromHost();
}

void ChatClient::connectToServer(const QString &host, quint16 port)
{
    m_recvBuffer.clear();
    if (m_clientSocket->state() != QAbstractSocket::UnconnectedState) {
        m_clientSocket->abort();
    }

    m_connectTimer->start();
    m_clientSocket->connectToHost(host, port);
}

void ChatClient::disconnectFromHost()
{
    m_connectTimer->stop();
    m_recvBuffer.clear();
    if (m_clientSocket->state() == QAbstractSocket::ConnectedState) {
        m_clientSocket->disconnectFromHost();
    } else if (m_clientSocket->state() != QAbstractSocket::UnconnectedState) {
        m_clientSocket->abort();
    }
}

bool ChatClient::isConnected() const
{
    return m_clientSocket->state() == QAbstractSocket::ConnectedState;
}

void ChatClient::sendJson(const QJsonObject &json)
{
    if (!isConnected()) {
        return;
    }
    const QByteArray payload = QJsonDocument(json).toJson(QJsonDocument::Compact) + '\n';
    m_clientSocket->write(payload);
    m_clientSocket->flush();
}

void ChatClient::sendLogin(const QString &username)
{
    QJsonObject obj;
    obj[QStringLiteral("type")] = QStringLiteral("login");
    obj[QStringLiteral("text")] = username;
    sendJson(obj);
}

void ChatClient::sendMessage(const QString &text)
{
    if (text.isEmpty()) {
        return;
    }
    QJsonObject obj;
    obj[QStringLiteral("type")] = QStringLiteral("message");
    obj[QStringLiteral("text")] = text;
    sendJson(obj);
}

void ChatClient::sendPrivateMessage(const QString &targetUser, const QString &text)
{
    if (targetUser.isEmpty() || text.isEmpty()) {
        return;
    }
    QJsonObject obj;
    obj[QStringLiteral("type")] = QStringLiteral("private");
    obj[QStringLiteral("target")] = targetUser;
    obj[QStringLiteral("text")] = text;
    sendJson(obj);
}

void ChatClient::onConnected()
{
    m_connectTimer->stop();
    emit connected();
}

void ChatClient::onDisconnected()
{
    m_connectTimer->stop();
    m_recvBuffer.clear();
    emit disconnected();
}

void ChatClient::onReadyRead()
{
    m_recvBuffer.append(m_clientSocket->readAll());

    while (true) {
        const int newlineIdx = m_recvBuffer.indexOf('\n');
        if (newlineIdx < 0) {
            if (m_recvBuffer.size() > kMaxLineBytes) {
                m_recvBuffer.clear();
                emit errorOccurred(QStringLiteral("接收到异常超长数据包，已丢弃。"));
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
        if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
            emit jsonReceived(doc.object());
        }
    }
}

void ChatClient::onSocketError(QAbstractSocket::SocketError socketError)
{
    m_connectTimer->stop();

    QString reason;
    switch (socketError) {
    case QAbstractSocket::ConnectionRefusedError:
        reason = QStringLiteral("连接被拒绝：请确认服务器已启动且 IP/端口正确。");
        break;
    case QAbstractSocket::RemoteHostClosedError:
        reason = QStringLiteral("服务器已断开连接。");
        break;
    case QAbstractSocket::HostNotFoundError:
        reason = QStringLiteral("找不到服务器地址，请检查 IP 是否正确。");
        break;
    case QAbstractSocket::SocketTimeoutError:
        reason = QStringLiteral("网络连接超时，请重试。");
        break;
    case QAbstractSocket::NetworkError:
        reason = QStringLiteral("网络通信异常，请检查网络连接。");
        break;
    default:
        reason = QStringLiteral("连接异常：%1").arg(m_clientSocket->errorString());
        break;
    }

    emit errorOccurred(reason);
}

void ChatClient::onConnectTimeout()
{
    if (m_clientSocket->state() != QAbstractSocket::ConnectedState) {
        m_clientSocket->abort();
        emit errorOccurred(QStringLiteral("连接服务器超时，请确认服务器状态与网络。"));
    }
}
