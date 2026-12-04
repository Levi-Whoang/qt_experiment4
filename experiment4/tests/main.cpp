#include "chatclient.h"
#include "chatserver.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QStringList>
#include <QTcpSocket>
#include <QTextStream>
#include <functional>

namespace {

struct TestClient {
    QString name;
    ChatClient client;
    bool isConnected = false;
    bool loginResultReceived = false;
    bool loginSuccess = false;
    QString loginReason;
    QStringList lastUserList;
    QList<QJsonObject> publicMessages;
    QList<QJsonObject> privateMessages;
    QStringList joinedUsers;
    QStringList leftUsers;
    QStringList errors;

    explicit TestClient(const QString &n)
        : name(n)
    {
        QObject::connect(&client, &ChatClient::connected, [this]() {
            isConnected = true;
            client.sendLogin(name);
        });
        QObject::connect(&client, &ChatClient::disconnected, [this]() {
            isConnected = false;
        });
        QObject::connect(&client, &ChatClient::jsonReceived, [this](const QJsonObject &obj) {
            const QString type = obj.value(QStringLiteral("type")).toString();
            if (type == QLatin1String("login")) {
                loginResultReceived = true;
                loginSuccess = obj.value(QStringLiteral("success")).toBool();
                loginReason = obj.value(QStringLiteral("reason")).toString();
            } else if (type == QLatin1String("userlist")) {
                lastUserList.clear();
                for (const QJsonValue &v : obj.value(QStringLiteral("userlist")).toArray()) {
                    lastUserList.append(v.toString());
                }
            } else if (type == QLatin1String("message")) {
                publicMessages.append(obj);
            } else if (type == QLatin1String("private")) {
                privateMessages.append(obj);
            } else if (type == QLatin1String("newuser")) {
                joinedUsers.append(obj.value(QStringLiteral("username")).toString());
            } else if (type == QLatin1String("userdisconnected")) {
                leftUsers.append(obj.value(QStringLiteral("username")).toString());
            } else if (type == QLatin1String("error")) {
                errors.append(obj.value(QStringLiteral("reason")).toString());
            }
        });
    }
};

bool waitForCondition(const std::function<bool()> &pred, int timeoutMs = 4000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        if (pred()) {
            return true;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return pred();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);

    constexpr quint16 kTestPort = 19679;
    ChatServer server;
    QStringList serverLogs;
    QObject::connect(&server, &ChatServer::logMessage, [&](const QString &msg) {
        serverLogs.append(msg);
    });

    auto fail = [&](const QString &msg) -> int {
        out << "[FAIL] " << msg << "\n";
        out << "--- Recent Server Logs ---\n";
        for (const QString &l : serverLogs.mid(qMax(0, serverLogs.size() - 20))) {
            out << "  " << l << "\n";
        }
        server.stopServer();
        return 1;
    };

    if (!server.startServer(kTestPort)) {
        return fail(QStringLiteral("Server failed to start on port %1").arg(kTestPort));
    }

    // 1. Three concurrent clients login & user list consistency
    TestClient alice(QStringLiteral("alice"));
    TestClient bob(QStringLiteral("bob"));
    TestClient charlie(QStringLiteral("charlie"));

    alice.client.connectToServer(QStringLiteral("127.0.0.1"), kTestPort);
    bob.client.connectToServer(QStringLiteral("127.0.0.1"), kTestPort);
    charlie.client.connectToServer(QStringLiteral("127.0.0.1"), kTestPort);

    const QStringList expectedAlice{QStringLiteral("alice*"), QStringLiteral("bob"), QStringLiteral("charlie")};
    const QStringList expectedBob{QStringLiteral("alice"), QStringLiteral("bob*"), QStringLiteral("charlie")};
    const QStringList expectedCharlie{QStringLiteral("alice"), QStringLiteral("bob"), QStringLiteral("charlie*")};

    if (!waitForCondition([&]() {
            return alice.loginSuccess && bob.loginSuccess && charlie.loginSuccess
                   && alice.lastUserList == expectedAlice
                   && bob.lastUserList == expectedBob
                   && charlie.lastUserList == expectedCharlie;
        })) {
        return fail(QStringLiteral("Scenario 1 failed: 3-client login or userlist mismatch"));
    }
    out << "[PASS] Scenario 1: 3 concurrent clients online & consistent user lists\n";

    // 2. Duplicate username rejection
    TestClient dupAlice(QStringLiteral("alice"));
    dupAlice.client.connectToServer(QStringLiteral("127.0.0.1"), kTestPort);
    if (!waitForCondition([&]() { return dupAlice.loginResultReceived && !dupAlice.loginSuccess; })) {
        return fail(QStringLiteral("Scenario 2 failed: duplicate username not rejected"));
    }
    dupAlice.client.disconnectFromHost();
    out << "[PASS] Scenario 2: Duplicate username rejected (" << dupAlice.loginReason << ")\n";

    // 3. Rapid-fire broadcast burst (20 messages) - no drops, no duplicates
    constexpr int kBurstCount = 20;
    for (int i = 0; i < kBurstCount; ++i) {
        alice.client.sendMessage(QStringLiteral("burst-msg-%1").arg(i));
    }
    if (!waitForCondition([&]() {
            return alice.publicMessages.size() == kBurstCount
                   && bob.publicMessages.size() == kBurstCount
                   && charlie.publicMessages.size() == kBurstCount;
        })) {
        return fail(QStringLiteral("Scenario 3 failed: burst counts alice=%1 bob=%2 charlie=%3")
                        .arg(alice.publicMessages.size())
                        .arg(bob.publicMessages.size())
                        .arg(charlie.publicMessages.size()));
    }
    for (int i = 0; i < kBurstCount; ++i) {
        const QString expected = QStringLiteral("burst-msg-%1").arg(i);
        if (bob.publicMessages[i].value(QStringLiteral("text")).toString() != expected
            || charlie.publicMessages[i].value(QStringLiteral("text")).toString() != expected) {
            return fail(QStringLiteral("Scenario 3 failed: message order/content mismatch at %1").arg(i));
        }
    }
    out << "[PASS] Scenario 3: 20 rapid-fire broadcast messages delivered without loss or duplication\n";

    // 4. Private messaging relay (optional feature)
    alice.client.sendPrivateMessage(QStringLiteral("bob"), QStringLiteral("secret-hello"));
    alice.client.sendPrivateMessage(QStringLiteral("nobody"), QStringLiteral("offline-test"));
    if (!waitForCondition([&]() {
            return alice.privateMessages.size() == 1
                   && bob.privateMessages.size() == 1
                   && alice.errors.size() == 1;
        })) {
        return fail(QStringLiteral("Scenario 4 failed: private relay or offline error missing"));
    }
    if (!charlie.privateMessages.isEmpty()) {
        return fail(QStringLiteral("Scenario 4 failed: charlie leaked private message!"));
    }
    out << "[PASS] Scenario 4: Private messaging relayed only to sender & target; offline target handled\n";

    // 5. Normal disconnect (charlie) & abrupt disconnect (bob raw abort)
    charlie.client.disconnectFromHost();
    const QStringList afterCharlieAlice{QStringLiteral("alice*"), QStringLiteral("bob")};
    if (!waitForCondition([&]() {
            return alice.leftUsers.contains(QStringLiteral("charlie"))
                   && alice.lastUserList == afterCharlieAlice;
        })) {
        return fail(QStringLiteral("Scenario 5a failed: normal disconnect not propagated"));
    }

    // Simulate abrupt client crash by destroying a raw TCP socket abruptly + bob disconnect
    {
        QTcpSocket crashSocket;
        crashSocket.connectToHost(QStringLiteral("127.0.0.1"), kTestPort);
        crashSocket.waitForConnected(2000);
        crashSocket.write("{\"type\":\"login\",\"text\":\"crasher\"}\n");
        crashSocket.flush();
        waitForCondition([&]() { return alice.lastUserList.contains(QStringLiteral("crasher")); }, 2000);
        crashSocket.abort(); // Abrupt RST disconnect
    }
    if (!waitForCondition([&]() {
            return alice.leftUsers.contains(QStringLiteral("crasher"))
                   && alice.lastUserList == afterCharlieAlice;
        })) {
        return fail(QStringLiteral("Scenario 5b failed: abrupt disconnect crashed or desynced userlist"));
    }
    out << "[PASS] Scenario 5: Normal & abrupt client disconnects handled safely with consistent userlist\n";

    // 6. Server stop & restart reconnection
    server.stopServer();
    if (!waitForCondition([&]() {
            return !alice.isConnected && !bob.isConnected && server.activeWorkerCount() == 0;
        })) {
        return fail(QStringLiteral("Scenario 6a failed: clients not cleanly disconnected on server stop"));
    }

    if (!server.startServer(kTestPort)) {
        return fail(QStringLiteral("Scenario 6b failed: server restart failed"));
    }

    alice.loginResultReceived = false;
    alice.loginSuccess = false;
    alice.publicMessages.clear();
    alice.client.connectToServer(QStringLiteral("127.0.0.1"), kTestPort);
    if (!waitForCondition([&]() { return alice.loginSuccess; })) {
        return fail(QStringLiteral("Scenario 6c failed: reconnect after server restart failed"));
    }
    alice.client.sendMessage(QStringLiteral("after-restart"));
    if (!waitForCondition([&]() { return alice.publicMessages.size() == 1; })) {
        return fail(QStringLiteral("Scenario 6d failed: messaging after restart failed"));
    }
    out << "[PASS] Scenario 6: Server stop & restart reconnection succeeded\n";

    server.stopServer();
    out << "ALL 6 CONCURRENCY & FAULT-TOLERANCE SCENARIOS PASSED! (Total server log entries: "
        << serverLogs.size() << ")\n";
    return 0;
}
