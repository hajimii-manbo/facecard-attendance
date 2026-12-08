#include "managewindow.h"
#include "ui_managewindow.h"

#include <QCloseEvent>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QPainter>
#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTextStream>
#include <QFile>
#include <QPushButton>

ManageWindow::ManageWindow(MySqlite *database,
                           const QString &adminName,
                           QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::ManageWindow),
    sql(database),
    admin(adminName),
    serial(new MySerial(this)),
    camera(new MyCamera(this)),
    faceEnrolling(false),
    registerFlag(0),
    walletPendingOp(0),
    walletOpAmount(0)
{
    ui->setupUi(this);

    setWindowTitle("员工管理系统 - 管理主界面（当前管理员：" + adminName + "）");

    // 性别下拉框
    ui->comboEmpSex->addItem("男");
    ui->comboEmpSex->addItem("女");

    ui->spinEmpAge->setRange(0, 100);
    ui->spinEmpAge->setValue(25);

    ui->editEmpSearch->setPlaceholderText("输入姓名或卡号，支持模糊匹配");
    ui->editCheckCard->setPlaceholderText("输入员工卡号后回车或点击打卡");

    setupTables();

    // 考勤查询默认区间：本月 1 号到今天
    QDate today = QDate::currentDate();
    ui->dateRcFrom->setDisplayFormat("yyyy-MM-dd");
    ui->dateRcTo->setDisplayFormat("yyyy-MM-dd");
    ui->dateRcFrom->setDate(QDate(today.year(), today.month(), 1));
    ui->dateRcTo->setDate(today);

    connect(ui->btnEmpRefresh, &QPushButton::clicked,
            this, &ManageWindow::refreshEmployees);
    connect(ui->btnEmpSearch, &QPushButton::clicked,
            this, &ManageWindow::searchEmployees);
    connect(ui->btnEmpAdd, &QPushButton::clicked,
            this, &ManageWindow::addEmployee);
    connect(ui->btnEmpUpdate, &QPushButton::clicked,
            this, &ManageWindow::updateEmployee);
    connect(ui->btnEmpDelete, &QPushButton::clicked,
            this, &ManageWindow::deleteEmployee);
    connect(ui->btnEmpClear, &QPushButton::clicked,
            this, &ManageWindow::clearForm);
    connect(ui->tableEmployee, &QTableWidget::cellClicked,
            this, &ManageWindow::onRowClicked);

    connect(ui->btnCheckIn, &QPushButton::clicked,
            this, &ManageWindow::doCheckIn);
    connect(ui->btnTodayRefresh, &QPushButton::clicked,
            this, &ManageWindow::refreshToday);

    connect(ui->btnRcQuery, &QPushButton::clicked,
            this, &ManageWindow::queryRecords);
    connect(ui->btnRcExport, &QPushButton::clicked,
            this, &ManageWindow::exportRecords);

    connect(ui->btnScanPort, &QPushButton::clicked,
            this, &ManageWindow::scanPorts);
    connect(ui->btnOpenPort, &QPushButton::clicked,
            this, &ManageWindow::openRfidPort);
    connect(ui->btnClosePort, &QPushButton::clicked,
            this, &ManageWindow::closeRfidPort);
    connect(ui->btnGetCard, &QPushButton::clicked,
            this, &ManageWindow::requestGetCard);
    connect(ui->btnWalletGetCard, &QPushButton::clicked,
            this, &ManageWindow::walletGetCard);
    connect(ui->btnWalletInit, &QPushButton::clicked,
            this, &ManageWindow::walletInit);
    connect(ui->btnWalletAdd, &QPushButton::clicked,
            this, &ManageWindow::walletAdd);
    connect(ui->btnWalletDel, &QPushButton::clicked,
            this, &ManageWindow::walletDel);
    connect(ui->btnWalletBalance, &QPushButton::clicked,
            this, &ManageWindow::walletBalance);
    connect(ui->btnEmpGetCard, &QPushButton::clicked,
            this, &ManageWindow::getCardForEmployee);

    connect(serial, &MySerial::dataArrived,
            this, &ManageWindow::onSerialData);

    connect(ui->btnCamStart, &QPushButton::clicked,
            this, &ManageWindow::startCamera);
    connect(ui->btnCamStop, &QPushButton::clicked,
            this, &ManageWindow::stopCamera);
    connect(ui->btnFaceEnroll, &QPushButton::clicked,
            this, &ManageWindow::enrollFace);

    connect(camera, &MyCamera::frameCaptured,
            this, &ManageWindow::onFrameCaptured);

    refreshFaceBase();

    scanPorts();

    connect(ui->actionLogout, &QAction::triggered,
            this, &ManageWindow::logout);

    refreshEmployees();
    refreshToday();
    queryRecords();
}

ManageWindow::~ManageWindow()
{
    delete ui;
}

void ManageWindow::setupTables()
{
    // 员工表
    ui->tableEmployee->setColumnCount(5);
    ui->tableEmployee->setHorizontalHeaderLabels(
        QStringList() << "姓名" << "年龄" << "性别" << "卡号" << "人脸");
    ui->tableEmployee->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);
    ui->tableEmployee->verticalHeader()->setVisible(false);
    ui->tableEmployee->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableEmployee->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableEmployee->setAlternatingRowColors(true);

    // 今日打卡表
    ui->tableToday->setColumnCount(3);
    ui->tableToday->setHorizontalHeaderLabels(
        QStringList() << "卡号" << "姓名" << "打卡时间");
    ui->tableToday->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);
    ui->tableToday->verticalHeader()->setVisible(false);
    ui->tableToday->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableToday->setAlternatingRowColors(true);

    // 考勤记录表
    ui->tableRecord->setColumnCount(3);
    ui->tableRecord->setHorizontalHeaderLabels(
        QStringList() << "卡号" << "姓名" << "打卡时间");
    ui->tableRecord->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);
    ui->tableRecord->verticalHeader()->setVisible(false);
    ui->tableRecord->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableRecord->setAlternatingRowColors(true);
}

// ==================== 员工管理 ====================

void ManageWindow::refreshEmployees()
{
    fillEmployeeTable(sql->allEmployees());
    ui->labelEmpCount->setText(
        QString("员工总数：%1").arg(sql->employeeCount()));
    ui->statusBar->showMessage("已显示全部员工", 3000);
}

void ManageWindow::searchEmployees()
{
    QString kw = ui->editEmpSearch->text().trimmed();

    if (kw.isEmpty()) {
        refreshEmployees();
        return;
    }

    fillEmployeeTable(sql->searchEmployees(kw));
    ui->statusBar->showMessage("搜索完成：" + kw, 3000);
}

void ManageWindow::fillEmployeeTable(const QList<Employee> &list)
{
    ui->tableEmployee->setRowCount(list.size());

    for (int i = 0; i < list.size(); ++i) {
        const Employee &emp = list.at(i);

        ui->tableEmployee->setItem(i, 0, new QTableWidgetItem(emp.name));
        ui->tableEmployee->setItem(i, 1,
                                   new QTableWidgetItem(QString::number(emp.age)));
        ui->tableEmployee->setItem(i, 2, new QTableWidgetItem(emp.sex));
        ui->tableEmployee->setItem(i, 3, new QTableWidgetItem(emp.card));

        QTableWidgetItem *faceItem = new QTableWidgetItem(
            emp.hasFace() ? "已录入" : "未录入");
        if (!emp.hasFace()) {
            faceItem->setForeground(QBrush(QColor(200, 120, 0)));
        } else {
            faceItem->setForeground(QBrush(QColor(0, 150, 60)));
        }
        ui->tableEmployee->setItem(i, 4, faceItem);
    }

    currentCard.clear();
    refreshFaceBase();
}

void ManageWindow::onRowClicked()
{
    int row = selectedRow();
    if (row < 0) {
        return;
    }

    Employee emp = tableToEmployee(row);
    currentCard = emp.card;

    ui->editEmpName->setText(emp.name);
    ui->spinEmpAge->setValue(emp.age);
    ui->comboEmpSex->setCurrentText(emp.sex);
    ui->editEmpCard->setText(emp.card);

    ui->statusBar->showMessage("已选中员工：" + emp.name + "（" + emp.card + "）", 3000);
}

Employee ManageWindow::tableToEmployee(int row) const
{
    Employee emp;
    emp.name = ui->tableEmployee->item(row, 0)->text();
    emp.age = ui->tableEmployee->item(row, 1)->text().toInt();
    emp.sex = ui->tableEmployee->item(row, 2)->text();
    emp.card = ui->tableEmployee->item(row, 3)->text();
    return emp;
}

Employee ManageWindow::formToEmployee() const
{
    Employee emp;
    emp.name = ui->editEmpName->text().trimmed();
    emp.age = ui->spinEmpAge->value();
    emp.sex = ui->comboEmpSex->currentText();
    emp.card = ui->editEmpCard->text().trimmed();
    return emp;
}

int ManageWindow::selectedRow() const
{
    return ui->tableEmployee->currentRow();
}

QString ManageWindow::selectedCard() const
{
    int row = selectedRow();
    if (row < 0 || row >= ui->tableEmployee->rowCount()) {
        return QString();
    }
    if (!ui->tableEmployee->item(row, 3)) {
        return QString();
    }
    return ui->tableEmployee->item(row, 3)->text();
}

void ManageWindow::addEmployee()
{
    Employee emp = formToEmployee();

    if (emp.name.isEmpty() || emp.card.isEmpty()) {
        QMessageBox::warning(this, "提示", "请填写姓名和卡号！");
        return;
    }

    if (!sql->addEmployee(emp)) {
        QMessageBox::warning(this, "添加失败", sql->lastError());
        return;
    }

    QMessageBox::information(this, "添加成功",
                             "员工 " + emp.name + " 已录入。");
    clearForm();
    refreshEmployees();
}

void ManageWindow::updateEmployee()
{
    int row = selectedRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先在表格中点击选中要修改的员工！");
        return;
    }

    QString oldCard = selectedCard();
    Employee emp = formToEmployee();

    if (emp.name.isEmpty() || emp.card.isEmpty()) {
        QMessageBox::warning(this, "提示", "请填写姓名和卡号！");
        return;
    }

    if (!sql->updateEmployee(oldCard, emp)) {
        QMessageBox::warning(this, "修改失败", sql->lastError());
        return;
    }

    QMessageBox::information(this, "修改成功",
                             "员工 " + emp.name + " 的信息已更新。");
    refreshEmployees();
}

void ManageWindow::deleteEmployee()
{
    QString card = selectedCard();
    if (card.isEmpty()) {
        QMessageBox::warning(this, "提示", "请先在表格中点击选中要删除的员工！");
        return;
    }

    int row = selectedRow();
    QString name = row >= 0 ? tableToEmployee(row).name : card;

    if (QMessageBox::question(
            this, "确认删除",
            "确定删除员工 " + name + "（卡号 " + card + "）吗？\n"
            "该员工的考勤历史记录将被保留。",
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    if (!sql->deleteEmployee(card)) {
        QMessageBox::warning(this, "删除失败", sql->lastError());
        return;
    }

    ui->statusBar->showMessage("已删除员工：" + name, 3000);
    clearForm();
    refreshEmployees();
}

void ManageWindow::clearForm()
{
    ui->editEmpName->clear();
    ui->editEmpCard->clear();
    ui->spinEmpAge->setValue(25);
    ui->comboEmpSex->setCurrentIndex(0);
    currentCard.clear();
    ui->tableEmployee->clearSelection();
}

// ==================== 考勤打卡 ====================

void ManageWindow::doCheckIn()
{
    QString card = ui->editCheckCard->text().trimmed();

    if (card.isEmpty()) {
        QMessageBox::warning(this, "提示", "请输入员工卡号！");
        return;
    }

    if (!sql->checkIn(card)) {
        QMessageBox::warning(this, "打卡失败", sql->lastError());
        return;
    }

    ui->statusBar->showMessage("打卡成功：" + card, 3000);
    ui->editCheckCard->clear();
    refreshToday();
}

void ManageWindow::refreshToday()
{
    QList<CardRecord> list = sql->todayRecords();
    fillCheckInTable(list);
    ui->labelTodayCount->setText(
        QString("今日已打卡人数：%1").arg(list.size()));
}

void ManageWindow::fillCheckInTable(const QList<CardRecord> &list)
{
    ui->tableToday->setRowCount(list.size());

    for (int i = 0; i < list.size(); ++i) {
        const CardRecord &rec = list.at(i);

        ui->tableToday->setItem(i, 0, new QTableWidgetItem(rec.card));
        ui->tableToday->setItem(i, 1,
                                new QTableWidgetItem(rec.name.isEmpty()
                                                     ? "(已删除员工)"
                                                     : rec.name));
        ui->tableToday->setItem(i, 2, new QTableWidgetItem(rec.time));
    }
}

// ==================== 考勤记录 ====================

void ManageWindow::queryRecords()
{
    QString card = ui->editRcCard->text().trimmed();
    QString from = ui->dateRcFrom->date().toString("yyyy-MM-dd");
    QString to = ui->dateRcTo->date().toString("yyyy-MM-dd");

    if (from > to) {
        QMessageBox::warning(this, "提示", "起始日期不能晚于结束日期！");
        return;
    }

    recordCache = sql->queryRecords(card, from, to);
    fillRecordTable(recordCache);
    ui->labelRcCount->setText(
        QString("记录条数：%1（区间 %2 ~ %3）")
        .arg(recordCache.size()).arg(from).arg(to));
}

void ManageWindow::fillRecordTable(const QList<CardRecord> &list)
{
    ui->tableRecord->setRowCount(list.size());

    for (int i = 0; i < list.size(); ++i) {
        const CardRecord &rec = list.at(i);

        ui->tableRecord->setItem(i, 0, new QTableWidgetItem(rec.card));
        ui->tableRecord->setItem(i, 1,
                                 new QTableWidgetItem(rec.name.isEmpty()
                                                      ? "(已删除员工)"
                                                      : rec.name));
        ui->tableRecord->setItem(i, 2, new QTableWidgetItem(rec.time));
    }
}

void ManageWindow::exportRecords()
{
    if (recordCache.isEmpty()) {
        QMessageBox::information(this, "提示", "当前没有可导出的记录，请先查询。");
        return;
    }

    QString defaultName = QString("考勤记录_%1.csv")
                          .arg(QDate::currentDate().toString("yyyyMMdd"));

    QString fileName = QFileDialog::getSaveFileName(
        this, "导出考勤记录", defaultName, "CSV 文件 (*.csv)");

    if (fileName.isEmpty()) {
        return;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "导出失败", "无法写入文件：" + fileName);
        return;
    }

    QTextStream out(&file);
    out.setCodec("UTF-8");
    out << "\xEF\xBB\xBF";              // BOM，方便 Excel 直接打开
    out << "卡号,姓名,打卡时间\n";

    for (int i = 0; i < recordCache.size(); ++i) {
        const CardRecord &rec = recordCache.at(i);
        out << rec.card << ','
            << (rec.name.isEmpty() ? "(已删除员工)" : rec.name) << ','
            << rec.time << '\n';
    }

    file.close();

    QMessageBox::information(this, "导出成功",
                             QString("已导出 %1 条记录到：\n%2")
                             .arg(recordCache.size()).arg(fileName));
}

// ==================== 其他 ====================

void ManageWindow::logout()
{
    if (QMessageBox::question(this, "注销",
                              "确定退出当前管理员登录吗？",
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    emit logoutRequested();
}

void ManageWindow::closeEvent(QCloseEvent *event)
{
    event->accept();
}

// ==================== RFID 刷卡 ====================

void ManageWindow::appendRfidLog(const QString &text)
{
    QString stamp = QDateTime::currentDateTime().toString("hh:mm:ss");
    ui->textRfidLog->appendPlainText("[" + stamp + "] " + text);
}

QString ManageWindow::parseCardNumber(const QByteArray &raw) const
{
    // 单片机固件按 UTF-8 发送中文，如："卡号:65-bc-5e-6"
    QString text = QString::fromUtf8(raw);

    // 匹配"卡号"后面紧跟的十六进制串（形如 65-bc-5e-6，末段可能无补零）
    QRegularExpression re("卡号\\s*[:：]?\\s*([0-9a-fA-F]+(?:-[0-9a-fA-F]+)+)");
    QRegularExpressionMatch m = re.match(text);

    if (m.hasMatch()) {
        return m.captured(1).toLower();
    }

    return QString();
}

void ManageWindow::handleSwipedCard(const QString &card)
{
    if (registerFlag == 1) {
        // 员工注册模式：卡号填回员工编辑区，不打卡
        ui->editEmpCard->setText(card);
        registerFlag = 0;
        ui->tabWidget->setCurrentWidget(ui->tabEmployee);
        appendRfidLog("卡号已填入员工注册区：" + card);
        return;
    }

    if (registerFlag == 2 || walletPendingOp > 0) {
        // 余额页：刷卡只用于识别当前卡片，不触发考勤打卡
        ui->labelWalletCard->setText(card);
        if (registerFlag == 2) {
            registerFlag = 0;
            appendWalletLog("已识别卡片：" + card);
            // 识别到卡片后自动读出当前余额
            walletPendingOp = 4;
            serial->sendCommand("balance 1 2");
            appendWalletLog("发送指令 >> balance 1 2（读取余额）");
        } else {
            appendWalletLog("当前操作卡片：" + card);
        }
        return;
    }

    ui->labelLastCard->setText(card);

    if (!ui->checkAutoCheckIn->isChecked()) {
        appendRfidLog("收到卡号（自动打卡已关闭）：" + card);
        return;
    }

    if (sql->employeeExists(card)) {
        if (sql->isCheckedInToday(card)) {
            appendRfidLog("今日已打卡，不重复记录：" + card);
            ui->statusBar->showMessage("该卡今日已打卡：" + card, 5000);
        } else if (sql->checkIn(card)) {
            appendRfidLog("刷卡打卡成功：" + card);
            ui->statusBar->showMessage("刷卡打卡成功：" + card, 5000);
            refreshToday();
            queryRecords();
        } else {
            appendRfidLog("打卡写入失败：" + sql->lastError());
        }
    } else {
        appendRfidLog("无效卡（未在员工表中注册）：" + card);
        ui->statusBar->showMessage("无效卡：" + card, 5000);
    }
}

void ManageWindow::scanPorts()
{
    QString current = ui->comboPort->currentText();
    ui->comboPort->clear();
    ui->comboPort->addItems(MySerial::scanPorts());

    int idx = ui->comboPort->findText(current);
    if (idx >= 0) {
        ui->comboPort->setCurrentIndex(idx);
    }

    if (ui->comboPort->count() == 0) {
        appendRfidLog("未发现可用串口，请检查 USB 转串口线是否插好、驱动是否安装");
    } else {
        appendRfidLog(QString("发现 %1 个可用串口").arg(ui->comboPort->count()));
    }
}

void ManageWindow::openRfidPort()
{
    if (serial->isOpen()) {
        appendRfidLog("串口已经是打开状态");
        return;
    }

    if (ui->comboPort->currentText().isEmpty()) {
        QMessageBox::warning(this, "提示", "请先选择串口，可点击“扫描串口”重新检测。");
        return;
    }

    QString err;
    bool ok = serial->openPort(ui->comboPort->currentText(),
                               ui->comboBaud->currentText().toInt(),
                               ui->comboDataBits->currentText().toInt(),
                               ui->comboStopBits->currentText(),
                               ui->comboParity->currentText(),
                               &err);

    if (!ok) {
        ui->labelPortState->setText("状态：打开失败");
        QMessageBox::warning(this, "打开串口失败",
                             err + "\n\n常见原因：该串口正被串口调试助手等程序占用，"
                                   "请先关闭占用程序再重试。");
        return;
    }

    ui->labelPortState->setText(QString("状态：已打开 %1 @ %2-8-%3-%4")
                                .arg(ui->comboPort->currentText())
                                .arg(ui->comboBaud->currentText())
                                .arg(ui->comboStopBits->currentText())
                                .arg(ui->comboParity->currentText()));
    appendRfidLog("串口已打开，把卡放到读卡器上即可");
}

void ManageWindow::closeRfidPort()
{
    serial->closePort();
    ui->labelPortState->setText("状态：未打开");
    appendRfidLog("串口已关闭");
}

// 找出字节流末尾不完整的 UTF-8 序列长度（0 表示无残缺）
static int incompleteUtf8Tail(const QByteArray &data)
{
    // UTF-8 单个字符最多 4 字节，只需回看末尾 3 字节
    for (int back = 1; back <= 3 && back <= data.size(); ++back) {
        unsigned char c = static_cast<unsigned char>(data.at(data.size() - back));

        if ((c & 0x80) == 0) {
            return 0;                      // 末尾是 ASCII，无残缺
        }
        if ((c & 0xE0) == 0xC0) {          // 2 字节序列首字节
            return back < 2 ? back : 0;
        }
        if ((c & 0xF0) == 0xE0) {          // 3 字节序列首字节（汉字常见）
            return back < 3 ? back : 0;
        }
        if ((c & 0xF8) == 0xF0) {          // 4 字节序列首字节
            return back < 4 ? back : 0;
        }
        // 其余为续字节(10xxxxxx)，继续往前找首字节
    }
    return 0;
}

void ManageWindow::onSerialData()
{
    QByteArray raw = serial->port()->readAll();

    // 汉字可能被帧边界劈成两半：把残缺尾部暂扣，下一帧拼回再解码
    QByteArray data = displayCarry + raw;
    int carry = incompleteUtf8Tail(data);
    displayCarry = carry > 0 ? data.right(carry) : QByteArray();
    if (carry > 0) {
        data.chop(carry);
    }

    appendRfidLog("单片机 << " + QString::fromUtf8(data).trimmed());

    // 余额页需要关心回帧里的余额与操作结果
    processWalletResponse(QString::fromUtf8(data));

    // 数据可能分帧到达（如 "卡号:65" + "-bc-5e-6"），先累积再解析
    serialBuffer += raw;

    QString card = parseCardNumber(serialBuffer);
    if (!card.isEmpty()) {
        serialBuffer.clear();
        handleSwipedCard(card);
    } else if (serialBuffer.size() > 4096) {
        // 防止一直收不到卡号导致缓冲无限增长
        serialBuffer.clear();
    }
}

void ManageWindow::requestGetCard()
{
    if (!serial->isOpen()) {
        QMessageBox::warning(this, "提示", "请先打开串口。");
        return;
    }
    serial->sendCommand("get");
    appendRfidLog("发送指令 >> get");
}

void ManageWindow::getCardForEmployee()
{
    if (!serial->isOpen()) {
        QMessageBox::warning(this, "提示",
                             "串口未打开。请先切到“串口调试”页签打开串口，"
                             "或直接在卡号框手工输入卡号。");
        return;
    }

    registerFlag = 1;
    serial->sendCommand("get");
    appendRfidLog("发送指令 >> get（员工注册模式，等待刷卡）");
    QMessageBox::information(this, "请刷卡",
                             "请把员工卡放到读卡器上，卡号会自动填入卡号输入框。");
}

void ManageWindow::appendWalletLog(const QString &text)
{
    QString stamp = QDateTime::currentDateTime().toString("hh:mm:ss");
    ui->textWalletLog->appendPlainText("[" + stamp + "] " + text);
}

void ManageWindow::processWalletResponse(const QString &text)
{
    if (walletPendingOp == 0) {
        return;
    }

    walletTextBuffer += text;

    // 注意：固件密钥认证会先打印"失败"再自动重试成功，
    // 因此不能一见"失败"就判定操作失败，以是否读到余额数字为准。

    // 成功回帧带余额数字，如 "1扇区2块余额: 70"
    QRegularExpression balRe("余额\\s*[:：]?\\s*(-?\\d+)");
    QRegularExpressionMatch m = balRe.match(walletTextBuffer);

    if (m.hasMatch()) {
        int balance = m.captured(1).toInt();
        ui->labelBalance->setText(QString::number(balance));

        QString what;
        switch (walletPendingOp) {
        case 1: what = "初始化成功"; break;
        case 2: what = QString("充值 %1 成功").arg(walletOpAmount); break;
        case 3: what = QString("扣款 %1 成功").arg(walletOpAmount); break;
        default: what = "读取余额成功"; break;
        }
        appendWalletLog(what + "，当前余额：" + QString::number(balance));

        // 扣款后余额为负说明卡内金额不足
        if (walletPendingOp == 3 && balance < 0) {
            appendWalletLog("警告：余额已为负数，请提醒该员工充值。");
        }

        walletPendingOp = 0;
        walletTextBuffer.clear();
        return;
    }

    // 防止长时间等不到结果导致状态卡死
    if (walletTextBuffer.size() > 2048) {
        walletPendingOp = 0;
        walletTextBuffer.clear();
    }
}

void ManageWindow::walletGetCard()
{
    if (!serial->isOpen()) {
        QMessageBox::warning(this, "提示",
                             "串口未打开。请先切到“串口调试”页签打开串口。");
        return;
    }

    registerFlag = 2;
    serial->sendCommand("get");
    appendWalletLog("发送指令 >> get（等待刷卡识别卡片）");
    QMessageBox::information(this, "请刷卡",
                             "请把要操作的卡放到读卡器上，"
                             "系统会自动识别卡号并读出当前余额。");
}

void ManageWindow::walletInit()
{
    if (!serial->isOpen()) {
        QMessageBox::warning(this, "提示", "请先在“串口调试”页签打开串口。");
        return;
    }

    walletPendingOp = 1;
    walletTextBuffer.clear();
    serial->sendCommand("init 1 2");
    appendWalletLog("发送指令 >> init 1 2（充值/扣款前需初始化一次）");
}

void ManageWindow::walletAdd()
{
    if (!serial->isOpen()) {
        QMessageBox::warning(this, "提示", "请先在“串口调试”页签打开串口。");
        return;
    }

    int amount = ui->spinAmount->value();
    if (amount <= 0) {
        QMessageBox::warning(this, "提示", "请输入大于 0 的充值金额。");
        return;
    }

    walletOpAmount = amount;
    walletPendingOp = 2;
    walletTextBuffer.clear();

    QString cmd = QString("add 1 2 %1").arg(amount);
    serial->sendCommand(cmd);
    appendWalletLog("发送指令 >> " + cmd);
}

void ManageWindow::walletDel()
{
    if (!serial->isOpen()) {
        QMessageBox::warning(this, "提示", "请先在“串口调试”页签打开串口。");
        return;
    }

    int amount = ui->spinAmount->value();
    if (amount <= 0) {
        QMessageBox::warning(this, "提示", "请输入大于 0 的扣款金额。");
        return;
    }

    walletOpAmount = amount;
    walletPendingOp = 3;
    walletTextBuffer.clear();

    QString cmd = QString("del 1 2 %1").arg(amount);
    serial->sendCommand(cmd);
    appendWalletLog("发送指令 >> " + cmd);
}

void ManageWindow::walletBalance()
{
    if (!serial->isOpen()) {
        QMessageBox::warning(this, "提示", "请先在“串口调试”页签打开串口。");
        return;
    }

    walletPendingOp = 4;
    walletTextBuffer.clear();
    serial->sendCommand("balance 1 2");
    appendWalletLog("发送指令 >> balance 1 2");
}

// ==================== 人脸考勤 ====================

// 依次在常见位置寻找模型目录，找到含 face_recognizer.csta 的那个
static QString findSeetaModelDir()
{
    QStringList candidates;

    candidates << QApplication::applicationDirPath() + "/models";
    candidates << QDir::currentPath() + "/models";

    const QByteArray root = qgetenv("SEETA_ROOT");
    if (!root.isEmpty()) {
        candidates << QString::fromLocal8Bit(root) + "/models";
    }

    candidates << "D:/Qt/tools/SeetaFace6/models";

    foreach (const QString &dir, candidates) {
        if (QFileInfo::exists(dir + "/face_recognizer.csta")) {
            return QDir(dir).absolutePath();
        }
    }

    return candidates.last();
}

void ManageWindow::appendFaceLog(const QString &text)
{
    QString stamp = QDateTime::currentDateTime().toString("hh:mm:ss");
    ui->textFaceLog->appendPlainText("[" + stamp + "] " + text);
}

bool ManageWindow::ensureFaceEngine()
{
    FaceEngine *engine = FaceEngine::getInstance();

    if (engine->isReady()) {
        return true;
    }

    const QString modelDir = findSeetaModelDir();
    QString err;

    if (!engine->init(modelDir, &err)) {
        QMessageBox::critical(this, "人脸识别引擎初始化失败",
                              err + "\n\n模型目录：" + modelDir);
        return false;
    }

    appendFaceLog("SeetaFace6 引擎初始化成功，模型目录：" + modelDir);
    appendFaceLog("人脸特征维度：" + QString::number(engine->featureSize()));
    return true;
}

void ManageWindow::refreshFaceBase()
{
    faceBase = sql->employeesWithFace();
    ui->labelFaceBase->setText(
        QString("人脸底库：%1 人").arg(faceBase.size()));
}

void ManageWindow::startCamera()
{
    if (camera->isRunning()) {
        ui->labelFaceResult->setText("识别状态：摄像头已在运行");
        return;
    }

    if (!ensureFaceEngine()) {
        return;
    }

    if (faceBase.isEmpty()) {
        QMessageBox::information(
            this, "提示",
            "当前还没有任何员工录入人脸。\n"
            "摄像头仍会打开，可先确认画面与人脸框，再选员工录入人脸。");
    }

    QString err;
    if (!camera->start(&err)) {
        ui->labelFaceResult->setText("识别状态：摄像头打开失败");
        QMessageBox::warning(this, "摄像头打开失败", err);
        return;
    }

    ui->labelFaceResult->setText("识别状态：摄像头运行中，请正对镜头");
    appendFaceLog("摄像头已打开");
}

void ManageWindow::stopCamera()
{
    camera->stop();
    faceEnrolling = false;
    lastFaceMatchName.clear();
    ui->labelCamView->setText("摄像头画面（点击“打开摄像头”后显示）");
    ui->labelFaceResult->setText("识别状态：已关闭");
    appendFaceLog("摄像头已关闭");
}

void ManageWindow::showCameraFrame(const QImage &image, const QRect &faceRect)
{
    if (image.isNull()) {
        return;
    }

    const QSize target = ui->labelCamView->size();
    QPixmap pm = QPixmap::fromImage(image)
                 .scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    // 人脸框坐标要按缩放比例换算到显示图上
    if (!faceRect.isEmpty() && image.width() > 0) {
        const double s = double(pm.width()) / double(image.width());

        QRect r(int(faceRect.left() * s), int(faceRect.top() * s),
                int(faceRect.width() * s), int(faceRect.height() * s));

        QPainter painter(&pm);
        QPen pen(faceEnrolling ? QColor(255, 180, 0) : QColor(0, 220, 80));
        pen.setWidth(3);
        painter.setPen(pen);
        painter.drawRect(r);

        painter.setFont(QFont("Microsoft YaHei", 10, QFont::Bold));
        painter.drawText(r.left(), r.top() > 18 ? r.top() - 6 : r.bottom() + 16,
                         faceEnrolling ? "录入中" : "已检测到人");
    }

    ui->labelCamView->setPixmap(pm);
}

Employee ManageWindow::matchFace(const std::vector<float> &feature,
                                 float &bestScore)
{
    Employee matched;
    bestScore = 0.0f;

    if (feature.empty() || faceBase.isEmpty()) {
        return matched;
    }

    FaceEngine *engine = FaceEngine::getInstance();

    for (int i = 0; i < faceBase.size(); ++i) {
        const float score = engine->compare(feature, faceBase.at(i).feature);
        if (score > bestScore) {
            bestScore = score;
            matched = faceBase.at(i);
        }
    }

    return matched;
}

void ManageWindow::onFrameCaptured(const QImage &image)
{
    FaceEngine *engine = FaceEngine::getInstance();
    if (!engine->isReady()) {
        showCameraFrame(image, QRect());
        return;
    }

    std::vector<float> feature;
    QRect faceRect;

    if (!engine->extractFace(image, feature, faceRect)) {
        showCameraFrame(image, QRect());
        ui->labelFaceResult->setText("识别状态：未检测到人，请正对镜头并保持光线充足");
        ui->labelFaceSim->setText("相似度：--");
        lastFaceMatchName.clear();

        if (faceEnrolling) {
            // 录入过程中没脸，继续等待下一帧
            return;
        }
        return;
    }

    showCameraFrame(image, faceRect);

    // ---- 录入模式：把这一帧的特征写进目标员工 ----
    if (faceEnrolling) {
        camera->pause();

        if (sql->updateFaceFeature(faceEnrollTarget, feature)) {
            appendFaceLog("人脸录入成功，卡号：" + faceEnrollTarget);
            QMessageBox::information(this, "录入成功",
                                     "已保存该员工的人脸特征，现在可刷脸打卡。");
        } else {
            appendFaceLog("人脸录入失败：" + sql->lastError());
            QMessageBox::warning(this, "录入失败", sql->lastError());
        }

        faceEnrolling = false;
        faceEnrollTarget.clear();
        ui->labelFaceResult->setText("识别状态：录入结束，回到识别模式");

        refreshEmployees();
        camera->resume();
        return;
    }

    // ---- 识别模式 ----
    float score = 0.0f;
    const Employee matched = matchFace(feature, score);

    ui->labelFaceSim->setText(QString("相似度：%1")
                              .arg(score, 0, 'f', 3));

    const QString matchedName =
        (score >= 0.75f && matched.hasFace()) ? matched.name : QString();

    if (matchedName.isEmpty()) {
        ui->labelFaceResult->setText(
            QString("识别状态：未匹配到员工（最高相似度 %1）")
            .arg(score, 0, 'f', 3));
        lastFaceMatchName.clear();
        return;
    }

    ui->labelFaceResult->setText(
        QString("识别状态：%1（%2）相似度 %3")
        .arg(matchedName, matched.card)
        .arg(score, 0, 'f', 3));

    // 识别结果没变化时不重复写日志
    if (matchedName == lastFaceMatchName) {
        return;
    }
    lastFaceMatchName = matchedName;

    if (!ui->checkFaceAutoCheckIn->isChecked()) {
        appendFaceLog("识别到 " + matchedName + "（自动打卡未开启）");
        return;
    }

    if (sql->isCheckedInToday(matched.card)) {
        appendFaceLog(matchedName + " 今日已打卡，不重复记录");
        ui->statusBar->showMessage(matchedName + " 今日已打卡", 5000);
    } else if (sql->checkIn(matched.card)) {
        appendFaceLog("人脸打卡成功：" + matchedName + "（" + matched.card + "）");
        ui->statusBar->showMessage("人脸打卡成功：" + matchedName, 5000);
        refreshToday();
        queryRecords();
    } else {
        appendFaceLog("人脸打卡写入失败：" + sql->lastError());
    }
}

void ManageWindow::enrollFace()
{
    QString card = selectedCard();

    if (card.isEmpty()) {
        QMessageBox::warning(this, "提示",
                             "请先在“员工管理”页签的表格中选中要录入人脸的员工。");
        return;
    }

    if (!camera->isRunning()) {
        QMessageBox::warning(this, "提示", "请先点击“打开摄像头”并开始预览画面。");
        return;
    }

    if (!ensureFaceEngine()) {
        return;
    }

    const int row = selectedRow();
    const QString name = row >= 0 ? tableToEmployee(row).name : card;

    if (QMessageBox::question(
            this, "确认录入",
            "即将为员工 " + name + "（" + card + "）录入人脸。\n"
            "请正对摄像头，保持光线充足、面部无遮挡，然后点“是”开始抓拍。")
        != QMessageBox::Yes) {
        return;
    }

    faceEnrollTarget = card;
    faceEnrolling = true;
    lastFaceMatchName.clear();

    // 立即抓一帧，避免等到下一轮定时器
    camera->resume();
    ui->labelFaceResult->setText("识别状态：正在为 " + name + " 录入人脸…");
    appendFaceLog("开始录入人脸：" + name + "（" + card + "）");
}
