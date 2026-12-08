
#ifndef REGISTERDIALOG_H
#define REGISTERDIALOG_H

#include <QDialog>
#include "mysqlite.h"

namespace Ui {
class RegisterDialog;
}

class RegisterDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RegisterDialog(MySqlite *database,
                            QWidget *parent = nullptr);
    ~RegisterDialog();

private slots:
    void on_btnRegister_clicked();
    void on_btnCancel_clicked();

private:
    Ui::RegisterDialog *ui;
    MySqlite *sql;
};

#endif // REGISTERDIALOG_H
