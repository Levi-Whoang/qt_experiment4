#include "mainwindow.h"
#include "chatserver.h"
#include "ui_mainwindow.h"

#include <QDateTime>
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_chatServer(new ChatServer(this))
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("多线程聊天室服务器 - 李伟煌 (2024414290417)"));
    applyStyles();
    updateServerStatusUi(false);

    connect(m_chatServer, &ChatServer::logMessage,
            this, &MainWindow::logMessage, Qt::QueuedConnection);
    connect(m_chatServer, &ChatServer::onlineUsersChanged,
            this, &MainWindow::onOnlineUsersChanged, Qt::QueuedConnection);
    connect(m_chatServer, &ChatServer::activeThreadCountChanged,
            this, &MainWindow::onActiveThreadCountChanged, Qt::QueuedConnection);

    logMessage(QStringLiteral("服务器就绪，点击“启动服务器”开始监听。"));
}

MainWindow::~MainWindow()
{
    if (m_chatServer) {
        m_chatServer->stopServer();
    }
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
        QLabel#bannerLabel {
            background-color: #009688;
            color: white;
            font-size: 20px;
            font-weight: bold;
            padding: 10px 16px;
            border-radius: 6px;
        }
        QGroupBox {
            font-weight: bold;
            color: #2c3e50;
            border: 1px solid #d0d7de;
            border-radius: 6px;
            margin-top: 8px;
            padding-top: 8px;
            background-color: white;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 12px;
            padding: 0 6px;
        }
        QPlainTextEdit#logEditor {
            border: 1px solid #d0d7de;
            border-radius: 4px;
            background-color: #fafbfc;
            font-family: "Consolas", "Microsoft YaHei UI", monospace;
            font-size: 13px;
            color: #1f2328;
        }
        QListWidget#userListWidget {
            border: 1px solid #d0d7de;
            border-radius: 4px;
            background-color: #fafbfc;
            color: #1f2328;
            font-size: 13px;
        }
        QPushButton {
            background-color: #009688;
            color: white;
            border: none;
            border-radius: 5px;
            padding: 7px 16px;
            font-size: 13px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #00796b;
        }
        QPushButton#clearLogButton {
            background-color: #607d8b;
        }
        QPushButton#clearLogButton:hover {
            background-color: #455a64;
        }
        QSpinBox {
            border: 1px solid #cfd8dc;
            border-radius: 4px;
            padding: 4px 8px;
            background-color: white;
            color: #1f2328;
            selection-background-color: #009688;
            selection-color: white;
        }
    )");
}

void MainWindow::updateServerStatusUi(bool running)
{
    m_serverRunning = running;
    if (running) {
        ui->statusValueLabel->setText(QStringLiteral("运行中 (端口 %1)").arg(ui->portSpinBox->value()));
        ui->statusValueLabel->setStyleSheet("color: #2e7d32; font-weight: bold;");
        ui->startStopButton->setText(QStringLiteral("停止服务器"));
        ui->startStopButton->setStyleSheet(
            "QPushButton { background-color: #d32f2f; color: white; border: none; border-radius: 5px; padding: 7px 16px; font-weight: bold; }"
            "QPushButton:hover { background-color: #b71c1c; }");
        ui->portSpinBox->setEnabled(false);
    } else {
        ui->statusValueLabel->setText(QStringLiteral("已停止"));
        ui->statusValueLabel->setStyleSheet("color: #c62828; font-weight: bold;");
        ui->startStopButton->setText(QStringLiteral("启动服务器"));
        ui->startStopButton->setStyleSheet(
            "QPushButton { background-color: #009688; color: white; border: none; border-radius: 5px; padding: 7px 16px; font-weight: bold; }"
            "QPushButton:hover { background-color: #00796b; }");
        ui->portSpinBox->setEnabled(true);
    }
}

void MainWindow::logMessage(const QString &msg)
{
    const QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    ui->logEditor->appendPlainText(QString("[%1] %2").arg(timestamp, msg));
}

void MainWindow::on_startStopButton_clicked()
{
    if (m_serverRunning) {
        m_chatServer->stopServer();
        updateServerStatusUi(false);
        logMessage(QStringLiteral("服务器已完全停止。"));
    } else {
        const quint16 port = static_cast<quint16>(ui->portSpinBox->value());
        if (!m_chatServer->startServer(port)) {
            QMessageBox::critical(this, QStringLiteral("启动失败"),
                                  QStringLiteral("无法监听端口 %1：%2")
                                      .arg(port)
                                      .arg(m_chatServer->errorString()));
            updateServerStatusUi(false);
            return;
        }
        updateServerStatusUi(true);
    }
}

void MainWindow::on_clearLogButton_clicked()
{
    ui->logEditor->clear();
}

void MainWindow::onOnlineUsersChanged(const QStringList &users)
{
    ui->userListWidget->clear();
    ui->userListWidget->addItems(users);
    ui->onlineCountLabel->setText(QStringLiteral("在线人数：%1").arg(users.size()));
}

void MainWindow::onActiveThreadCountChanged(int count)
{
    ui->threadCountLabel->setText(QStringLiteral("活跃线程：%1").arg(count));
}
