#-------------------------------------------------
#
# FIMTrack Project (modernized for Conda/Pixi)
# Cross-platform: macOS (Intel & ARM), Linux, Windows
#
#-------------------------------------------------

QT       += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets printsupport

TARGET = FIMTrack
TEMPLATE = app
DEFINES += FIMTRACK_VERSION=\\\"2.1.0\\\"
RESOURCES += GUI/AppIcon.qrc

# --- Include modular components ---
include(Algorithm/algorithm.pri)
include(Data/data.pri)
include(Control/control.pri)
include(Utility/utility.pri)
include(Configuration/configuration.pri)
include(GUI/GUI.pri)
include(Main/main.pri)
include(Calculation/calculation.pri)

# --- Build configuration ---
CONFIG  += app_bundle
CONFIG  += release

CONFIG(debug, debug|release) {
    DESTDIR     = build/debug/bin
    OBJECTS_DIR = build/debug
    MOC_DIR     = build/debug
    RCC_DIR     = build/debug
    UI_DIR      = build/debug
} else {
    DESTDIR     = build/release/bin
    OBJECTS_DIR = build/release
    MOC_DIR     = build/release
    RCC_DIR     = build/release
    UI_DIR      = build/release
}

# --- Universal compiler settings ---


# --- Prefer pkg-config for OpenCV (works across OSes in Conda/Pixi) ---
CONFIG += link_pkgconfig
PKGCONFIG += opencv4

# ============================================================
# macOS
# ============================================================
macx {
    message("Building for macOS")
    QMAKE_MACOSX_DEPLOYMENT_TARGET = 13.0
    QMAKE_CXXFLAGS += -stdlib=libc++ -Wall
    
    

    # Fallback for local Homebrew or system builds
    exists(/opt/homebrew/include/opencv4/opencv2/core.hpp) {
        message("Using Homebrew OpenCV paths")
        INCLUDEPATH += /opt/homebrew/include/opencv4
        LIBS += -L/opt/homebrew/lib \
                -lopencv_core \
                -lopencv_highgui \
                -lopencv_imgproc
    }

    QMAKE_CXXFLAGS_WARN_ON = -Wno-unused-variable -Wno-reorder
}

# ============================================================
# Linux
# ============================================================
unix:!macx {
    message("Building for Linux")
    QMAKE_CXXFLAGS += -std=c++11 -Wall -pedantic -Wno-unknown-pragmas

    # Fallback for system OpenCV
    exists(/usr/include/opencv4/opencv2/core.hpp) {
        message("Using system OpenCV paths")
        INCLUDEPATH += /usr/include/opencv4
        LIBS += -lopencv_core \
                -lopencv_highgui \
                -lopencv_imgproc
    }
    QMAKE_CXXFLAGS_WARN_ON = -Wno-unused-variable -Wno-reorder
}

# ============================================================
# Windows
# ============================================================
win32 {
    message("Building for Windows")

    QMAKE_LFLAGS += /INCREMENTAL:NO

    # Fallback for manual local OpenCV installations
    exists(C:/OpenCV/build/include/opencv4/opencv2/core.hpp) {
        message("Using manual OpenCV paths on Windows")
        INCLUDEPATH += C:/OpenCV/build/include/opencv4
        LIBS += -LC:/OpenCV/build/x64/vc15/lib \
                -lopencv_core \
                -lopencv_highgui \
                -lopencv_imgproc
    }
}
