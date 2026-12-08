#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QDebug>
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow),
    sql(new MySqlite(this)),
    manageWin(nullptr)
{
    ui->setupUi(this);

    // 初始化数据库
    if (sql->initDataBase("employee.db")) {
        // 创建管理员、员工、考勤三张表
        sql->createTables();
        ui->statusBar->showMessage("数据库就绪", 3000);
    } else {
        QMessageBox::warning(this, "错误",
                             "数据库初始化失败，部分功能将不可用！");
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}


void MainWindow::on_btnLogin_clicked()
{
    // 获取输入框中的用户名和密码
    QString name = ui->editName->text().trimmed();
    QString pwd = ui->editPwd->text();

    // 检查输入是否为空
    if (name.isEmpty() || pwd.isEmpty()) {
        QMessageBox::warning(
            this,
            "提示",
            "用户名和密码不能为空！"
        );
        return;
    }

    // 验证管理员账号和密码
    if (sql->checkAdminLogin(name, pwd)) {
        ui->editPwd->clear();
        openManageWindow(name);
    } else {
        QMessageBox::warning(
            this,
            "登录失败",
            "用户名或密码错误！"
        );
    }
}

void MainWindow::on_btnRegister_clicked()
{
    // 创建注册窗口，并传入当前数据库对象
    RegisterDialog dialog(sql, this);

    // 以模态方式显示注册窗口
    dialog.exec();
}

void MainWindow::openManageWindow(const QString &adminName)
{
    if (manageWin) {
        manageWin->raise();
        manageWin->activateWindow();
        return;
    }

    manageWin = new ManageWindow(sql, adminName);
    connect(manageWin, &ManageWindow::logoutRequested,
            this, &MainWindow::onLogoutRequested);
    connect(manageWin, &QObject::destroyed, this, [this]() {
        manageWin = nullptr;
    });

    manageWin->show();

    // 登录窗口收起，避免误以为还是登录态
    hide();
}

void MainWindow::onLogoutRequested()
{
    if (manageWin) {
        manageWin->deleteLater();
        manageWin = nullptr;
    }

    show();
    raise();
    activateWindow();
    ui->statusBar->showMessage("已注销登录", 3000);
}
