#ifndef CCHORDGRIDWIDGET_H
#define CCHORDGRIDWIDGET_H

#include <QWidget>
#include "CChord.h"

// Affiche la grille, quatre mesures par ligne, et la mesure en cours
class CChordGridWidget : public QWidget {
    Q_OBJECT
public:
    explicit CChordGridWidget(QWidget *parent = nullptr);

    void setGrid(const CChordGrid& grid);
    void setPosition(int bar, int beat);
    QRect barRect(int bar) const;
protected:
    virtual void paintEvent(QPaintEvent *event);
private:
    CChordGrid grid;
    QVector<QPoint> cells;
    int curBar, curBeat;
};

#endif // CCHORDGRIDWIDGET_H
