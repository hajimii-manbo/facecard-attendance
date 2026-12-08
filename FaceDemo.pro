#-------------------------------------------------
#
# 人脸识别+刷卡考勤系统（Qt 5.12 MinGW 版）
# 在 Qt Creator 中打开本工程即可直接构建并运行：
#   - SeetaFace6 的 14 个 DLL 与 models 会在每次
#     构建结束后自动拷贝到 exe 所在目录
#   - 若库不在默认位置，设置环境变量 SEETA_ROOT 指向
#     包含 include / lib / models 的根目录即可
#
#-------------------------------------------------

QT       += core gui sql serialport multimedia multimediawidgets

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = FaceDemo
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

CONFIG += c++11

SOURCES += \
        main.cpp \
        mainwindow.cpp \
    mysqlite.cpp \
    registerdialog.cpp \
    managewindow.cpp \
    myserial.cpp \
    mycamera.cpp \
    faceengine.cpp

HEADERS += \
        mainwindow.h \
    mysqlite.h \
    registerdialog.h \
    managewindow.h \
    myserial.h \
    mycamera.h \
    faceengine.h

FORMS += \
        mainwindow.ui \
    registerdialog.ui \
    managewindow.ui

# -------------------------------------------------
# SeetaFace6 库配置（自动检测 Windows/Linux）
# -------------------------------------------------
win32 {
    SEETA_ROOT = $$(SEETA_ROOT)
    isEmpty(SEETA_ROOT) {
        SEETA_ROOT = D:/Qt/tools/SeetaFace6
    }
    INCLUDEPATH += $$SEETA_ROOT/include
    LIBS += -L$$SEETA_ROOT/lib \
            -lSeetaFaceDetector600 \
            -lSeetaFaceLandmarker600 \
            -lSeetaFaceRecognizer610 \
            -lSeetaAuthorize \
            -ltennis \
            -lORZ
}
unix {
    SEETA_ROOT = $$(SEETA_ROOT)
    isEmpty(SEETA_ROOT) {
        SEETA_ROOT = /opt/seetaface6
    }
    INCLUDEPATH += $$SEETA_ROOT/include
    LIBS += -L$$SEETA_ROOT/lib \
            -lSeetaFaceDetector600 \
            -lSeetaFaceLandmarker600 \
            -lSeetaFaceRecognizer610 \
            -lSeetaAuthorize \
            -ltennis \
            -lORZ
}

# -------------------------------------------------
# 构建后自动部署运行库：
# 把 SeetaFace6 的 DLL 和 models 拷到 exe 目录，
# Creator 里点"运行"就能直接跑，无需手动复制。
# -------------------------------------------------
win32 {
    CONFIG(debug, debug|release) {
        RUN_DIR = $$OUT_PWD/debug
    } else {
        RUN_DIR = $$OUT_PWD/release
    }

    DEPLOY_SCRIPT = $$shell_path($$PWD/deploy_seeta.bat)

    QMAKE_POST_LINK += $$DEPLOY_SCRIPT $$shell_path($$RUN_DIR)
}

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
