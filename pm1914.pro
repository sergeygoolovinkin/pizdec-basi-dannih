#-------------------------------------------------
# PM1914 plugin project
#-------------------------------------------------

QT       -= gui
QT       += serialport
QT       += xml

TARGET = pm1914
TEMPLATE = lib

CONFIG(debug, debug|release) {
    DESTDIR = ../../../build/$${TARGET}/debug
} else {
    DESTDIR = ../../../build/$${TARGET}/release
}

OBJECTS_DIR = $${DESTDIR}/obj
MOC_DIR = $${DESTDIR}/moc
RCC_DIR = $${DESTDIR}/rcc
UI_DIR = $${DESTDIR}/ui

DEFINES += PM1914_LIBRARY

SOURCES += pm1914plugin.cpp

HEADERS += pm1914plugin.h \
           pm1914plugin_global.h \
           ../common/plugin.h

unix {
    target.path = /usr/lib
    INSTALLS += target
    !mac:DEFINES += OS_UNIX
}

win32 {
    DEFINES += OS_WIN
}
