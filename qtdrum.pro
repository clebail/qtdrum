#-------------------------------------------------
#
# Project created by QtCreator 2016-02-29T10:04:54
#
#-------------------------------------------------

QT       += core gui multimedia
CONFIG += lrelease embed_translations

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = qtdrum
TEMPLATE = app
macx {
    # Homebrew : brew install qt rtmidi
    CONFIG += link_pkgconfig sdk_no_version_check
    PKGCONFIG += rtmidi
    ICON = resources/images/qtdrum.icns
    QMAKE_TARGET_BUNDLE_PREFIX = fr.clebail
} else:unix {
    INCLUDEPATH += /usr/include/rtmidi /usr/include/alsa
    LIBS += -lrtmidi -ljack -lpthread -lrt
}

SOURCES += main.cpp\
        CMainWindow.cpp \
    CDrumWidget.cpp \
    CDrumKit.cpp \
   	CSevenSeg.cpp \
	CTimeAffich.cpp \ 
    COptionsDialog.cpp


HEADERS  += CMainWindow.h \
    CDrumWidget.h \
    CDrumKit.h \
    CSevenSeg.h \
	CTimeAffich.h \
    COptionsDialog.h \
    CTheme.h

FORMS    += CMainWindow.ui \
    COptionsDialog.ui

TRANSLATIONS += qtdrum_fr.ts

RESOURCES += \
    qtdrum.qrc
