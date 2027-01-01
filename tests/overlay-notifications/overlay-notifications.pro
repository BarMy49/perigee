QT = core gui testlib
CONFIG += console testcase c++17 link_pkgconfig
CONFIG -= app_bundle
PKGCONFIG += sdl2 SDL2_ttf
TEMPLATE = app
TARGET = tst_overlaynotifications
INCLUDEPATH += ../../app
SOURCES += tst_overlaynotifications.cpp ../../app/streaming/video/overlaymanager.cpp \
    ../../app/streaming/video/commandpanel.cpp
HEADERS += ../../app/streaming/video/overlaymanager.h ../../app/streaming/video/commandpanel.h
