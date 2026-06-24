QT += core gui widgets
CONFIG += c++20
TARGET = WfcExplorer
TEMPLATE = app

SOURCES += \
    main.cpp \
    WfcGenerator.cpp \
    WfcExplorer.cpp

HEADERS += \
    WfcData.hpp \
    WfcGenerator.hpp \
    WfcExplorer.hpp

DESTDIR     = .
OBJECTS_DIR = .obj
MOC_DIR     = .moc
