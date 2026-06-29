#-------------------------------------------------
#
# Project created by QtCreator 2016-01-29T17:12:58
#
#-------------------------------------------------

QT       += core gui sql xml script

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets printsupport

TARGET = dosereader
TEMPLATE = app

CONFIG(debug, debug|release) {
    DESTDIR = ../../build/$${TARGET}/debug
} else {
    DESTDIR = ../../build/$${TARGET}/release
}
OBJECTS_DIR = $${DESTDIR}/obj
MOC_DIR = $${DESTDIR}/moc
RCC_DIR = $${DESTDIR}/rcc
UI_DIR = $${DESTDIR}/ui


SOURCES += main.cpp\
    gui/source/dailylogwidget.cpp \
        gui/source/dosetrackerwindow.cpp \
    gui/source/emergencylogwidget.cpp \
    gui/source/programmsettingsdialog.cpp \
    gui/source/groupeditdialog.cpp \
    gui/source/usereditdialog.cpp \
    gui/source/groupsanduserssummarywidget.cpp \
    gui/source/groupdetailswidget.cpp \
    gui/source/userdetailswidget.cpp \
    gui/source/devicedetailswidget.cpp \
    gui/source/exceededthreshouldsdialog.cpp \
    gui/source/deviceusagedialog.cpp \
    vdb/vdbtypes.cpp \
    tools/guitools.cpp \
    gui/source/groupdeletedialog.cpp \
    gui/source/devicessummarywidget.cpp \
    gui/source/logindialog.cpp \
    gui/source/devicedetailsdialog.cpp \
    gui/source/deviceassignmentdialog.cpp \
    gui/source/readhistorydialog.cpp \
    gui/source/thresholdlistdialog.cpp \
    gui/source/thresholdeditdialog.cpp \
    gui/source/thresholdbar.cpp \
    gui/source/thresholdswidget.cpp \
    gui/source/finddevicedialog.cpp \
    gui/source/chartwidget.cpp \
    external/qcustomplot/qcustomplot.cpp \
    tools/deviceconnector.cpp \
    gui/source/confirmcredentialsdialog.cpp \
    gui/source/aboutdialog.cpp \
    tools/standardpaths.cpp \
    gui/source/resetdosedialog.cpp \
    tools/historyreader.cpp \
    gui/source/polimastersettingsdialog.cpp \
    gui/source/internalhistorydialog.cpp \
    tools/unitconverter.cpp \
    gui/source/lrmsettingsdialog.cpp \
    tools/settingsrw.cpp

HEADERS  += gui/include/dosetrackerwindow.h \
    gui/include/dailylogwidget.h \
    gui/include/emergencylogwidget.h \
    gui/include/programmsettingsdialog.h \
    gui/include/groupeditdialog.h \
    gui/include/usereditdialog.h \
    gui/include/groupsanduserssummarywidget.h \
    gui/include/groupdetailswidget.h \
    gui/include/userdetailswidget.h \
    gui/include/devicedetailswidget.h \
    gui/include/exceededthreshouldsdialog.h \
    gui/include/deviceusagedialog.h \
    vdb/vdbtypes.h \
    tools/guitools.h \
    gui/include/groupdeletedialog.h \
    gui/include/devicessummarywidget.h \
    gui/include/logindialog.h \
    gui/include/devicedetailsdialog.h \
    gui/include/deviceassignmentdialog.h \
    gui/include/readhistorydialog.h \
    gui/include/thresholdlistdialog.h \
    gui/include/thresholdeditdialog.h \
    gui/include/thresholdbar.h \
    gui/include/thresholdswidget.h \
    gui/include/finddevicedialog.h \
    gui/include/chartwidget.h \
    external/qcustomplot/qcustomplot.h \
    tools/deviceconnector.h \
    gui/include/confirmcredentialsdialog.h \
    gui/include/aboutdialog.h \
    tools/standardpaths.h \
    vdb/enums.h \
    gui/include/resetdosedialog.h \
    tools/historyreader.h \
    gui/include/polimastersettingsdialog.h \
    gui/include/internalhistorydialog.h \
    tools/unitconverter.h \
    gui/include/lrmsettingsdialog.h \
    tools/settingsrw.h

FORMS    += gui/forms/dosetrackerwindow.ui \
    gui/forms/dailylogwidget.ui \
    gui/forms/emergencylogwidget.ui \
    gui/forms/programmsettingsdialog.ui \
    gui/forms/groupeditdialog.ui \
    gui/forms/usereditdialog.ui \
    gui/forms/groupsanduserssummarywidget.ui \
    gui/forms/groupdetailswidget.ui \
    gui/forms/userdetailswidget.ui \
    gui/forms/devicedetailswidget.ui \
    gui/forms/exceededthreshouldsdialog.ui \
    gui/forms/deviceusagedialog.ui \
    gui/forms/groupdeletedialog.ui \
    gui/forms/devicessummarywidget.ui \
    gui/forms/logindialog.ui \
    gui/forms/devicedetailsdialog.ui \
    gui/forms/deviceassignmentdialog.ui \
    gui/forms/readhistorydialog.ui \
    gui/forms/thresholdlistdialog.ui \
    gui/forms/thresholdeditdialog.ui \
    gui/forms/thresholdswidget.ui \
    gui/forms/finddevicedialog.ui \
    gui/forms/confirmcredentialsdialog.ui \
    gui/forms/aboutdialog.ui \
    gui/forms/resetdosedialog.ui \
    gui/forms/polimastersettingsdialog.ui \
    gui/forms/internalhistorydialog.ui \
    gui/forms/lrmsettingsdialog.ui

RESOURCES += \
    resources.qrc

win32:RC_FILE = resources.rc

INCLUDEPATH += $$PWD \
        $$PWD/gui/include \
        $$PWD/../plugins/common \
        $$PWD/../QtRptProject/QtRPT \
        $$PWD/../QtRptProject/CommonFiles

CONFIG(debug, debug|release) {
    LIBS += -L$$PWD/../QtRptProject/QtRPT/lib/debug
} else {
    LIBS += -L$$PWD/../QtRptProject/QtRPT/lib/release
}
LIBS += -lQtRPT

