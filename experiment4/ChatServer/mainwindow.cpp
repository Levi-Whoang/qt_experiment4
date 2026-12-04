#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QDateTime>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("多线程聊天室服务器 - 李伟煌 (2024414290417)"));
    applyStyles();
    updateServerStatusUi(false);
    logMessage(QStringLiteral("服务器界面初始化完成，请点击“启动服务器”开始监听。"));
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::applyStyles()
{
    setStyleSheet(R"(
        QMainWindow {
            background-color: #f4f6f9;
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
    updateServerStatusUi(!m_serverRunning);
    logMessage(m_serverRunning ? QStringLiteral("请求启动服务器（待接入网络模块）")
                               : QStringLiteral("请求停止服务器（待接入网络模块）"));
}

void MainWindow::on_clearLogButton_clicked()
{
    ui->logEditor->clear();
}
