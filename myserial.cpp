#include "myserial.h"
#include <QSerialPortInfo>

MySerial::MySerial(QObject *parent) :
    QObject(parent),
    m_port(new QSerialPort(this))
{
    // 串口有数据时转发给界面
    connect(m_port, &QSerialPort::readyRead,
            this, &MySerial::dataArrived);
}

MySerial::~MySerial()
{
    closePort();
}

QStringList MySerial::scanPorts()
{
    QStringList list;

    foreach (const QSerialPortInfo &info, QSerialPortInfo::availablePorts()) {
        QSerialPort port;
        port.setPort(info);
        // 试开成功才算"可用"，试完立即释放
        if (port.open(QIODevice::ReadWrite)) {
            list << port.portName();
            port.close();
        }
    }

    return list;
}

bool MySerial::openPort(const QString &portName,
                        int baud,
                        int dataBits,
                        const QString &stopBits,
                        const QString &parity,
                        QString *errorText)
{
    if (m_port->isOpen()) {
        m_port->close();
    }

    m_port->setPortName(portName);
    m_port->setBaudRate(baud);

    switch (dataBits) {
    case 5: m_port->setDataBits(QSerialPort::Data5); break;
    case 6: m_port->setDataBits(QSerialPort::Data6); break;
    case 7: m_port->setDataBits(QSerialPort::Data7); break;
    default: m_port->setDataBits(QSerialPort::Data8); break;
    }

    if (stopBits == "1") {
        m_port->setStopBits(QSerialPort::OneStop);
    } else if (stopBits == "1.5") {
        m_port->setStopBits(QSerialPort::OneAndHalfStop);
    } else {
        m_port->setStopBits(QSerialPort::TwoStop);
    }

    if (parity == "奇校验") {
        m_port->setParity(QSerialPort::OddParity);
    } else if (parity == "偶校验") {
        m_port->setParity(QSerialPort::EvenParity);
    } else {
        m_port->setParity(QSerialPort::NoParity);
    }

    m_port->setFlowControl(QSerialPort::NoFlowControl);

    if (!m_port->open(QIODevice::ReadWrite)) {
        if (errorText) {
            *errorText = m_port->errorString();
        }
        return false;
    }

    return true;
}

void MySerial::closePort()
{
    if (m_port->isOpen()) {
        m_port->close();
    }
}

bool MySerial::isOpen() const
{
    return m_port->isOpen();
}

void MySerial::sendCommand(const QString &cmd)
{
    if (!m_port->isOpen()) {
        return;
    }

    // 固件按行解析指令，统一用 \r\n 结尾
    QByteArray data = cmd.toLatin1();
    data.append("\r\n");
    m_port->write(data);
}
