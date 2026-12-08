
#include "registerdialog.h"
#include "ui_registerdialog.h"

#include <QMessageBox>

RegisterDialog::RegisterDialog(MySqlite *database,
                               QWidget *parent)
    : QDialog(parent),
      ui(new Ui::RegisterDialog),
      sql(database)
{
    ui->setupUi(this);
}

RegisterDialog::~RegisterDialog()
{
    delete ui;
}

void RegisterDialog::on_btnRegister_clicked()
{
    QString name = ui->editName->text().trimmed();
    QString pwd = ui->editPwd->text();
    QString confirmPwd = ui->editConfirmPwd->text();

    if (name.isEmpty() || pwd.isEmpty() || confirmPwd.isEmpty()) {
        QMessageBox::warning(this, "提示", "请填写所有信息！");
        return;
    }

    if (pwd != confirmPwd) {
        QMessageBox::warning(this, "提示", "两次输入的密码不一致！");
        return;
    }

    if (sql->registerAdmin(name, pwd)) {
        QMessageBox::information(this, "注册成功", "管理员账号创建成功！");
        accept();
    } else {
        QMessageBox::warning(
            this, "注册失败",
            "注册失败，请检查用户名是否已存在或数据库是否异常。"
        );
    }
}

void RegisterDialog::on_btnCancel_clicked()
{
    reject();
}
