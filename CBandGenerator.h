#ifndef CBANDGENERATOR_H
#define CBANDGENERATOR_H

#include <QVector>
#include <random>
#include "CChord.h"
#include "CBandStyles.h"

#define TICKS_PER_BEAT          480
#define TICKS_PER_BAR           (TICKS_PER_BEAT * BEATS_PER_BAR)

typedef enum _EBandPart { bpDrums = 0, bpBass, bpKeys, bpCount, bpNbPart }EBandPart;

typedef struct _SBandNote {
    int tick, length;
    EBandPart part;
    int note, velocity;
}SBandNote;

typedef struct _SBandSong {
    QVector<SBandNote> notes;
    QVector<int> bars;      // Pour chaque mesure jouée, son indice dans la grille (-1 : décompte ou fin)
    int bassProgram, keysProgram;
}SBandSong;

class CBandGenerator {
public:
    CBandGenerator(const SBandStyle& style, unsigned int seed);

    SBandSong generate(const CChordGrid& grid, int nbChorus);
private:
    const SBandStyle& style;
    std::mt19937 random;

    SBandSong song;
    QVector<CChord> chords;
    QVector<int> beatChord;     // Indice de l'accord pour chaque temps, décompte exclu
    QVector<int> voicing;
    int voicingChord;

    int pick(int count);
    void add(EBandPart part, int tick, int length, int note, int velocity);
    int nextChange(int beat) const;
    int bassRoot(int chord) const;
    void addKeys(int tick, int length, int chord, int velocity);
    void generateDrums(int bar, bool sectionB, bool fill, bool crash);
    void generateBass(int bar);
    void generateWalking(int nbBeats);
    void generateKeys(int bar, bool sectionB);
    void generateEnding(int bar);
    void finalize(void);
};

#endif // CBANDGENERATOR_H
