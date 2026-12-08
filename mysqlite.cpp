#include "mysqlite.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QDebug>
#include <QDate>
#include <QDateTime>

MySqlite::MySqlite(QObject *parent)
    : QObject(parent)
{
}

bool MySqlite::initDataBase(const QString &dbName)
{
    // 如果数据库连接还没有创建，就创建一个 SQLite 连接
    if (!db.isValid()) {
        db = QSqlDatabase::addDatabase("QSQLITE");
    }

    db.setDatabaseName(dbName);

    if (!db.open()) {
        m_lastError = db.lastError().text();
        qDebug() << "数据库打开失败：" << m_lastError;
        return false;
    }

    qDebug() << "数据库打开成功：" << dbName;
    return true;
}

bool MySqlite::createTables()
{
    if (!db.isOpen()) {
        m_lastError = "数据库尚未打开";
        qDebug() << m_lastError;
        return false;
    }

    QSqlQuery query(db);

    // 管理员表
    QString adminSql =
        "CREATE TABLE IF NOT EXISTS admin ("
        "name TEXT NOT NULL PRIMARY KEY,"
        "pwd TEXT NOT NULL)";

    if (!query.exec(adminSql)) {
        m_lastError = query.lastError().text();
        qDebug() << "创建管理员表失败：" << m_lastError;
        return false;
    }

    // 员工表
    QString userSql =
        "CREATE TABLE IF NOT EXISTS user ("
        "name TEXT NOT NULL,"
        "age INTEGER CHECK(age >= 0 AND age <= 100),"
        "sex TEXT NOT NULL CHECK(sex IN ('男','女')),"
        "card TEXT NOT NULL PRIMARY KEY,"
        "feature BLOB)";

    if (!query.exec(userSql)) {
        m_lastError = query.lastError().text();
        qDebug() << "创建员工表失败：" << m_lastError;
        return false;
    }

    // 旧版本数据库没有 feature 列，这里补上；已存在时 SQLite 会报错，忽略即可
    QSqlQuery alter(db);
    if (!alter.exec("ALTER TABLE user ADD COLUMN feature BLOB")) {
        qDebug() << "feature 列已存在或无需添加";
    }

    // 考勤记录表
    QString cardSql =
        "CREATE TABLE IF NOT EXISTS card ("
        "card TEXT NOT NULL,"
        "time TEXT NOT NULL)";

    if (!query.exec(cardSql)) {
        m_lastError = query.lastError().text();
        qDebug() << "创建考勤表失败：" << m_lastError;
        return false;
    }

    qDebug() << "三张数据表创建成功";
    return true;
}


bool MySqlite::registerAdmin(const QString &name,
                             const QString &pwd)
{
    // 检查输入是否为空
    if (name.trimmed().isEmpty() || pwd.isEmpty()) {
        m_lastError = "用户名或密码不能为空";
        qDebug() << "注册失败：" << m_lastError;
        return false;
    }

    QSqlQuery query(db);

    // 检查用户名是否已存在
    query.prepare("SELECT name FROM admin WHERE name = :name");
    query.bindValue(":name", name.trimmed());

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "检查管理员失败：" << m_lastError;
        return false;
    }

    if (query.next()) {
        m_lastError = "用户名已存在";
        qDebug() << "注册失败：" << m_lastError;
        return false;
    }

    // 插入管理员账号
    query.prepare(
        "INSERT INTO admin (name, pwd) "
        "VALUES (:name, :pwd)"
    );

    query.bindValue(":name", name.trimmed());
    query.bindValue(":pwd", pwd);

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "管理员注册失败：" << m_lastError;
        return false;
    }

    qDebug() << "管理员注册成功";
    return true;
}

bool MySqlite::checkAdminLogin(const QString &name,
                               const QString &pwd)
{
    if (name.trimmed().isEmpty() || pwd.isEmpty()) {
        m_lastError = "用户名或密码不能为空";
        qDebug() << "登录失败：" << m_lastError;
        return false;
    }

    QSqlQuery query(db);

    query.prepare(
        "SELECT name FROM admin "
        "WHERE name = :name AND pwd = :pwd"
    );

    query.bindValue(":name", name.trimmed());
    query.bindValue(":pwd", pwd);

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "管理员登录验证失败：" << m_lastError;
        return false;
    }

    if (query.next()) {
        qDebug() << "管理员登录验证通过";
        return true;
    }

    m_lastError = "用户名或密码错误";
    qDebug() << "登录失败：" << m_lastError;
    return false;
}

// ==================== 员工管理 ====================

bool MySqlite::addEmployee(const Employee &emp)
{
    if (emp.name.trimmed().isEmpty() || emp.card.trimmed().isEmpty()) {
        m_lastError = "姓名和卡号不能为空";
        return false;
    }

    if (emp.age < 0 || emp.age > 100) {
        m_lastError = "年龄需在 0 到 100 之间";
        return false;
    }

    if (emp.sex != "男" && emp.sex != "女") {
        m_lastError = "性别只能是男或女";
        return false;
    }

    QSqlQuery query(db);

    query.prepare(
        "INSERT INTO user (name, age, sex, card, feature) "
        "VALUES (:name, :age, :sex, :card, :feature)"
    );

    query.bindValue(":name", emp.name.trimmed());
    query.bindValue(":age", emp.age);
    query.bindValue(":sex", emp.sex);
    query.bindValue(":card", emp.card.trimmed());
    query.bindValue(":feature", featuresToBlob(emp.feature));

    if (!query.exec()) {
        QString err = query.lastError().text();
        if (err.contains("UNIQUE", Qt::CaseInsensitive)
            || err.contains("PRIMARY", Qt::CaseInsensitive)) {
            m_lastError = "该卡号已存在：" + emp.card.trimmed();
        } else {
            m_lastError = err;
        }
        qDebug() << "添加员工失败：" << m_lastError;
        return false;
    }

    qDebug() << "添加员工成功：" << emp.name.trimmed();
    return true;
}

bool MySqlite::updateEmployee(const QString &oldCard, const Employee &emp)
{
    if (oldCard.trimmed().isEmpty()) {
        m_lastError = "请先选择要修改的员工";
        return false;
    }

    if (emp.name.trimmed().isEmpty() || emp.card.trimmed().isEmpty()) {
        m_lastError = "姓名和卡号不能为空";
        return false;
    }

    if (emp.age < 0 || emp.age > 100) {
        m_lastError = "年龄需在 0 到 100 之间";
        return false;
    }

    if (emp.sex != "男" && emp.sex != "女") {
        m_lastError = "性别只能是男或女";
        return false;
    }

    QSqlQuery query(db);

    // 编辑区未带人脸特征时保留库中原值，避免只改年龄就丢了人脸
    query.prepare(
        "UPDATE user SET name = :name, age = :age, sex = :sex, card = :card, "
        "feature = CASE WHEN :hasface = 1 THEN :feature ELSE feature END "
        "WHERE card = :oldcard"
    );

    query.bindValue(":name", emp.name.trimmed());
    query.bindValue(":age", emp.age);
    query.bindValue(":sex", emp.sex);
    query.bindValue(":card", emp.card.trimmed());
    query.bindValue(":hasface", emp.hasFace() ? 1 : 0);
    query.bindValue(":feature", featuresToBlob(emp.feature));
    query.bindValue(":oldcard", oldCard.trimmed());

    if (!query.exec()) {
        QString err = query.lastError().text();
        if (err.contains("UNIQUE", Qt::CaseInsensitive)
            || err.contains("PRIMARY", Qt::CaseInsensitive)) {
            m_lastError = "该卡号已被其他员工使用：" + emp.card.trimmed();
        } else {
            m_lastError = err;
        }
        qDebug() << "修改员工失败：" << m_lastError;
        return false;
    }

    if (query.numRowsAffected() <= 0) {
        m_lastError = "未找到卡号为 " + oldCard.trimmed() + " 的员工";
        qDebug() << "修改员工失败：" << m_lastError;
        return false;
    }

    // 卡号变更时同步更新历史考勤记录，避免记录失联
    if (oldCard.trimmed() != emp.card.trimmed()) {
        QSqlQuery sync(db);
        sync.prepare("UPDATE card SET card = :newcard WHERE card = :oldcard");
        sync.bindValue(":newcard", emp.card.trimmed());
        sync.bindValue(":oldcard", oldCard.trimmed());
        if (!sync.exec()) {
            qDebug() << "同步考勤记录卡号失败：" << sync.lastError().text();
        }
    }

    qDebug() << "修改员工成功：" << emp.name.trimmed();
    return true;
}

bool MySqlite::deleteEmployee(const QString &card){
    if (card.trimmed().isEmpty()) {
        m_lastError = "请先选择要删除的员工";
        return false;
    }

    QSqlQuery query(db);
    query.prepare("DELETE FROM user WHERE card = :card");
    query.bindValue(":card", card.trimmed());

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "删除员工失败：" << m_lastError;
        return false;
    }

    if (query.numRowsAffected() <= 0) {
        m_lastError = "未找到卡号为 " + card.trimmed() + " 的员工";
        qDebug() << "删除员工失败：" << m_lastError;
        return false;
    }

    qDebug() << "删除员工成功：" << card.trimmed();
    return true;
}

bool MySqlite::employeeExists(const QString &card)
{
    if (card.trimmed().isEmpty()) {
        return false;
    }

    QSqlQuery query(db);
    query.prepare("SELECT card FROM user WHERE card = :card");
    query.bindValue(":card", card.trimmed());

    return query.exec() && query.next();
}

QList<Employee> MySqlite::allEmployees()
{
    QSqlQuery query(db);
    query.exec("SELECT name, age, sex, card, feature FROM user ORDER BY card");
    return fetchEmployees(query);
}

QList<Employee> MySqlite::employeesWithFace()
{
    QSqlQuery query(db);
    query.exec("SELECT name, age, sex, card, feature FROM user "
               "WHERE feature IS NOT NULL ORDER BY card");
    return fetchEmployees(query);
}

QList<Employee> MySqlite::searchEmployees(const QString &keyword)
{
    QList<Employee> list;

    if (keyword.trimmed().isEmpty()) {
        return allEmployees();
    }

    QSqlQuery query(db);
    query.prepare(
        "SELECT name, age, sex, card, feature FROM user "
        "WHERE name LIKE :kw1 OR card LIKE :kw2 "
        "ORDER BY card"
    );

    QString like = "%" + keyword.trimmed() + "%";
    query.bindValue(":kw1", like);
    query.bindValue(":kw2", like);

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "查询员工失败：" << m_lastError;
    }

    return fetchEmployees(query);
}

int MySqlite::employeeCount()
{
    QSqlQuery query(db);
    if (query.exec("SELECT COUNT(*) FROM user") && query.next()) {
        return query.value(0).toInt();
    }
    return 0;
}

// ==================== 考勤管理 ====================

bool MySqlite::checkIn(const QString &card)
{
    if (card.trimmed().isEmpty()) {
        m_lastError = "卡号不能为空";
        return false;
    }

    if (!employeeExists(card)) {
        m_lastError = "卡号不存在，请先录入该员工";
        return false;
    }

    QSqlQuery query(db);
    query.prepare("SELECT time FROM card WHERE card = :card AND time LIKE :day");
    query.bindValue(":card", card.trimmed());
    query.bindValue(":day", QDate::currentDate().toString("yyyy-MM-dd") + "%");

    if (query.exec() && query.next()) {
        m_lastError = "该员工今日已打卡：" + query.value(0).toString();
        return false;
    }

    query.prepare("INSERT INTO card (card, time) VALUES (:card, :time)");
    query.bindValue(":card", card.trimmed());
    query.bindValue(":time",
                    QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "打卡失败：" << m_lastError;
        return false;
    }

    qDebug() << "打卡成功：" << card.trimmed();
    return true;
}

bool MySqlite::isCheckedInToday(const QString &card)
{
    QSqlQuery query(db);
    query.prepare("SELECT time FROM card WHERE card = :card AND time LIKE :day");
    query.bindValue(":card", card.trimmed());
    query.bindValue(":day", QDate::currentDate().toString("yyyy-MM-dd") + "%");

    return query.exec() && query.next();
}

QList<CardRecord> MySqlite::todayRecords()
{
    QSqlQuery query(db);
    query.prepare(
        "SELECT card.card, card.time, user.name FROM card "
        "LEFT JOIN user ON user.card = card.card "
        "WHERE card.time LIKE :day ORDER BY card.time DESC"
    );
    query.bindValue(":day", QDate::currentDate().toString("yyyy-MM-dd") + "%");

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "查询今日考勤失败：" << m_lastError;
    }

    return fetchRecords(query);
}

QList<CardRecord> MySqlite::queryRecords(const QString &card,
                                         const QString &fromDate,
                                         const QString &toDate)
{
    QString sql =
        "SELECT card.card, card.time, user.name FROM card "
        "LEFT JOIN user ON user.card = card.card WHERE 1 = 1";

    QSqlQuery query(db);

    if (!card.trimmed().isEmpty()) {
        sql += " AND card.card LIKE :card";
    }
    if (!fromDate.isEmpty()) {
        sql += " AND substr(card.time, 1, 10) >= :from";
    }
    if (!toDate.isEmpty()) {
        sql += " AND substr(card.time, 1, 10) <= :to";
    }
    sql += " ORDER BY card.time DESC LIMIT 2000";

    query.prepare(sql);

    if (!card.trimmed().isEmpty()) {
        query.bindValue(":card", "%" + card.trimmed() + "%");
    }
    if (!fromDate.isEmpty()) {
        query.bindValue(":from", fromDate);
    }
    if (!toDate.isEmpty()) {
        query.bindValue(":to", toDate);
    }

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "查询考勤记录失败：" << m_lastError;
    }

    return fetchRecords(query);
}

// ==================== 内部辅助 ====================

QList<Employee> MySqlite::fetchEmployees(QSqlQuery &query)
{
    QList<Employee> list;

    while (query.next()) {
        Employee emp;
        emp.name = query.value("name").toString();
        emp.age = query.value("age").toInt();
        emp.sex = query.value("sex").toString();
        emp.card = query.value("card").toString();

        if (query.record().indexOf("feature") >= 0) {
            emp.feature = blobToFeatures(query.value("feature").toByteArray());
        }

        list.append(emp);
    }

    return list;
}

QList<CardRecord> MySqlite::fetchRecords(QSqlQuery &query)
{
    QList<CardRecord> list;

    while (query.next()) {
        CardRecord rec;
        rec.card = query.value("card").toString();
        rec.time = query.value("time").toString();
        rec.name = query.value("name").toString();
        list.append(rec);
    }

    return list;
}

bool MySqlite::updateFaceFeature(const QString &card,
                                 const std::vector<float> &feature)
{
    if (card.trimmed().isEmpty()) {
        m_lastError = "请先指定员工卡号";
        return false;
    }

    if (feature.empty()) {
        m_lastError = "人脸特征为空，请先在画面中检测到人脸";
        return false;
    }

    QSqlQuery query(db);
    query.prepare("UPDATE user SET feature = :feature WHERE card = :card");
    query.bindValue(":feature", featuresToBlob(feature));
    query.bindValue(":card", card.trimmed());

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qDebug() << "写入人脸特征失败：" << m_lastError;
        return false;
    }

    if (query.numRowsAffected() <= 0) {
        m_lastError = "未找到卡号为 " + card.trimmed() + " 的员工";
        return false;
    }

    qDebug() << "人脸特征写入成功：" << card.trimmed();
    return true;
}

QByteArray MySqlite::featuresToBlob(const std::vector<float> &features)
{
    if (features.empty()) {
        return QByteArray();
    }

    // 直接按 float 数组原样序列化为二进制
    return QByteArray(reinterpret_cast<const char *>(features.data()),
                      static_cast<int>(features.size() * sizeof(float)));
}

std::vector<float> MySqlite::blobToFeatures(const QByteArray &blob)
{
    std::vector<float> features;

    if (blob.isEmpty() || blob.size() % static_cast<int>(sizeof(float)) != 0) {
        return features;
    }

    const float *data = reinterpret_cast<const float *>(blob.constData());
    features.assign(data, data + blob.size() / static_cast<int>(sizeof(float)));
    return features;
}
