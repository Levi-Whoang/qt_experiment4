#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStringList>

class ChatServer;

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

public slots:
    void logMessage(const QString &msg);

private slots:
    void on_startStopButton_clicked();
    void on_clearLogButton_clicked();
    void onOnlineUsersChanged(const QStringList &users);
    void onActiveThreadCountChanged(int count);

private:
    void applyStyles();
    void updateServerStatusUi(bool running);

    Ui::MainWindow *ui;
    ChatServer *m_chatServer = nullptr;
    bool m_serverRunning = false;
};

#endif // MAINWINDOW_H
