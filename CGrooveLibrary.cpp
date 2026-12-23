#include <algorithm>
#include <QFile>
#include <QStringList>
#include <QTextStream>
#include <QtDebug>
#include "CGrooveLibrary.h"

#define PHRASE_BARS             4

static int energy(const SGrooveTake& take, int first) {
    int sum = 0;

    for(int bar=first;bar<first+PHRASE_BARS;bar++) {
        for(const SGrooveHit& hit : take.bars[bar]) {
            sum += hit.velocity;
        }
    }

    return sum;
}

static void finishTake(SGrooveTake& take, const QVector<int>& numbers) {
    for(int i=0;i+PHRASE_BARS<=numbers.size();i++) {
        if(numbers[i + PHRASE_BARS - 1] - numbers[i] == PHRASE_BARS - 1) {
            take.phrases.append(i);
        }
    }

    std::stable_sort(take.phrases.begin(), take.phrases.end(), [&take](int a, int b) { return energy(take, a) < energy(take, b); });
}

const QVector<SGrooveTake>& CGrooveLibrary::takes(const QString& style) {
    static const QHash<QString, QVector<SGrooveTake>> library = load();
    static const QVector<SGrooveTake> none;
    QHash<QString, QVector<SGrooveTake>>::const_iterator it = library.constFind(style);

    return it == library.constEnd() ? none : it.value();
}

QHash<QString, QVector<SGrooveTake>> CGrooveLibrary::load(void) {
    QHash<QString, QVector<SGrooveTake>> library;
    QFile file(":/qtdrum/resources/grooves.txt");
    QString style;
    SGrooveTake take;
    QVector<int> numbers;

    if(!file.open(QIODevice::ReadOnly)) {
        qWarning() << "qtdrum: grooves.txt introuvable";
        return library;
    }

    auto store = [&] {
        if(!style.isEmpty()) {
            finishTake(take, numbers);
            if(!take.phrases.isEmpty()) {
                library[style].append(take);
            }
        }
        take = SGrooveTake();
        numbers.clear();
    };

    QTextStream stream(&file);
    while(!stream.atEnd()) {
        const QStringList items = stream.readLine().split(' ', Qt::SkipEmptyParts);

        if(items.size() == 5 && items[0] == "T") {
            store();
            style = items[1];
            take.tempo = items[2].toInt();
            take.swing = items[3].toDouble();
            take.name = items[4];
        }else if(items.size() > 2 && (items[0] == "G" || items[0] == "F")) {
            CGrooveBar bar;

            for(int i=2;i<items.size();i++) {
                const QStringList values = items[i].split(':');

                if(values.size() == 3) {
                    bar.append({values[0].toInt(), values[1].toInt(), values[2].toInt()});
                }
            }

            if(items[0] == "G") {
                numbers.append(items[1].toInt());
                take.bars.append(bar);
            }else {
                take.fills.append(bar);
            }
        }
    }
    store();

    return library;
}
