#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QJsonObject>
#include <QListWidgetItem>
#include <QMainWindow>
#include <QStringList>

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
    void onUserItemDoubleClicked(QListWidgetItem *item);

    void onConnectedToServer();
    void onDisconnectedFromServer();
    void onJsonReceived(const QJsonObject &docObj);
    void onConnectionError(const QString &reason);

private:
    void applyStyles();
    void setLoginBusy(bool busy, const QString &hint = QString());
    void appendSystemMessage(const QString &text, const QString &color = QStringLiteral("#607d8b"));
    void appendChatMessage(const QString &sender, const QString &text);
    void appendPrivateMessage(const QString &sender, const QString &target, const QString &text);
    void updateUserList(const QStringList &users);

    Ui::MainWindow *ui;
    ChatClient *m_chatClient = nullptr;
    QString m_currentUser;
    bool m_manualLogout = false;
};

#endif // MAINWINDOW_H
