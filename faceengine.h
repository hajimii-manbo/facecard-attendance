#ifndef FACEENGINE_H
#define FACEENGINE_H

#include <QObject>
#include <QImage>
#include <QRect>
#include <QMutex>
#include <QString>
#include <vector>

// SeetaFace6 引擎封装：人脸检测 + 5点关键点 + 特征提取 + 相似度比对
// 采用懒汉单例，界面各处可直接取用；内部用 QMutex 保证同一时刻只跑一次推理
class FaceEngine : public QObject
{
    Q_OBJECT

public:
    ~FaceEngine();

    static FaceEngine *getInstance();
    static void releaseInstance();

    // modelDir 需包含 face_detector.csta / face_landmarker_pts5.csta / face_recognizer.csta
    bool init(const QString &modelDir, QString *errorText = nullptr);
    bool isReady() const;

    // 检测画面中最大的一张脸，输出其特征向量与人脸框；无人脸返回 false
    bool extractFace(const QImage &image,
                     std::vector<float> &feature,
                     QRect &faceRect);

    // 两个特征向量的相似度（0.0 ~ 1.0）
    float compare(const std::vector<float> &a, const std::vector<float> &b);

    // 特征维度（SeetaFace6 为 1024）
    int featureSize() const;

private:
    explicit FaceEngine(QObject *parent = nullptr);
    FaceEngine(const FaceEngine &) = delete;
    FaceEngine &operator=(const FaceEngine &) = delete;

    static FaceEngine *s_instance;

    class Impl;
    Impl *d;

    QMutex m_mutex;
    bool m_ready;
};

#endif // FACEENGINE_H
