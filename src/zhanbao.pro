QT += core gui widgets
QT += zlib_private

TEMPLATE = app
TARGET = ZhanbaoGenerator
VERSION = 2.0.0
CONFIG += c++17 release
CONFIG -= debug_and_release debug_and_release_target
DESTDIR = $$PWD/release
OBJECTS_DIR = $$PWD/build/obj
MOC_DIR = $$PWD/build/moc
RCC_DIR = $$PWD/build/rcc
UI_DIR = $$PWD/build/ui

QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
RC_FILE = app.rc

SOURCES += \
    main.cpp \
    config.cpp \
    xlsx.cpp \
    reportdata.cpp \
    textdraw.cpp \
    renderer.cpp \
    lineup.cpp \
    ui.cpp \
    previewwidget.cpp \
    outputbrowser.cpp \
    mainwindow.cpp

HEADERS += \
    zberror.h \
    config.h \
    xlsx.h \
    reportdata.h \
    textdraw.h \
    renderer.h \
    lineup.h \
    ui.h \
    previewwidget.h \
    outputbrowser.h \
    mainwindow.h
