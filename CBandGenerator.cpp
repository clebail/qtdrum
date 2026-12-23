#include <algorithm>
#include <cstdlib>
#include <cstring>
#include "CBandGenerator.h"

#define BASS_LOWEST             28
#define BASS_HIGHEST            50
#define BASS_CENTER             37
#define KEYS_LOWEST             50
#define KEYS_CENTER             61
#define CRASH                   49
#define COUNT_NOTE              42
#define FILL_EVERY              8

CBandGenerator::CBandGenerator(const SBandStyle& style, unsigned int seed) : style(style), random(seed) {
    voicingChord = -1;
}

int CBandGenerator::pick(int count) {
    return static_cast<int>(random() % static_cast<unsigned>(count));
}

// Les positions sont relatives au début de la grille, le décompte est ajouté ici
void CBandGenerator::add(EBandPart part, int tick, int length, int note, int velocity) {
    velocity = qBound(1, velocity + pick(11) - 5, 127);
    song.notes.append({tick + TICKS_PER_BAR, length, part, note, velocity});
}

// Premier temps après "beat" où l'accord change
int CBandGenerator::nextChange(int beat) const {
    int next = beat + 1;

    while(next < beatChord.size() && beatChord[next] == beatChord[beat]) {
        next++;
    }

    return next;
}

int CBandGenerator::bassRoot(int chord) const {
    return BASS_LOWEST + (chords[chord].bass - BASS_LOWEST % 12 + 12) % 12;
}

SBandSong CBandGenerator::generate(const CChordGrid& grid, int nbChorus) {
    int nbGridBars = static_cast<int>(grid.bars.size());
    int nbBars = nbGridBars * nbChorus;

    song = SBandSong();
    song.bassProgram = style.bassProgram;
    song.keysProgram = style.keysProgram;
    chords.clear();
    beatChord.clear();
    voicing.clear();
    voicingChord = -1;

    if(nbBars == 0) {
        return song;
    }

    // Mise à plat : un accord par temps, plus une mesure finale sur le premier accord
    for(int bar=0;bar<=nbBars;bar++) {
        const SBar& gridBar = grid.bars[bar % nbGridBars];

        for(int beat=0;beat<BEATS_PER_BAR;beat++) {
            for(const SChordSlot& slot : gridBar.chords) {
                if(slot.beat == beat && (bar < nbBars || beat == 0)
                        && (chords.isEmpty() || chords.last().name() != slot.chord.name())) {
                    chords.append(slot.chord);
                }
            }
            beatChord.append(static_cast<int>(chords.size()) - 1);
        }
    }

    song.bars.append(-1);
    for(int beat=0;beat<BEATS_PER_BAR;beat++) {
        song.notes.append({beat * TICKS_PER_BEAT, TICKS_PER_BEAT / 4, bpCount, COUNT_NOTE, beat == 0 ? 120 : 95});
    }

    bool sectionB = false, crash = true;
    int sectionBar = 0;
    for(int bar=0;bar<nbBars;bar++) {
        int index = bar % nbGridBars;
        const QString& section = grid.bars[index].section;

        if(index == 0 || !section.isEmpty()) {
            sectionB = !section.isEmpty() && !section.startsWith('A', Qt::CaseInsensitive);
            sectionBar = 0;
        }

        // Relance à la fin de chaque section, et toutes les 8 mesures
        bool lastOfSection = index == nbGridBars - 1 || !grid.bars[index + 1].section.isEmpty();
        bool fill = lastOfSection || sectionBar % FILL_EVERY == FILL_EVERY - 1;

        song.bars.append(index);
        generateDrums(bar, sectionB, fill, crash);
        if(!style.walking) {
            generateBass(bar);
        }
        generateKeys(bar, sectionB);

        crash = lastOfSection;
        sectionBar++;
    }

    if(style.walking) {
        generateWalking(nbBars * BEATS_PER_BAR);
    }

    generateEnding(nbBars);
    song.bars.append(-1);
    finalize();

    return song;
}

void CBandGenerator::generateDrums(int bar, bool sectionB, bool fill, bool crash) {
    const QVector<SDrumLine>& lines = fill ? style.fill : sectionB ? style.drumsB : style.drumsA;
    int start = bar * TICKS_PER_BAR;

    for(const SDrumLine& line : lines) {
        int nbSteps = static_cast<int>(strlen(line.steps));

        for(int step=0;step<nbSteps;step++) {
            int velocity = 0;

            switch(line.steps[step]) {
            case 'X': velocity = 112; break;
            case 'x': velocity = 88; break;
            case 'o': velocity = 48; break;
            case 'r': velocity = pick(4) == 0 ? 45 : 0; break;
            }

            if(velocity != 0) {
                add(bpDrums, start + step * TICKS_PER_BAR / nbSteps, TICKS_PER_BEAT / 8, line.note, velocity);
            }
        }
    }

    if(crash) {
        add(bpDrums, start, TICKS_PER_BEAT, CRASH, 95);
    }
}

void CBandGenerator::generateBass(int bar) {
    const char *steps = style.bass[bar % style.bass.size()];
    int nbSteps = static_cast<int>(strlen(steps));
    int stepTicks = TICKS_PER_BAR / nbSteps;
    int start = bar * TICKS_PER_BAR;
    QVector<int> hits;

    for(int step=0;step<nbSteps;step++) {
        char code = steps[step];
        int tick = start + step * stepTicks, end = tick + stepTicks;

        if(code == '.' || code == '-') {
            continue;
        }
        for(int s=step+1;s<nbSteps && steps[s] == '-';s++) {
            end += stepTicks;
        }

        while(tick < end) {
            int beat = tick / TICKS_PER_BEAT;
            int stop = qMin(end, nextChange(beat) * TICKS_PER_BEAT);
            int chord = beatChord[beat];

            hits.append(tick);
            if(!chords[chord].noChord) {
                int note = bassRoot(chord);

                if(code == 'a' || code == 'y') {
                    int next = beatChord[beat + 1];

                    if(!chords[next].noChord) {
                        note = bassRoot(next) + (code == 'y' ? 0 : bassRoot(next) == BASS_LOWEST || pick(3) == 0 ? 1 : -1);
                    }
                }else {
                    note += chords[chord].degree(code);
                }
                add(bpBass, tick, stop - tick - stepTicks / 6, note, code == '1' ? 100 : 90);
            }

            // L'accord change pendant la note : on repart de sa fondamentale
            tick = stop;
            code = '1';
        }
    }

    // Un changement d'accord est toujours marqué, même si le motif se tait
    for(int beat=bar*BEATS_PER_BAR;beat<(bar+1)*BEATS_PER_BAR;beat++) {
        int tick = beat * TICKS_PER_BEAT;
        bool change = beat == 0 || beatChord[beat] != beatChord[beat - 1];

        if(change && !hits.contains(tick) && !chords[beatChord[beat]].noChord) {
            int end = tick + TICKS_PER_BEAT;

            for(int hit : hits) {
                if(hit > tick) {
                    end = qMin(end, hit);
                }
            }
            add(bpBass, tick, end - tick - stepTicks / 6, bassRoot(beatChord[beat]), 100);
        }
    }
}

// Walking bass : fondamentale au changement, note d'approche juste avant, notes de l'accord entre les deux
void CBandGenerator::generateWalking(int nbBeats) {
    int previous = BASS_LOWEST + 10, direction = 1;

    for(int beat=0;beat<nbBeats;beat++) {
        const CChord& chord = chords[beatChord[beat]];
        const CChord& next = chords[beatChord[beat + 1]];
        bool change = beat == 0 || beatChord[beat] != beatChord[beat - 1];
        int note = -1;

        if(chord.noChord) {
            continue;
        }

        if(previous >= BASS_HIGHEST - 5) direction = -1;
        if(previous <= BASS_LOWEST + 5) direction = 1;

        if(change || beat % BEATS_PER_BAR == 0) {
            int pc = change || pick(3) != 0 ? chord.bass : (chord.root + chord.degree('5')) % 12;
            // Au plus près de la note précédente, mais en revenant vers le milieu du manche
            auto cost = [previous](int n) { return abs(n - previous) + abs(n - BASS_CENTER); };

            for(int n=BASS_LOWEST;n<=BASS_HIGHEST;n++) {
                if(n % 12 == pc && (note == -1 || cost(n) < cost(note))) {
                    note = n;
                }
            }
        }else if((beat + 1) % BEATS_PER_BAR == 0 || beatChord[beat + 1] != beatChord[beat]) {
            // Un demi-ton au-dessus ou en dessous de la prochaine fondamentale
            int target = (next.noChord ? chord : next).bass;

            for(int n=BASS_LOWEST;n<=BASS_HIGHEST;n++) {
                bool approach = (n + 1) % 12 == target || (n + 11) % 12 == target;

                if(approach && n != previous && (note == -1 || abs(n - previous) < abs(note - previous))) {
                    note = n;
                }
            }
        }else {
            for(int n=previous+direction;n>=BASS_LOWEST && n<=BASS_HIGHEST;n+=direction) {
                if(chord.intervals.contains((n - chord.root + 12) % 12)) {
                    note = n;
                    break;
                }
            }
        }

        if(note == -1) {
            note = bassRoot(beatChord[beat]);
        }

        add(bpBass, beat * TICKS_PER_BEAT, TICKS_PER_BEAT * 9 / 10, note, beat % 2 == 0 ? 94 : 100);
        if(pick(10) == 0) {
            add(bpBass, beat * TICKS_PER_BEAT + TICKS_PER_BEAT * 2 / 3, TICKS_PER_BEAT / 4, note, 65);
        }
        previous = note;
    }
}

// Choisit le renversement le plus proche de l'accord précédent, sans la fondamentale quand la basse suffit
void CBandGenerator::addKeys(int tick, int length, int chord, int velocity) {
    if(chords[chord].noChord) {
        return;
    }

    if(chord != voicingChord) {
        QVector<int> tones = chords[chord].intervals, best;
        int bestCost = 0;

        if(tones.size() > 3) tones.removeAll(0);
        if(tones.size() > 3) tones.removeAll(7);

        for(int first=0;first<tones.size();first++) {
            for(int low=KEYS_LOWEST;low<KEYS_LOWEST+12;low++) {
                QVector<int> notes;
                int cost = 0, sum = 0;

                if(low % 12 != (chords[chord].root + tones[first]) % 12) {
                    continue;
                }
                notes.append(low);
                for(int t=1;t<tones.size();t++) {
                    int pc = (chords[chord].root + tones[(first + t) % tones.size()]) % 12;
                    int note = notes.last() + 1;

                    while(note % 12 != pc) {
                        note++;
                    }
                    notes.append(note);
                }

                for(int n=0;n<notes.size();n++) {
                    sum += notes[n];
                    if(!voicing.isEmpty()) {
                        cost += 2 * abs(notes[n] - voicing[qMin(n, static_cast<int>(voicing.size()) - 1)]);
                    }
                }
                cost += abs(sum / static_cast<int>(notes.size()) - KEYS_CENTER);
                cost += qMax(0, notes.last() - notes.first() - 14) * 2;

                if(best.isEmpty() || cost < bestCost) {
                    best = notes;
                    bestCost = cost;
                }
            }
        }
        voicing = best;
        voicingChord = chord;
    }

    for(int note : voicing) {
        add(bpKeys, tick, length, note, velocity);
    }
}

void CBandGenerator::generateKeys(int bar, bool sectionB) {
    const QVector<const char *>& patterns = sectionB ? style.keysB : style.keysA;
    const char *steps = patterns[pick(static_cast<int>(patterns.size()))];
    int nbSteps = static_cast<int>(strlen(steps));
    int stepTicks = TICKS_PER_BAR / nbSteps;

    for(int step=0;step<nbSteps;step++) {
        char code = steps[step];
        int tick = bar * TICKS_PER_BAR + step * stepTicks, end = tick + stepTicks;

        if(code == '.' || code == '-') {
            continue;
        }
        for(int s=step+1;s<nbSteps && steps[s] == '-';s++) {
            end += stepTicks;
        }

        if(code == 'y') {
            addKeys(tick, end - tick + TICKS_PER_BEAT / 2, beatChord[tick / TICKS_PER_BEAT + 1], 82);
            continue;
        }

        while(tick < end) {
            int beat = tick / TICKS_PER_BEAT;
            int stop = qMin(end, nextChange(beat) * TICKS_PER_BEAT);

            addKeys(tick, stop - tick - stepTicks / 8, beatChord[beat], code == 'X' ? 92 : 76);
            tick = stop;
        }
    }
}

void CBandGenerator::generateEnding(int bar) {
    int start = bar * TICKS_PER_BAR, chord = beatChord[bar * BEATS_PER_BAR];

    add(bpDrums, start, TICKS_PER_BEAT, 36, 110);
    add(bpDrums, start, TICKS_PER_BAR, CRASH, 105);
    if(!chords[chord].noChord) {
        add(bpBass, start, TICKS_PER_BAR - TICKS_PER_BEAT / 4, bassRoot(chord), 105);
        addKeys(start, TICKS_PER_BAR - TICKS_PER_BEAT / 4, chord, 88);
    }
}

void CBandGenerator::finalize(void) {
    std::stable_sort(song.notes.begin(), song.notes.end(), [](const SBandNote& a, const SBandNote& b) { return a.tick < b.tick; });

    // Une note rejouée coupe la précédente : son arrêt ne doit pas éteindre la nouvelle
    QVector<int> last(bpNbPart * 128, -1);
    QVector<bool> removed(song.notes.size(), false);
    for(int i=0;i<song.notes.size();i++) {
        int& previous = last[song.notes[i].part * 128 + song.notes[i].note];

        if(previous != -1) {
            SBandNote& note = song.notes[previous];

            if(note.tick == song.notes[i].tick) {
                removed[previous] = true;
            }else {
                note.length = qMin(note.length, song.notes[i].tick - note.tick);
            }
        }
        previous = i;
    }
    for(int i=static_cast<int>(song.notes.size())-1;i>=0;i--) {
        if(removed[i]) {
            song.notes.remove(i);
        }
    }
}
