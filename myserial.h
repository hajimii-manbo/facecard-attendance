#ifndef MYSERIAL_H
#define MYSERIAL_H

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QStringList>

// 封装 STM32+RC522 读卡器的串口通信
class MySerial : public QObject
{
    Q_OBJECT

public:
    explicit MySerial(QObject *parent = nullptr);
    ~MySerial();

    // 扫描当前可打开的串口名列表（如 COM3）
    static QStringList scanPorts();

    // 按界面参数配置并打开串口，失败时 errorText 带回原因
    bool openPort(const QString &portName,
                  int baud,
                  int dataBits,
                  const QString &stopBits,
                  const QString &parity,
                  QString *errorText = nullptr);

    void closePort();
    bool isOpen() const;

    // 向单片机发送一条指令（如 "get"、"add 1 2 100"），自动补行尾
    void sendCommand(const QString &cmd);

    // 供界面连接 readyRead 信号用
    QSerialPort *port() const { return m_port; }

signals:
    // 转发串口数据到达信号，便于界面统一处理
    void dataArrived();

private:
    QSerialPort *m_port;
};

#endif // MYSERIAL_H
