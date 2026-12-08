#include <QApplication>
#include <QTranslator>
#include <QLocale>
#include <QLibraryInfo>
#include <QtDebug>
#include "CMainWindow.h"

int main(int argc, char *argv[]){
    QTranslator qtTranslator, qtDrumTranslator;
    QApplication a(argc, argv);
    CMainWindow *w;
	QString lang = QLocale().name().split('_')[0];
    int ret;

    if(qtTranslator.load("qt_"+lang, QLibraryInfo::path(QLibraryInfo::TranslationsPath))
            || qtTranslator.load("qt_"+lang, a.applicationDirPath())) {
        a.installTranslator(&qtTranslator);
    }

    if(qtDrumTranslator.load("qtdrum_"+lang, ":/i18n")
            || qtDrumTranslator.load("qtdrum_"+lang, a.applicationDirPath())) {
        a.installTranslator(&qtDrumTranslator);
    }


    w = new CMainWindow();
    w->show();

    ret = a.exec();

    delete w;

    return ret;
}
