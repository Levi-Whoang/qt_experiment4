#include "mainwindow.h"
#include "chatclient.h"
#include "ui_mainwindow.h"

#include <QDateTime>
#include <QJsonArray>
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_chatClient(new ChatClient(this))
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("李伟煌的聊天室 (2024414290417)"));
    applyStyles();
    ui->stackedWidget->setCurrentWidget(ui->loginPage);
    ui->targetComboBox->addItem(QStringLiteral("所有人 (群聊)"), QString());

    connect(ui->sayLineEdit, &QLineEdit::returnPressed, this, &MainWindow::on_sayButton_clicked);
    connect(ui->usernameEdit, &QLineEdit::returnPressed, this, &MainWindow::on_loginButton_clicked);
    connect(ui->userListWidget, &QListWidget::itemDoubleClicked,
            this, &MainWindow::onUserItemDoubleClicked);

    connect(m_chatClient, &ChatClient::connected, this, &MainWindow::onConnectedToServer);
    connect(m_chatClient, &ChatClient::disconnected, this, &MainWindow::onDisconnectedFromServer);
    connect(m_chatClient, &ChatClient::jsonReceived, this, &MainWindow::onJsonReceived);
    connect(m_chatClient, &ChatClient::errorOccurred, this, &MainWindow::onConnectionError);
}

MainWindow::~MainWindow()
{
    m_manualLogout = true;
    m_chatClient->disconnectFromHost();
    delete ui;
}

void MainWindow::applyStyles()
{
    setStyleSheet(R"(
        QMainWindow {
            background-color: #f4f6f9;
            color: #1f2328;
        }
        QLabel {
            color: #1f2328;
        }
        QLabel#titleLabel {
            background-color: #00a878;
            color: white;
            font-size: 24px;
            font-weight: bold;
            padding: 12px 18px;
            border-radius: 6px;
        }
        QFrame#loginFrame {
            background-color: white;
            border: 1px solid #cfd8dc;
            border-radius: 14px;
        }
        QLineEdit, QSpinBox, QComboBox {
            border: 1px solid #cfd8dc;
            border-radius: 5px;
            padding: 6px 10px;
            background-color: white;
            color: #1f2328;
            selection-background-color: #00a878;
            selection-color: white;
            font-size: 13px;
        }
        QComboBox QAbstractItemView {
            background-color: white;
            color: #1f2328;
            selection-background-color: #00a878;
            selection-color: white;
        }
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus {
            border: 1.5px solid #00a878;
        }
        QTextBrowser#roomTextEdit {
            background-color: white;
            color: #1f2328;
            border: 1px solid #cfd8dc;
            border-radius: 6px;
            padding: 8px;
            font-size: 14px;
        }
        QListWidget#userListWidget {
            background-color: white;
            color: #1f2328;
            border: 1px solid #cfd8dc;
            border-radius: 6px;
            padding: 4px;
            font-size: 13px;
        }
        QPushButton {
            background-color: #00a878;
            color: white;
            border: none;
            border-radius: 6px;
            padding: 7px 18px;
            font-size: 13px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #008c64;
        }
        QPushButton:disabled {
            background-color: #b0bec5;
        }
        QPushButton#logoutButton {
            background-color: #e53935;
        }
        QPushButton#logoutButton:hover {
            background-color: #c62828;
        }
        QLabel#loginStatusLabel {
            color: #d32f2f;
            font-size: 12px;
        }
    )");
}

void MainWindow::setLoginBusy(bool busy, const QString &hint)
{
    ui->loginButton->setEnabled(!busy);
    ui->serverEdit->setEnabled(!busy);
    ui->portSpinBox->setEnabled(!busy);
    ui->usernameEdit->setEnabled(!busy);
    ui->loginButton->setText(busy ? QStringLiteral("连接中...") : QStringLiteral("登录聊天室"));
    ui->loginStatusLabel->setText(hint);
}

void MainWindow::appendSystemMessage(const QString &text, const QString &color)
{
    const QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss");
    ui->roomTextEdit->append(
        QStringLiteral("<span style='color:#90a4ae;'>[%1]</span> "
                       "<span style='color:%2; font-style:italic;'>[系统] %3</span>")
            .arg(timeStr, color, text.toHtmlEscaped()));
}

void MainWindow::appendChatMessage(const QString &sender, const QString &text)
{
    const QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss");
    const bool isSelf = (sender == m_currentUser);
    const QString nameColor = isSelf ? QStringLiteral("#00897b") : QStringLiteral("#1565c0");
    ui->roomTextEdit->append(
        QStringLiteral("<span style='color:#90a4ae;'>[%1]</span> "
                       "<b style='color:%2;'>%3</b>: %4")
            .arg(timeStr, nameColor, sender.toHtmlEscaped(), text.toHtmlEscaped()));
}

void MainWindow::appendPrivateMessage(const QString &sender, const QString &target, const QString &text)
{
    const QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss");
    const bool isSelf = (sender == m_currentUser);
    const QString header = isSelf
                               ? QStringLiteral("[私聊 → %1]").arg(target.toHtmlEscaped())
                               : QStringLiteral("[私聊 ← %1]").arg(sender.toHtmlEscaped());
    ui->roomTextEdit->append(
        QStringLiteral("<span style='color:#90a4ae;'>[%1]</span> "
                       "<b style='color:#7b1fa2;'>%2</b>: "
                       "<span style='color:#4a148c;'>%3</span>")
            .arg(timeStr, header, text.toHtmlEscaped()));
}

void MainWindow::updateUserList(const QStringList &users)
{
    const QString previousTarget = ui->targetComboBox->currentData().toString();

    ui->userListWidget->clear();
    ui->targetComboBox->clear();
    ui->targetComboBox->addItem(QStringLiteral("所有人 (群聊)"), QString());

    int restoredIndex = 0;
    for (const QString &displayEntry : users) {
        auto *item = new QListWidgetItem(displayEntry, ui->userListWidget);
        if (displayEntry.endsWith(QLatin1Char('*'))) {
            QFont f = item->font();
            f.setBold(true);
            item->setFont(f);
            item->setForeground(QColor("#00796b"));
        } else {
            ui->targetComboBox->addItem(QStringLiteral("@%1 (私聊)").arg(displayEntry), displayEntry);
            if (!previousTarget.isEmpty() && displayEntry == previousTarget) {
                restoredIndex = ui->targetComboBox->count() - 1;
            }
        }
    }

    ui->targetComboBox->setCurrentIndex(restoredIndex);
    ui->onlineTitleLabel->setText(QStringLiteral("在线成员 (%1) - 双击私聊").arg(users.size()));
}

void MainWindow::onUserItemDoubleClicked(QListWidgetItem *item)
{
    if (!item) {
        return;
    }
    const QString text = item->text();
    if (text.endsWith(QLatin1Char('*'))) {
        ui->targetComboBox->setCurrentIndex(0);
    } else {
        const int idx = ui->targetComboBox->findData(text);
        if (idx >= 0) {
            ui->targetComboBox->setCurrentIndex(idx);
        }
    }
    ui->sayLineEdit->setFocus();
}

void MainWindow::on_loginButton_clicked()
{
    const QString host = ui->serverEdit->text().trimmed();
    const QString user = ui->usernameEdit->text().trimmed();
    const quint16 port = static_cast<quint16>(ui->portSpinBox->value());

    if (host.isEmpty()) {
        ui->loginStatusLabel->setText(QStringLiteral("请输入服务器 IP 地址。"));
        return;
    }
    if (user.isEmpty()) {
        ui->loginStatusLabel->setText(QStringLiteral("请输入昵称后再登录。"));
        return;
    }
    if (user.contains('*')) {
        ui->loginStatusLabel->setText(QStringLiteral("昵称不能包含字符 '*'。"));
        return;
    }

    m_manualLogout = false;
    m_currentUser = user;
    setLoginBusy(true, QStringLiteral("正在连接 %1:%2 ...").arg(host).arg(port));
    m_chatClient->connectToServer(host, port);
}

void MainWindow::on_sayButton_clicked()
{
    const QString text = ui->sayLineEdit->text().trimmed();
    if (text.isEmpty() || !m_chatClient->isConnected()) {
        return;
    }

    const QString target = ui->targetComboBox->currentData().toString();
    if (target.isEmpty()) {
        m_chatClient->sendMessage(text);
    } else {
        m_chatClient->sendPrivateMessage(target, text);
    }
    ui->sayLineEdit->clear();
}

void MainWindow::on_logoutButton_clicked()
{
    m_manualLogout = true;
    m_chatClient->disconnectFromHost();
    ui->stackedWidget->setCurrentWidget(ui->loginPage);
    setLoginBusy(false, QStringLiteral("已主动退出聊天室。"));
}

void MainWindow::onConnectedToServer()
{
    m_chatClient->sendLogin(m_currentUser);
}

void MainWindow::onDisconnectedFromServer()
{
    const bool wasInChat = (ui->stackedWidget->currentWidget() == ui->chatPage);
    ui->stackedWidget->setCurrentWidget(ui->loginPage);
    ui->userListWidget->clear();
    ui->targetComboBox->clear();
    ui->targetComboBox->addItem(QStringLiteral("所有人 (群聊)"), QString());
    ui->onlineTitleLabel->setText(QStringLiteral("在线成员 (双击私聊)"));
    setWindowTitle(QStringLiteral("李伟煌的聊天室 (2024414290417)"));

    if (m_manualLogout) {
        setLoginBusy(false, QStringLiteral("已退出聊天室。"));
    } else {
        setLoginBusy(false, QStringLiteral("与服务器的连接已断开，请重新登录。"));
        if (wasInChat) {
            QMessageBox::warning(this, QStringLiteral("连接断开"),
                                 QStringLiteral("与服务器的连接已断开，已返回登录界面。"));
        }
    }
}

void MainWindow::onJsonReceived(const QJsonObject &docObj)
{
    const QString type = docObj.value(QStringLiteral("type")).toString();
    if (type == QLatin1String("login")) {
        const bool ok = docObj.value(QStringLiteral("success")).toBool();
        if (ok) {
            ui->roomTextEdit->clear();
            ui->stackedWidget->setCurrentWidget(ui->chatPage);
            setLoginBusy(false);
            setWindowTitle(QStringLiteral("李伟煌的聊天室 (2024414290417) - %1").arg(m_currentUser));
            appendSystemMessage(QStringLiteral("欢迎 %1 加入聊天室！").arg(m_currentUser), QStringLiteral("#2e7d32"));
            ui->sayLineEdit->setFocus();
        } else {
            const QString reason = docObj.value(QStringLiteral("reason")).toString(QStringLiteral("登录失败。"));
            m_manualLogout = true;
            m_chatClient->disconnectFromHost();
            setLoginBusy(false, reason);
        }
    } else if (type == QLatin1String("message")) {
        const QString sender = docObj.value(QStringLiteral("sender")).toString();
        const QString text = docObj.value(QStringLiteral("text")).toString();
        appendChatMessage(sender, text);
    } else if (type == QLatin1String("private")) {
        const QString sender = docObj.value(QStringLiteral("sender")).toString();
        const QString target = docObj.value(QStringLiteral("target")).toString();
        const QString text = docObj.value(QStringLiteral("text")).toString();
        appendPrivateMessage(sender, target, text);
    } else if (type == QLatin1String("newuser")) {
        const QString username = docObj.value(QStringLiteral("username")).toString();
        if (!username.isEmpty()) {
            appendSystemMessage(QStringLiteral("%1 加入了聊天室。").arg(username), QStringLiteral("#2e7d32"));
        }
    } else if (type == QLatin1String("userdisconnected")) {
        const QString username = docObj.value(QStringLiteral("username")).toString();
        if (!username.isEmpty()) {
            appendSystemMessage(QStringLiteral("%1 离开了聊天室。").arg(username), QStringLiteral("#ef6c00"));
        }
    } else if (type == QLatin1String("userlist")) {
        const QJsonArray arr = docObj.value(QStringLiteral("userlist")).toArray();
        QStringList users;
        users.reserve(arr.size());
        for (const QJsonValue &val : arr) {
            users.append(val.toString());
        }
        updateUserList(users);
    } else if (type == QLatin1String("error")) {
        const QString reason = docObj.value(QStringLiteral("reason")).toString();
        appendSystemMessage(reason, QStringLiteral("#d32f2f"));
    }
}

void MainWindow::onConnectionError(const QString &reason)
{
    if (m_manualLogout) {
        return;
    }
    setLoginBusy(false, reason);
    if (ui->stackedWidget->currentWidget() == ui->chatPage) {
        ui->stackedWidget->setCurrentWidget(ui->loginPage);
        QMessageBox::warning(this, QStringLiteral("网络异常"), reason);
    }
}
