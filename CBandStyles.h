#ifndef CBANDSTYLES_H
#define CBANDSTYLES_H

#include <QString>
#include <QVector>

// Placement par rapport au temps, en ticks (480 par temps). Positif : en arrière, "au fond du temps"
typedef struct _SFeel {
    int snare, bass, keys;
    int swing16;            // Retard des doubles croches faibles, pour les styles binaires qui balancent
}SFeel;

// Jeu du clavier
typedef struct _SKeysFeel {
    bool rich;              // Neuvièmes et treizièmes ajoutées aux accords de septième
    double arpeggio;        // Probabilité, par phrase, d'égrener les accords tenus
    double grace;           // Probabilité d'attaquer un accord en glissant du demi-ton inférieur
    double lick;            // Probabilité d'une petite phrase en fin de carrure
}SKeysFeel;

typedef struct _SDrumLine {
    int note;
    const char *steps;
}SDrumLine;

/*
 * Un style est décrit par des motifs d'une mesure à 4 temps : 16 pas, ou 12 pas en ternaire.
 *
 * Batterie : 'X' accentué, 'x' normal, 'o' léger, 'r' léger et aléatoire, '.' rien
 * Basse    : '1' '3' '5' '6' '7' '8' degré de l'accord, 'a' approche de l'accord suivant,
 *            'y' fondamentale de l'accord suivant, jouée en avance, '-' note tenue, '.' silence
 * Clavier  : 'X' accentué, 'x' normal, 'y' accord suivant joué en avance, '-' tenu, '.' silence
 *
 * La variation A sert aux sections [A], la B à toutes les autres.
 */
typedef struct _SBandStyle {
    const char *id;
    const char *name;
    int tempo;
    bool triplet;
    bool walking;
    int bassProgram, keysProgram;
    SFeel feel;
    SKeysFeel keysFeel;
    QVector<SDrumLine> drumsA, drumsB, fill;
    QVector<const char *> bass;
    QVector<const char *> keysA, keysB;
}SBandStyle;

const QVector<SBandStyle>& bandStyles(void);
int bandStyleIndex(const QString& id);

#endif // CBANDSTYLES_H
