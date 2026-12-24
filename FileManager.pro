QT += widgets

CONFIG += c++17 console
CONFIG -= app_bundle

TARGET = FileManager
TEMPLATE = app

SOURCES += \
    main.cpp \
    projectstore.cpp \
    fileutils.cpp \
    filesystemmodel.cpp \
    mainwindow.cpp

HEADERS += \
    projectstore.h \
    fileutils.h \
    filesystemmodel.h \
    mainwindow.h
