#ifndef CTHEME_H
#define CTHEME_H

#include <QGuiApplication>
#include <QStyleHints>
#include <QPalette>
#include <QPainter>
#include <QPixmap>
#include <QIcon>

namespace CTheme {

inline bool isDark(void) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();

    if(scheme != Qt::ColorScheme::Unknown) {
        return scheme == Qt::ColorScheme::Dark;
    }
#endif

    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}

// Recolore une icône monochrome (play / stop) pour qu'elle reste lisible sur le thème courant.
inline QIcon tintedIcon(const QString &path, const QColor &color) {
    QPixmap pixmap(path);
    QPainter painter(&pixmap);

    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(pixmap.rect(), color);
    painter.end();

    return QIcon(pixmap);
}

}

#endif // CTHEME_H
