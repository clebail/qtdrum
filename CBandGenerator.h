#ifndef CBANDGENERATOR_H
#define CBANDGENERATOR_H

#include <QVector>
#include <random>
#include "CChord.h"
#include "CBandStyles.h"
#include "CGrooveLibrary.h"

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

    SBandSong generate(const CChordGrid& grid, int nbChorus, int tempo);
private:
    const SBandStyle& style;
    std::mt19937 random;

    SBandSong song;
    QVector<CChord> chords;
    QVector<int> beatChord;     // Indice de l'accord pour chaque temps, décompte exclu
    QVector<int> voicing;
    int voicingChord;
    int topNote;                // Note du haut du dernier accord : elle dessine une ligne
    bool arpeggiate;
    const CGrooveBar *drummerBar;
    double swing;               // Place de la croche faible dans le temps, en ternaire
    QVector<double> intensity;  // Énergie de chaque mesure, de 0 à 1
    QVector<double> drift[bpNbPart];
    QVector<const char *> keysPhrase;
    int breakBar;
    const SGrooveTake *take;    // Batteur du morceau, ou nullptr si le style n'a pas d'enregistrement
    int phraseStart;

    int pick(int count);
    bool chance(double probability);
    double gauss(double deviation);
    int place(EBandPart part, int tick, int note);
    bool isChange(int beat) const;
    void add(EBandPart part, int tick, int length, int note, int velocity);
    int nextChange(int beat) const;
    int bassRoot(int chord) const;
    int keysNinth(int chord) const;
    void chooseVoicing(int chord);
    void playVoicing(int tick, int length, int transpose, int velocity);
    void addKeys(int tick, int length, int chord, int velocity);
    void addLick(int bar);
    bool answerDrummer(int bar);
    void chooseTake(int tempo);
    void generateGroove(int bar, int sectionBar, bool sectionB, int fill, bool crash);
    void addFill(int bar, int fillStart);
    void generateDrums(int bar, bool sectionB, int fill, bool crash);
    void generateBass(int bar, bool lastOfSection);
    void generateWalking(int nbBeats);
    void generateKeys(int bar, bool sectionB);
    void generateEnding(int bar);
    void finalize(void);
};

#endif // CBANDGENERATOR_H
