// faceengine.cpp - SeetaFace6 引擎封装实现
// 参考 03_code_windows 示例，做了两处调整：
//   1) 检测/关键点/特征统一使用 BGR 三通道图（SeetaFace6 官方用法）
//   2) 多张脸时取面积最大的一张，避免背景小人脸干扰

#include "faceengine.h"

#include <seeta/FaceDetector.h>
#include <seeta/FaceLandmarker.h>
#include <seeta/FaceRecognizer.h>
#include <seeta/Common/Struct.h>

#include <QDebug>
#include <QFileInfo>

FaceEngine *FaceEngine::s_instance = nullptr;

class FaceEngine::Impl
{
public:
    Impl() : detector(nullptr), landmarker(nullptr), recognizer(nullptr) {}
    ~Impl()
    {
        delete detector;
        delete landmarker;
        delete recognizer;
    }

    seeta::FaceDetector *detector;
    seeta::FaceLandmarker *landmarker;
    seeta::FaceRecognizer *recognizer;
};

FaceEngine::FaceEngine(QObject *parent) :
    QObject(parent),
    d(new Impl()),
    m_ready(false)
{
}

FaceEngine::~FaceEngine()
{
    delete d;
}

FaceEngine *FaceEngine::getInstance()
{
    if (!s_instance) {
        s_instance = new FaceEngine();
    }
    return s_instance;
}

void FaceEngine::releaseInstance()
{
    if (s_instance) {
        delete s_instance;
        s_instance = nullptr;
    }
}

bool FaceEngine::init(const QString &modelDir, QString *errorText)
{
    if (m_ready) {
        return true;
    }

    const std::string base(modelDir.toLocal8Bit().constData());

    // 先检查三个核心模型是否存在，缺文件时给出明确提示
    const char *names[] = {
        "/face_detector.csta",
        "/face_landmarker_pts5.csta",
        "/face_recognizer.csta"
    };
    for (int i = 0; i < 3; ++i) {
        QString p = modelDir + QString::fromLatin1(names[i]);
        if (!QFileInfo::exists(p)) {
            if (errorText) {
                *errorText = "缺少模型文件：" + p;
            }
            return false;
        }
    }

    try {
        seeta::ModelSetting detSetting(base + "/face_detector.csta",
                                       seeta::ModelSetting::CPU, 0);
        d->detector = new seeta::FaceDetector(detSetting);
        // 最小人脸尺寸 60：摄像头 640x480 下过滤掉过小的误检
        d->detector->set(seeta::FaceDetector::PROPERTY_MIN_FACE_SIZE, 60);

        seeta::ModelSetting lmSetting(base + "/face_landmarker_pts5.csta",
                                      seeta::ModelSetting::CPU, 0);
        d->landmarker = new seeta::FaceLandmarker(lmSetting);

        seeta::ModelSetting rcSetting(base + "/face_recognizer.csta",
                                      seeta::ModelSetting::CPU, 0);
        d->recognizer = new seeta::FaceRecognizer(rcSetting);
    } catch (const std::exception &e) {
        if (errorText) {
            *errorText = QString("SeetaFace6 初始化异常：%1")
                         .arg(QString::fromLocal8Bit(e.what()));
        }
        delete d->detector;   d->detector = nullptr;
        delete d->landmarker; d->landmarker = nullptr;
        delete d->recognizer; d->recognizer = nullptr;
        return false;
    }

    m_ready = true;
    qDebug() << "SeetaFace6 引擎初始化成功，特征维度："
             << d->recognizer->GetExtractFeatureSize();
    return true;
}

bool FaceEngine::isReady() const
{
    return m_ready;
}

int FaceEngine::featureSize() const
{
    if (!m_ready) {
        return 0;
    }
    return d->recognizer->GetExtractFeatureSize();
}

bool FaceEngine::extractFace(const QImage &image,
                             std::vector<float> &feature,
                             QRect &faceRect)
{
    QMutexLocker locker(&m_mutex);

    feature.clear();
    faceRect = QRect();

    if (!m_ready || image.isNull()) {
        return false;
    }

    const QImage rgb = image.convertToFormat(QImage::Format_RGB32);
    const int width = rgb.width();
    const int height = rgb.height();

    // BGR 三通道（SeetaFace6 要求）
    std::vector<unsigned char> bgrData(static_cast<size_t>(width) * height * 3);

    for (int y = 0; y < height; ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(rgb.scanLine(y));
        unsigned char *row = bgrData.data() + static_cast<size_t>(y) * width * 3;

        for (int x = 0; x < width; ++x) {
            const QRgb px = line[x];
            row[x * 3 + 0] = static_cast<unsigned char>(qBlue(px));
            row[x * 3 + 1] = static_cast<unsigned char>(qGreen(px));
            row[x * 3 + 2] = static_cast<unsigned char>(qRed(px));
        }
    }

    SeetaImageData img;
    img.data = bgrData.data();
    img.width = width;
    img.height = height;
    img.channels = 3;

    // 1. 检测人脸，取面积最大的一张
    SeetaFaceInfoArray faces = d->detector->detect(img);

    if (faces.size <= 0) {
        return false;
    }

    int best = 0;
    long long bestArea = 0;
    for (int i = 0; i < faces.size; ++i) {
        long long area = static_cast<long long>(faces.data[i].pos.width)
                         * faces.data[i].pos.height;
        if (area > bestArea) {
            bestArea = area;
            best = i;
        }
    }

    SeetaRect face = faces.data[best].pos;
    faceRect = QRect(face.x, face.y, face.width, face.height);

    // 2. 关键点（pts5 模型为 5 点，用 number() 动态取值更稳妥）
    const int pointCount = d->landmarker->number();
    if (pointCount <= 0) {
        return false;
    }

    std::vector<SeetaPointF> landmarks(pointCount);
    d->landmarker->mark(img, face, landmarks.data());

    // 3. 提取特征向量（1024 维）
    const int size = d->recognizer->GetExtractFeatureSize();
    feature.resize(size);
    d->recognizer->Extract(img, landmarks.data(), feature.data());

    return true;
}

float FaceEngine::compare(const std::vector<float> &a,
                          const std::vector<float> &b)
{
    QMutexLocker locker(&m_mutex);

    if (!m_ready || a.empty() || b.empty()) {
        return 0.0f;
    }

    return d->recognizer->CalculateSimilarity(a.data(), b.data());
}
