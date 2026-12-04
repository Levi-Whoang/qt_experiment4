#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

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

private:
    void applyStyles();
    void updateServerStatusUi(bool running);

    Ui::MainWindow *ui;
    bool m_serverRunning = false;
};

#endif // MAINWINDOW_H
