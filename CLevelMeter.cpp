#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include "CLevelMeter.h"

#define MIN_DB                  (-80.0)
#define MAX_DB                  (0.0)
#define FALL_DB                 (2.5)       // décroissance par mise à jour, pour un affichage fluide
#define MARKER_OVERFLOW         (3.0)

CLevelMeter::CLevelMeter(QWidget *parent) : QWidget(parent) {
    level = MIN_DB;
    thresholdDB = -40;

    setCursor(Qt::SizeHorCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void CLevelMeter::setLevel(double dB) {
    dB = qBound(MIN_DB, dB, MAX_DB);
    level = (dB >= level ? dB : qMax(dB, level - FALL_DB));
    update();
}

void CLevelMeter::setThreshold(int dB) {
    dB = qBound(static_cast<int>(MIN_DB), dB, static_cast<int>(MAX_DB));
    if(dB != thresholdDB) {
        thresholdDB = dB;
        update();
        emit(thresholdChanged(dB));
    }
}

int CLevelMeter::threshold(void) const {
    return thresholdDB;
}

void CLevelMeter::reset(void) {
    level = MIN_DB;
    update();
}

QSize CLevelMeter::sizeHint(void) const {
    return QSize(200, 18);
}

QSize CLevelMeter::minimumSizeHint(void) const {
    return QSize(80, 18);
}

QRectF CLevelMeter::trackRect(void) const {
    const double h = 8;

    return QRectF(MARKER_OVERFLOW, (height() - h) / 2.0, width() - 2 * MARKER_OVERFLOW, h);
}

double CLevelMeter::dBToX(double dB) const {
    QRectF track = trackRect();

    return track.left() + track.width() * (dB - MIN_DB) / (MAX_DB - MIN_DB);
}

void CLevelMeter::setThresholdFromX(double x) {
    QRectF track = trackRect();
    double dB = MIN_DB + (x - track.left()) / track.width() * (MAX_DB - MIN_DB);

    setThreshold(qRound(dB));
}

void CLevelMeter::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    QRectF track = trackRect();
    const double radius = track.height() / 2.0;
    QColor base = palette().color(QPalette::WindowText);
    bool enabled = isEnabled();

    painter.setRenderHint(QPainter::Antialiasing);

    // Piste.
    QColor trackColor = base;
    trackColor.setAlphaF(0.12);
    painter.setPen(Qt::NoPen);
    painter.setBrush(trackColor);
    painter.drawRoundedRect(track, radius, radius);

    // Niveau : vert au-dessus du seuil (déclencherait), gris en dessous.
    if(enabled && level > MIN_DB) {
        QPainterPath clip;
        QRectF fill = track;

        clip.addRoundedRect(track, radius, radius);
        fill.setRight(dBToX(level));
        painter.save();
        painter.setClipPath(clip);
        if(level >= thresholdDB) {
            painter.setBrush(QColor(0x34, 0xc7, 0x59));
        }else {
            QColor below = base;
            below.setAlphaF(0.35);
            painter.setBrush(below);
        }
        painter.drawRect(fill);
        painter.restore();
    }

    // Repère du seuil.
    QColor marker = enabled ? palette().color(QPalette::Highlight) : trackColor;
    double x = dBToX(thresholdDB);
    painter.setBrush(marker);
    painter.drawRoundedRect(QRectF(x - 1.5, 1, 3, height() - 2), 1.5, 1.5);
}

void CLevelMeter::mousePressEvent(QMouseEvent *event) {
    if(event->button() == Qt::LeftButton) {
        setThresholdFromX(event->position().x());
    }
}

void CLevelMeter::mouseMoveEvent(QMouseEvent *event) {
    if(event->buttons() & Qt::LeftButton) {
        setThresholdFromX(event->position().x());
    }
}
