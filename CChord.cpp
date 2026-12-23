#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>
#include "CChord.h"

static const QHash<QString, QVector<int>>& qualities(void) {
    static const QHash<QString, QVector<int>> table = {
        {"", {0, 4, 7}}, {"maj", {0, 4, 7}}, {"M", {0, 4, 7}},
        {"m", {0, 3, 7}}, {"min", {0, 3, 7}}, {"-", {0, 3, 7}},
        {"5", {0, 7}}, {"6", {0, 4, 7, 9}}, {"m6", {0, 3, 7, 9}}, {"-6", {0, 3, 7, 9}},
        {"69", {0, 4, 7, 9, 14}}, {"6/9", {0, 4, 7, 9, 14}},
        {"7", {0, 4, 7, 10}}, {"9", {0, 4, 7, 10, 14}}, {"11", {0, 5, 7, 10, 14}}, {"13", {0, 4, 7, 10, 21}},
        {"maj7", {0, 4, 7, 11}}, {"M7", {0, 4, 7, 11}}, {"^7", {0, 4, 7, 11}}, {"^", {0, 4, 7, 11}}, {"7M", {0, 4, 7, 11}},
        {"maj9", {0, 4, 7, 11, 14}}, {"M9", {0, 4, 7, 11, 14}},
        {"m7", {0, 3, 7, 10}}, {"min7", {0, 3, 7, 10}}, {"-7", {0, 3, 7, 10}},
        {"m9", {0, 3, 7, 10, 14}}, {"-9", {0, 3, 7, 10, 14}}, {"m11", {0, 3, 7, 10, 17}},
        {"mM7", {0, 3, 7, 11}}, {"mMaj7", {0, 3, 7, 11}}, {"m7M", {0, 3, 7, 11}},
        {"m7b5", {0, 3, 6, 10}}, {"-7b5", {0, 3, 6, 10}}, {"h7", {0, 3, 6, 10}}, {"h", {0, 3, 6, 10}},
        {"dim", {0, 3, 6}}, {"o", {0, 3, 6}}, {"dim7", {0, 3, 6, 9}}, {"o7", {0, 3, 6, 9}},
        {"aug", {0, 4, 8}}, {"+", {0, 4, 8}}, {"7#5", {0, 4, 8, 10}}, {"+7", {0, 4, 8, 10}}, {"aug7", {0, 4, 8, 10}},
        {"7b5", {0, 4, 6, 10}}, {"7b9", {0, 4, 7, 10, 13}}, {"7#9", {0, 4, 7, 10, 15}},
        {"7#11", {0, 4, 7, 10, 18}}, {"7b13", {0, 4, 7, 10, 20}}, {"7alt", {0, 4, 8, 10, 15}}, {"alt", {0, 4, 8, 10, 15}},
        {"sus4", {0, 5, 7}}, {"sus", {0, 5, 7}}, {"sus2", {0, 2, 7}},
        {"7sus4", {0, 5, 7, 10}}, {"7sus", {0, 5, 7, 10}}, {"9sus4", {0, 5, 7, 10, 14}},
        {"add9", {0, 4, 7, 14}}, {"madd9", {0, 3, 7, 14}}
    };

    return table;
}

static int pitchClass(const QString& note) {
    static const int naturals[] = {9, 11, 0, 2, 4, 5, 7};
    int pc = naturals[note.at(0).toLatin1() - 'A'];

    if(note.endsWith('#')) pc++;
    if(note.endsWith('b')) pc--;

    return (pc + 12) % 12;
}

static QString pitchName(int pc, bool flat) {
    static const char *sharps[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *flats[] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};

    return QString(flat ? flats[pc] : sharps[pc]);
}

CChord::CChord() {
    root = bass = 0;
    noChord = true;
    flat = true;
}

bool CChord::parse(const QString& text, CChord *chord) {
    static const QRegularExpression re("^([A-G][#b]?)(.*?)(?:/([A-G][#b]?))?$");
    QString normalized = text;

    normalized.replace(QChar(0x266d), 'b').replace(QChar(0x266f), '#');
    normalized.replace(QChar(0x0394), '^').replace(QChar(0x00f8), 'h').replace(QChar(0x00b0), 'o');

    *chord = CChord();
    if(normalized == "NC" || normalized == "N.C.") {
        return true;
    }

    QRegularExpressionMatch match = re.match(normalized);
    if(!match.hasMatch() || !qualities().contains(match.captured(2))) {
        return false;
    }

    chord->noChord = false;
    chord->root = pitchClass(match.captured(1));
    chord->suffix = match.captured(2);
    chord->bass = match.captured(3).isEmpty() ? chord->root : pitchClass(match.captured(3));
    chord->flat = !match.captured(1).endsWith('#') && !match.captured(3).endsWith('#');
    chord->intervals = qualities().value(chord->suffix);

    return true;
}

void CChord::transpose(int semitones) {
    if(semitones % 12 != 0) {
        root = ((root + semitones) % 12 + 12) % 12;
        bass = ((bass + semitones) % 12 + 12) % 12;
        flat = true;
    }
}

QString CChord::name(void) const {
    if(noChord) {
        return "NC";
    }

    return pitchName(root, flat) + suffix + (bass != root ? "/" + pitchName(bass, flat) : QString());
}

bool CChord::has(int interval) const {
    return intervals.contains(interval);
}

int CChord::degree(char degree) const {
    switch(degree) {
    case '3':
        return has(4) ? 4 : has(3) ? 3 : has(5) ? 5 : has(2) ? 2 : 7;
    case '5':
        return has(7) ? 7 : has(6) ? 6 : has(8) ? 8 : 7;
    case '6':
        return has(6) ? 6 : has(8) ? 8 : 9;
    case '7':
        return has(11) ? 11 : has(10) ? 10 : has(9) ? 9 : 12;
    case '8':
        return 12;
    }

    return 0;
}

CChordGrid CChordGrid::parse(const QString& text, int transpose) {
    static const QRegularExpression sectionRe("^\\[([^\\]]*)\\]");
    static const QRegularExpression spaces("\\s+");
    CChordGrid grid;
    QString section;
    const QStringList lines = text.split('\n');

    for(int l=0;l<lines.size();l++) {
        QString line = lines[l].trimmed();
        QRegularExpressionMatch match = sectionRe.match(line);

        if(line.startsWith('#')) {
            continue;
        }

        if(match.hasMatch()) {
            section = match.captured(1).trimmed();
            line = line.mid(match.capturedLength());
        }

        const QStringList cells = line.split('|');
        for(const QString& cell : cells) {
            const QStringList tokens = cell.split(spaces, Qt::SkipEmptyParts);
            SBar bar;

            if(tokens.isEmpty()) {
                continue;
            }

            if(tokens.size() == 1 && tokens[0] == "%") {
                if(grid.bars.isEmpty()) {
                    grid.errors << QCoreApplication::translate("CChordGrid", "Line %1: nothing to repeat").arg(l + 1);
                    continue;
                }
                bar.chords = grid.bars.last().chords;
            }else if(tokens.size() > BEATS_PER_BAR) {
                grid.errors << QCoreApplication::translate("CChordGrid", "Line %1: more than %2 beats in \"%3\"").arg(l + 1).arg(BEATS_PER_BAR).arg(cell.trimmed());
                continue;
            }else {
                // Avec des "/", chaque élément vaut un temps. Sinon les accords se partagent la mesure.
                bool oneBeatEach = tokens.contains("/") || tokens.size() == BEATS_PER_BAR;

                for(int t=0;t<tokens.size();t++) {
                    SChordSlot slot;

                    if(tokens[t] == "/" && !bar.chords.isEmpty()) {
                        continue;
                    }

                    slot.beat = oneBeatEach ? t : t == 0 ? 0 : t + 1;
                    if(!CChord::parse(tokens[t], &slot.chord)) {
                        grid.errors << QCoreApplication::translate("CChordGrid", "Line %1: unknown chord \"%2\"").arg(l + 1).arg(tokens[t]);
                    }
                    slot.chord.transpose(transpose);
                    bar.chords.append(slot);
                }
            }

            bar.section = section;
            section.clear();
            grid.bars.append(bar);
        }
    }

    return grid;
}
