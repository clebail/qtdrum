#include <QPainter>
#include "CChordGridWidget.h"
#include "CTheme.h"

#define BARS_PER_LINE           4
#define BAR_HEIGHT              (static_cast<int>(64))
#define SECTION_WIDTH           (static_cast<int>(24))

CChordGridWidget::CChordGridWidget(QWidget *parent) : QWidget(parent) {
    curBar = curBeat = -1;
    setMinimumWidth(SECTION_WIDTH + BARS_PER_LINE * 80);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, qOverload<>(&QWidget::update));
#endif
}

void CChordGridWidget::setGrid(const CChordGrid& grid) {
    int col = 0, line = 0;

    this->grid = grid;
    cells.clear();
    for(const SBar& bar : grid.bars) {
        if(col == BARS_PER_LINE || (!bar.section.isEmpty() && col != 0)) {
            col = 0;
            line++;
        }
        cells.append(QPoint(col++, line));
    }

    setMinimumHeight((line + 1) * BAR_HEIGHT + 1);
    update();
}

void CChordGridWidget::setPosition(int bar, int beat) {
    curBar = bar;
    curBeat = beat;
    update();
}

QRect CChordGridWidget::barRect(int bar) const {
    int barWidth = (width() - SECTION_WIDTH - 1) / BARS_PER_LINE;

    if(bar < 0 || bar >= cells.size()) {
        return QRect();
    }

    return QRect(SECTION_WIDTH + cells[bar].x() * barWidth, cells[bar].y() * BAR_HEIGHT, barWidth, BAR_HEIGHT);
}

void CChordGridWidget::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    QFont font = painter.font();
    bool dark = CTheme::isDark();
    QColor border = dark ? QColor(0x5d, 0x6a, 0x71) : QColor(0x6f, 0x7f, 0x87);
    QColor accent = dark ? QColor(0xb0, 0x86, 0xdb) : QColor(0x93, 0x65, 0xb8);
    QColor barEven = dark ? QColor(0x27, 0x27, 0x29) : QColor(0xf7, 0xf2, 0xf4);
    QColor barOdd = dark ? QColor(0x2c, 0x30, 0x33) : QColor(0xef, 0xf2, 0xf4);
    QColor barCurrent = dark ? QColor(0x5c, 0x3b, 0x37) : QColor(0xfa, 0xb1, 0xa0);
    QColor chordText = dark ? QColor(0xe5, 0xe5, 0xe7) : QColor(Qt::black);

    painter.fillRect(rect(), dark ? QColor(0x1e, 0x1e, 0x1e) : QColor(Qt::white));

    for(int i=0;i<cells.size();i++) {
        const SBar& bar = grid.bars[i];
        QRect cell = barRect(i);

        painter.setPen(border);
        painter.setBrush(i == curBar ? barCurrent : i % 2 == 0 ? barEven : barOdd);
        painter.drawRect(cell);

        if(!bar.section.isEmpty()) {
            font.setBold(true);
            font.setPixelSize(14);
            painter.setFont(font);
            painter.setPen(accent);
            painter.drawText(QRect(cell.left() - SECTION_WIDTH, cell.top(), SECTION_WIDTH, BAR_HEIGHT), Qt::AlignCenter, bar.section.left(2));
        }

        for(int c=0;c<bar.chords.size();c++) {
            int left = cell.left() + bar.chords[c].beat * cell.width() / BEATS_PER_BAR;
            int right = c + 1 < bar.chords.size() ? cell.left() + bar.chords[c + 1].beat * cell.width() / BEATS_PER_BAR : cell.right();
            QRect text(left + 4, cell.top(), right - left - 5, BAR_HEIGHT - 8);
            QString name = bar.chords[c].chord.name();

            font.setBold(true);
            font.setPixelSize(24);
            while(font.pixelSize() > 8 && QFontMetrics(font).horizontalAdvance(name) > text.width()) {
                font.setPixelSize(font.pixelSize() - 1);
            }
            painter.setFont(font);
            painter.setPen(chordText);
            painter.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, name);
        }

        if(i == curBar) {
            for(int b=0;b<=curBeat;b++) {
                painter.fillRect(cell.left() + b * cell.width() / BEATS_PER_BAR + 3, cell.bottom() - 6, cell.width() / BEATS_PER_BAR - 5, 4, accent);
            }
        }
    }
}
