#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "mysqlite.h"
#include "registerdialog.h"
#include "managewindow.h"


namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_btnLogin_clicked();
    void on_btnRegister_clicked();

    // 进入管理主界面
    void openManageWindow(const QString &adminName);

    // 从管理界面返回登录界面
    void onLogoutRequested();

private:
    Ui::MainWindow *ui;

    // 数据库管理对象
    MySqlite *sql;

    // 管理主界面（登录成功后创建，注销时销毁）
    ManageWindow *manageWin;
};

#endif // MAINWINDOW_H
