#ifndef MYCAMERA_H
#define MYCAMERA_H

#include <QObject>
#include <QCamera>
#include <QCameraInfo>
#include <QCameraImageCapture>
#include <QTimer>
#include <QImage>
#include <QLabel>

// 摄像头管理类：只负责打开摄像头、定时抓帧、把画面显示到指定 QLabel
// 人脸识别由 FaceEngine 独立完成，便于其它页面按需调用
class MyCamera : public QObject
{
    Q_OBJECT

public:
    explicit MyCamera(QObject *parent = nullptr);
    ~MyCamera();

    // 打开摄像头开始抓帧；失败时 errorText 带回原因
    bool start(QString *errorText = nullptr);
    void stop();
    bool isRunning() const;

    // 抓帧间隔（毫秒），默认 200ms，识别较重时不宜过快
    void setInterval(int ms);

    QImage currentFrame() const { return m_currentFrame; }

    // 暂停取帧（录入人脸期间冻结画面用）
    void pause();
    void resume();

signals:
    // 每取到一帧发射一次，外部连接后可做人脸识别
    void frameCaptured(const QImage &image);

private slots:
    void onImageCaptured(int id, const QImage &image);
    void onTimerTick();

private:
    QCamera *m_camera;
    QCameraImageCapture *m_capture;
    QTimer *m_timer;
    QImage m_currentFrame;
    bool m_running;
};

#endif // MYCAMERA_H
