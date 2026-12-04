#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("李伟煌的聊天室 (2024414290417)"));
    applyStyles();
    ui->stackedWidget->setCurrentWidget(ui->loginPage);
    ui->targetComboBox->addItem(QStringLiteral("所有人 (群聊)"), QString());

    connect(ui->sayLineEdit, &QLineEdit::returnPressed, this, &MainWindow::on_sayButton_clicked);
    connect(ui->usernameEdit, &QLineEdit::returnPressed, this, &MainWindow::on_loginButton_clicked);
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

void MainWindow::on_loginButton_clicked()
{
    const QString user = ui->usernameEdit->text().trimmed();
    if (user.isEmpty()) {
        ui->loginStatusLabel->setText(QStringLiteral("请输入昵称后再登录。"));
        return;
    }
    ui->loginStatusLabel->clear();
    ui->stackedWidget->setCurrentWidget(ui->chatPage);
    ui->roomTextEdit->append(QStringLiteral("[提示] 界面原型切换至聊天页，昵称：%1").arg(user));
}

void MainWindow::on_sayButton_clicked()
{
    const QString text = ui->sayLineEdit->text().trimmed();
    if (text.isEmpty()) {
        return;
    }
    ui->roomTextEdit->append(QStringLiteral("我: %1").arg(text));
    ui->sayLineEdit->clear();
}

void MainWindow::on_logoutButton_clicked()
{
    ui->stackedWidget->setCurrentWidget(ui->loginPage);
}
