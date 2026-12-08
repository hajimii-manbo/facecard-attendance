#include "mycamera.h"

#include <QDebug>
#include <QCameraViewfinderSettings>

MyCamera::MyCamera(QObject *parent) :
    QObject(parent),
    m_camera(nullptr),
    m_capture(nullptr),
    m_timer(new QTimer(this)),
    m_running(false)
{
    connect(m_timer, &QTimer::timeout, this, &MyCamera::onTimerTick);
}

MyCamera::~MyCamera()
{
    stop();
}

bool MyCamera::start(QString *errorText)
{
    if (m_running) {
        return true;
    }

    QList<QCameraInfo> cameras = QCameraInfo::availableCameras();
    if (cameras.isEmpty()) {
        if (errorText) {
            *errorText = "没有检测到摄像头设备";
        }
        return false;
    }

    m_camera = new QCamera(cameras.first(), this);
    m_capture = new QCameraImageCapture(m_camera, this);

    // 640x480 足够做人脸识别，同时降低抓帧与识别开销
    QCameraViewfinderSettings settings;
    settings.setResolution(640, 480);
    m_camera->setViewfinderSettings(settings);

    connect(m_capture, SIGNAL(imageCaptured(int,QImage)),
            this, SLOT(onImageCaptured(int,QImage)));

    m_camera->setCaptureMode(QCamera::CaptureStillImage);
    m_camera->start();

    // start() 为异步过程，这里只判断是否立刻报错；
    // 真正开始出图由定时器里的 ActiveStatus 检查保证
    if (m_camera->error() != QCamera::NoError) {
        if (errorText) {
            *errorText = "摄像头启动失败：" + m_camera->errorString()
                         + "\n可能被其它程序（如相机应用）占用";
        }
        delete m_capture;
        delete m_camera;
        m_capture = nullptr;
        m_camera = nullptr;
        return false;
    }

    m_running = true;
    m_timer->start(250);

    qDebug() << "摄像头已打开：" << cameras.first().description();
    return true;
}

void MyCamera::stop()
{
    m_timer->stop();

    if (m_camera) {
        m_camera->stop();
    }

    delete m_capture;
    delete m_camera;
    m_capture = nullptr;
    m_camera = nullptr;
    m_running = false;
}

bool MyCamera::isRunning() const
{
    return m_running;
}

void MyCamera::setInterval(int ms)
{
    if (ms < 150) {
        ms = 150;
    }
    m_timer->setInterval(ms);
}

void MyCamera::pause()
{
    m_timer->stop();
}

void MyCamera::resume()
{
    if (m_running) {
        m_timer->start();
    }
}

void MyCamera::onImageCaptured(int id, const QImage &image)
{
    Q_UNUSED(id);

    if (image.isNull()) {
        return;
    }

    m_currentFrame = image.convertToFormat(QImage::Format_RGB32);

    // 画面绘制与人脸叠加由界面完成，这里只发原始帧
    emit frameCaptured(m_currentFrame);
}

void MyCamera::onTimerTick()
{
    if (m_running && m_camera && m_capture
        && m_camera->status() == QCamera::ActiveStatus) {
        m_capture->capture();
    }
}
