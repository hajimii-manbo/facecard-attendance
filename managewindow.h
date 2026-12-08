#ifndef MANAGEWINDOW_H
#define MANAGEWINDOW_H

#include <QMainWindow>
#include <QList>
#include <vector>
#include "mysqlite.h"
#include "myserial.h"
#include "mycamera.h"
#include "faceengine.h"

namespace Ui {
class ManageWindow;
}

class ManageWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ManageWindow(MySqlite *database,
                          const QString &adminName,
                          QWidget *parent = nullptr);
    ~ManageWindow();

signals:
    // 请求返回登录界面
    void logoutRequested();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    // 员工管理
    void refreshEmployees();
    void searchEmployees();
    void addEmployee();
    void updateEmployee();
    void deleteEmployee();
    void clearForm();
    void onRowClicked();

    // 考勤打卡
    void doCheckIn();
    void refreshToday();

    // 考勤记录
    void queryRecords();
    void exportRecords();

    // RFID 刷卡（串口调试页）
    void scanPorts();
    void openRfidPort();
    void closeRfidPort();
    void onSerialData();
    void requestGetCard();
    void getCardForEmployee();

    // 余额管理页
    void walletGetCard();
    void walletInit();
    void walletAdd();
    void walletDel();
    void walletBalance();

    // 人脸考勤页
    void startCamera();
    void stopCamera();
    void onFrameCaptured(const QImage &image);
    void enrollFace();
    void refreshFaceBase();

    // 菜单
    void logout();

private:
    void setupTables();
    void fillEmployeeTable(const QList<Employee> &list);
    void fillCheckInTable(const QList<CardRecord> &list);
    void fillRecordTable(const QList<CardRecord> &list);
    int selectedRow() const;
    QString selectedCard() const;
    Employee formToEmployee() const;
    Employee tableToEmployee(int row) const;
    void appendRfidLog(const QString &text);
    void appendWalletLog(const QString &text);
    void appendFaceLog(const QString &text);
    // 处理单片机回帧：余额显示、充值扣款确认等
    void processWalletResponse(const QString &text);
    // 从累计的原始字节流中解析卡号，解析不到返回空串
    QString parseCardNumber(const QByteArray &raw) const;
    void handleSwipedCard(const QString &card);
    // 保证 SeetaFace6 引擎已初始化，失败弹窗提示
    bool ensureFaceEngine();
    // 在指定底库中比对人脸特征，返回匹配员工，未匹配返回空列表
    Employee matchFace(const std::vector<float> &feature, float &bestScore);
    // 把画面与人脸框绘制到预览标签
    void showCameraFrame(const QImage &image, const QRect &faceRect);

    Ui::ManageWindow *ui;

    MySqlite *sql;
    QString admin;

    // 串口通信对象
    MySerial *serial;

    // 摄像头对象与人脸引擎
    MyCamera *camera;

    // 人脸底库缓存（含特征），每次录入或员工变动后刷新
    QList<Employee> faceBase;

    // 置 1 表示正在为指定员工录入人脸
    bool faceEnrolling;

    // 录入人脸时目标员工的卡号
    QString faceEnrollTarget;

    // 上一次识别到并显示的匹配姓名，用于抑制每帧重复刷屏
    QString lastFaceMatchName;

    // 置 1 表示下一次收到的卡号要填回员工编辑区（注册模式）
    int registerFlag;

    // 余额页：最近一次发起的钱包操作，用于解析回帧
    // 0=无 1=初始化 2=充值 3=扣款 4=查余额
    int walletPendingOp;

    // 余额页：本次操作提交的金额，用于回帧校验提示
    int walletOpAmount;

    // 余额页：累积待解析的单片机回帧文本（余额数字可能被拆帧）
    QString walletTextBuffer;

    // 累积未处理的串口原始字节，用于跨帧拼出一条完整卡号
    QByteArray serialBuffer;

    // 显示用：扣住帧尾被拆散的半个中文字符，与下一帧拼接后解码
    QByteArray displayCarry;

    // 当前选中的员工卡号，用于修改/删除
    QString currentCard;

    // 考勤记录查询结果缓存，用于导出
    QList<CardRecord> recordCache;
};

#endif // MANAGEWINDOW_H
