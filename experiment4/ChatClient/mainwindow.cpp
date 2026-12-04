#include "mainwindow.h"
#include "chatclient.h"
#include "ui_mainwindow.h"

#include <QDateTime>
#include <QJsonDocument>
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
            font-size: 13px;
        }
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus {
            border: 1.5px solid #00a878;
        }
        QTextBrowser#roomTextEdit {
            background-color: white;
            border: 1px solid #cfd8dc;
            border-radius: 6px;
            padding: 8px;
            font-size: 14px;
        }
        QListWidget#userListWidget {
            background-color: white;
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
    const QString compact = QString::fromUtf8(QJsonDocument(docObj).toJson(QJsonDocument::Compact));
    ui->roomTextEdit->append(QStringLiteral("[收到数据包] %1").arg(compact));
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
