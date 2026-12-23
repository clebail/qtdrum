#ifndef CCHORD_H
#define CCHORD_H

#include <QString>
#include <QStringList>
#include <QVector>

#define BEATS_PER_BAR           4

// Un accord : fondamentale, basse et intervalles en demi-tons
class CChord {
public:
    CChord();

    static bool parse(const QString& text, CChord *chord);

    void transpose(int semitones);
    QString name(void) const;
    // Intervalle correspondant à un degré ('1', '3', '5', '6', '7' ou '8')
    int degree(char degree) const;

    int root, bass;
    bool noChord;
    QVector<int> intervals;
private:
    QString suffix;
    bool flat;

    bool has(int interval) const;
};

typedef struct _SChordSlot {
    int beat;
    CChord chord;
}SChordSlot;

typedef struct _SBar {
    QVector<SChordSlot> chords;
    QString section;
}SBar;

// Une grille : "F7 | Bb7 | % | Cm7 F7", une section par ligne "[A]"
class CChordGrid {
public:
    static CChordGrid parse(const QString& text, int transpose = 0);

    QVector<SBar> bars;
    QStringList errors;
};

#endif // CCHORD_H
