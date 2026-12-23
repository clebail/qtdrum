#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QtDebug>
#include "CDrumWidget.h"
#include "CTheme.h"

#define TEMPS_WIDTH             (static_cast<int>(24))
#define TEMPS_HEIGHT            (static_cast<int>(24))
#define TEMPS_CASE_DIFF_WIDTH   (static_cast<int>(4))
#define TEMPS_CASE_DIFF_HEIGHT  (static_cast<int>(4))
#define CASE_WIDTH              (TEMPS_WIDTH-TEMPS_CASE_DIFF_WIDTH*2)
#define CASE_HEIGHT             (TEMPS_HEIGHT-TEMPS_CASE_DIFF_HEIGHT*2)

CDrumWidget::CDrumWidget(QWidget *parent) : QWidget(parent) {
    nbBeat = 4;
    nbDivPerBeat = 4;
    nbTemps = nbBeat * nbDivPerBeat;
    curTemps = -1;
    curLineOver = 0;

    setMouseTracking(true);
    setContextMenuPolicy(Qt::DefaultContextMenu);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, qOverload<>(&QWidget::update));
#endif
}

void CDrumWidget::addPad(SPad *pad, bool doRepaint) {
    pads.append(pad);
    matrice.append(QByteArray(pad->map));

    if(doRepaint) {
        repaint();
    }
}

void CDrumWidget::addPads(QList<SPad *> *pads2Add){
    for(int i=0;i<pads2Add->length();i++) {
        SPad *pad = pads2Add->at(i);
        addPad(pad, false);
    }

    repaint();
}

QList<QByteArray> CDrumWidget::getMatrices() {
    return matrice;
}

void CDrumWidget::paintEvent(QPaintEvent *event) {
    QPainter painter(this);
    QRect header;
    bool dark = CTheme::isDark();
    QColor canvas = dark ? QColor(0x1e, 0x1e, 0x1e) : QColor(Qt::white);
    QColor border = dark ? QColor(0x2b, 0x36, 0x3b) : QColor(0x6f, 0x7f, 0x87);
    QColor backgroundTemps = dark ? QColor(0x34, 0x42, 0x49) : QColor(0x62, 0x76, 0x7c);
    QColor backgroundCurrent = dark ? QColor(0xe0, 0x5d, 0x5d) : QColor(0xfd, 0x72, 0x72);
    QColor background = dark ? QColor(0x3d, 0x4b, 0x52) : QColor(0x6f, 0x89, 0x92);
    QColor headerText = dark ? QColor(0xf0, 0xf0, 0xf0) : QColor(Qt::white);
    QColor rowEven = dark ? QColor(0x27, 0x27, 0x29) : QColor(0xef, 0xef, 0xef);
    QColor rowOdd = canvas;
    QColor rowOver = dark ? QColor(0x5c, 0x3b, 0x37) : QColor(0xfa, 0xb1, 0xa0);
    QColor text = dark ? QColor(0xe5, 0xe5, 0xe7) : QColor(Qt::black);
    QColor mutedText = dark ? QColor(0x8e, 0x8e, 0x93) : QColor(Qt::gray);
    QColor cellBorder = dark ? QColor(0x5d, 0x6a, 0x71) : QColor(0x6f, 0x7f, 0x87);
    QColor cellEmpty = dark ? QColor(0x2c, 0x2c, 0x2e) : QColor(Qt::white);
    QColor cellOn = dark ? QColor(0x3b, 0x9e, 0xea) : QColor(0x2c, 0x89, 0xc9);
    QColor cellMuted = dark ? QColor(0x63, 0x63, 0x66) : QColor(Qt::gray);
    QPen pen(cellBorder);
    int titleWidth = event->rect().width() - nbTemps * TEMPS_WIDTH;
    int i, x ,y;
    QFont font = QFont(painter.font());
    QFont muteFont = QFont(painter.font());

    muteFont.setItalic(true);

    painter.setRenderHint(QPainter::Antialiasing);

    painter.setPen(canvas);
    painter.setBrush(canvas);
    painter.drawRect(event->rect());

    header=QRect(0, 0, titleWidth, TEMPS_HEIGHT);
    painter.setPen(border);
    painter.setBrush(background);
    painter.drawRect(header);
    painter.setPen(headerText);
    painter.drawText(header, tr("Pad"), QTextOption(Qt::AlignHCenter | Qt::AlignVCenter));

    for(i=0;i<nbTemps;i++) {
        x = i * TEMPS_WIDTH + titleWidth;
        bool onTemps = i % nbDivPerBeat == 0;

        header=QRect(x, 0, TEMPS_WIDTH, TEMPS_HEIGHT);
        painter.setPen(border);
        painter.setBrush(curTemps != -1 && i == curTemps ? backgroundCurrent : onTemps ? backgroundTemps : background);
        painter.drawRect(header);
        painter.setPen(headerText);
        if(onTemps) {
            painter.drawText(header, QString::number(i / nbDivPerBeat + 1), QTextOption(Qt::AlignHCenter | Qt::AlignVCenter));
        }
    }

    for(i=0;i<pads.length();i++) {
        bool even = i % 2 == 0;
        QByteArray ba = matrice.at(i);

        y = i * TEMPS_HEIGHT + TEMPS_HEIGHT + 1;

        header=QRect(0, y, titleWidth, TEMPS_HEIGHT);
        QColor rowColor = i == curLineOver ? rowOver : (even ? rowEven : rowOdd);
        painter.setPen(rowColor);
        painter.setBrush(rowColor);
        painter.drawRect(QRect(0, y, event->rect().width(), TEMPS_HEIGHT));

        if(pads.at(i)->mute) {
             painter.setPen(mutedText);
             painter.setFont(muteFont);
        } else {
            painter.setPen(text);
            painter.setFont(font);
        }

        painter.drawText(header, pads.at(i)->nom, QTextOption(Qt::AlignVCenter));

        for(int j=0;j<nbTemps;j++) {
            int x = j * TEMPS_WIDTH + titleWidth;

            pen.setWidth(j % nbDivPerBeat == 0 ? 2 : 1);

            header=QRect(x + TEMPS_CASE_DIFF_WIDTH, y + TEMPS_CASE_DIFF_HEIGHT, CASE_WIDTH, CASE_HEIGHT);
            painter.setPen(pen);
            painter.setBrush(ba.at(j) == '1' ? (pads.at(i)->mute ? cellMuted : cellOn) : cellEmpty);
            painter.drawRect(header);
        }
    }
}

void CDrumWidget::mouseReleaseEvent(QMouseEvent *event) {
    QPoint pos = event->position().toPoint();
    int x = pos.x(), y = pos.y();
    int titleWidth = rect().width() - nbTemps * TEMPS_WIDTH;

    if(x > titleWidth && y > TEMPS_HEIGHT && y < pads.length() * TEMPS_HEIGHT + TEMPS_HEIGHT + 1) {
        int col, row;
        QByteArray ba;

        col = (x - titleWidth) / TEMPS_WIDTH;
        row = (y - TEMPS_HEIGHT) / TEMPS_HEIGHT;

        ba = matrice[row];
        ba[col] = '1' + '0' - ba[col];

        matrice[row] = ba;

        repaint();

        emit(edit(*pads[row], ba, col));
    }
}

void CDrumWidget::mouseMoveEvent(QMouseEvent *event) {
    int newLineOver = qMin(qMax((event->position().toPoint().y() - TEMPS_HEIGHT) / TEMPS_HEIGHT, 0), pads.size() - 1);


    if(curLineOver != newLineOver) {
        curLineOver = newLineOver;

        repaint();
    }
}

void CDrumWidget::contextMenuEvent(QContextMenuEvent *event) {
    int y = event->y();

    if(y > TEMPS_HEIGHT && y < pads.length() * TEMPS_HEIGHT + TEMPS_HEIGHT + 1) {
        int row;

        row = (y - TEMPS_HEIGHT) / TEMPS_HEIGHT;

        emit(mute(pads[row], event->globalPos()));
    }
}

int CDrumWidget::getNbTemps(void) {
    return nbTemps;
}

void CDrumWidget::clear(void) {
    for(int i=0;i<matrice.size();i++) {
        matrice[i] = QByteArray(nbTemps, '0');
    }

    repaint();
}

void CDrumWidget::setMatriceRow(int note, const QByteArray& map) {
    for(int i=0;i<pads.size();i++) {
        if(pads[i]->note == note) {
            matrice[i] = QByteArray(map);
            resizeMatriceRow(i);

            return;
        }
    }
}

void CDrumWidget::setNbBeat(int nbBeat) {
    if(this->nbBeat != nbBeat && nbBeat >= MIN_BEAT && nbBeat <= MAX_BEAT) {
        this->nbBeat = nbBeat;
        nbTemps = nbBeat * nbDivPerBeat;

        resizeMatrice();

        repaint();
    }
}

void CDrumWidget::setNbDivPerBeat(int nbDivPerBeat) {
    if(this->nbDivPerBeat != nbDivPerBeat && nbDivPerBeat >= MIN_DIV && nbDivPerBeat <= MAX_DIV) {
        this->nbDivPerBeat = nbDivPerBeat;
        nbTemps = nbBeat * nbDivPerBeat;

        resizeMatrice();

        repaint();
    }
}

void CDrumWidget::setCurTemps(int curTemps) {
    this->curTemps = curTemps;

    repaint();
}

void CDrumWidget::resizeMatrice(void) {
    for(int i=0;i<matrice.size();i++) {
        resizeMatriceRow(i);
    }
}

void CDrumWidget::resizeMatriceRow(int row) {
    int curSize = matrice[row].size();
    if(curSize < nbTemps) {
        matrice[row].append(QByteArray(nbTemps - curSize, '0'));
    }else if(curSize > nbTemps) {
        matrice[row].truncate(nbTemps);
    }
}
