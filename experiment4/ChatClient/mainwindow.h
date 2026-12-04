#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QJsonObject>
#include <QMainWindow>

class ChatClient;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void on_loginButton_clicked();
    void on_sayButton_clicked();
    void on_logoutButton_clicked();

    void onConnectedToServer();
    void onDisconnectedFromServer();
    void onJsonReceived(const QJsonObject &docObj);
    void onConnectionError(const QString &reason);

private:
    void applyStyles();
    void setLoginBusy(bool busy, const QString &hint = QString());

    Ui::MainWindow *ui;
    ChatClient *m_chatClient = nullptr;
    QString m_currentUser;
    bool m_manualLogout = false;
};

#endif // MAINWINDOW_H
