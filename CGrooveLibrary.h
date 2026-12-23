#ifndef CGROOVELIBRARY_H
#define CGROOVELIBRARY_H

#include <QHash>
#include <QString>
#include <QVector>

typedef struct _SGrooveHit {
    int tick;               // Depuis le début de la mesure, négatif si la note anticipe
    int note, velocity;
}SGrooveHit;

typedef QVector<SGrooveHit> CGrooveBar;

// Une prise : un batteur, un tempo, des mesures de rythme et de relance
typedef struct _SGrooveTake {
    int tempo;
    double swing;
    QString name;
    QVector<CGrooveBar> bars, fills;
    // Débuts de phrases de 4 mesures qui se suivaient vraiment, de la plus calme à la plus énergique
    QVector<int> phrases;
}SGrooveTake;

// Rythmes joués par de vrais batteurs, tirés du Groove MIDI Dataset (voir tools/extract_grooves.py)
class CGrooveLibrary {
public:
    static const QVector<SGrooveTake>& takes(const QString& style);
private:
    static QHash<QString, QVector<SGrooveTake>> load(void);
};

#endif // CGROOVELIBRARY_H
