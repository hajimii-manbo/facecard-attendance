#ifndef MYSQLITE_H
#define MYSQLITE_H

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QList>
#include <vector>

// 员工信息，对应 user 表
struct Employee
{
    QString name;
    int age;
    QString sex;
    QString card;

    // 人脸特征向量（SeetaFace6 提取，1024 维），为空表示尚未录入人脸
    std::vector<float> feature;

    Employee()
        : age(0)
    {
    }

    Employee(const QString &n, int a, const QString &s, const QString &c)
        : name(n), age(a), sex(s), card(c)
    {
    }

    bool hasFace() const { return !feature.empty(); }
};

// 考勤记录，对应 card 表（附带关联到的员工姓名）
struct CardRecord
{
    QString card;
    QString name;
    QString time;
};

class MySqlite : public QObject
{
    Q_OBJECT

public:
    explicit MySqlite(QObject *parent = nullptr);

    // 初始化数据库
    bool initDataBase(const QString &dbName);

    // 创建数据表
    bool createTables();

    // 注册管理员
    bool registerAdmin(const QString &name, const QString &pwd);

    // 验证管理员登录
    bool checkAdminLogin(const QString &name, const QString &pwd);

    // ---------------- 员工管理 ----------------
    // 新增员工
    bool addEmployee(const Employee &emp);

    // 修改员工（oldCard 为修改前的卡号，允许同时修改卡号本身）
    bool updateEmployee(const QString &oldCard, const Employee &emp);

    // 删除员工（保留其历史考勤记录）
    bool deleteEmployee(const QString &card);

    // 录入/更新员工人脸特征（1024 维 float 向量）
    bool updateFaceFeature(const QString &card, const std::vector<float> &feature);

    // 判断卡号是否已存在
    bool employeeExists(const QString &card);

    // 全部员工
    QList<Employee> allEmployees();

    // 仅已录入人脸特征的员工（刷脸比对底库）
    QList<Employee> employeesWithFace();

    // 按姓名或卡号模糊查询
    QList<Employee> searchEmployees(const QString &keyword);

    // 员工总数
    int employeeCount();

    // ---------------- 考勤管理 ----------------
    // 打卡（写入当前时间）
    bool checkIn(const QString &card);

    // 当日是否已打卡
    bool isCheckedInToday(const QString &card);

    // 今日打卡记录
    QList<CardRecord> todayRecords();

    // 按卡号（可空，支持模糊）与日期区间查询考勤记录
    QList<CardRecord> queryRecords(const QString &card,
                                   const QString &fromDate,
                                   const QString &toDate);

    // 最近一次失败原因，供界面提示使用
    QString lastError() const { return m_lastError; }

private:
    // 从查询结果中提取员工列表
    QList<Employee> fetchEmployees(QSqlQuery &query);

    // 从查询结果中提取考勤记录列表
    QList<CardRecord> fetchRecords(QSqlQuery &query);

    // float 向量 <-> BLOB 字节流
    static QByteArray featuresToBlob(const std::vector<float> &features);
    static std::vector<float> blobToFeatures(const QByteArray &blob);

    QSqlDatabase db;
    QString m_lastError;
};

#endif // MYSQLITE_H
