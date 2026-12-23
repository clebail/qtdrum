#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include "CBandGenerator.h"

#define BASS_LOWEST             28
#define BASS_HIGHEST            50
#define BASS_CENTER             37
#define LEFT_LOWEST             48
#define RIGHT_LOWEST            59
#define RIGHT_HIGHEST           76
#define KEYS_TOP                69
#define CRASH                   49
#define COUNT_NOTE              42
#define FILL_EVERY              8
#define PHRASE_BARS             4
#define KICK                    36
#define SNARE                   38
#define HAT                     42
#define HAT_OPEN                46

// Relances sur la fin de la mesure, communes aux styles : deux temps, ou seulement le dernier
static const QVector<QVector<SDrumLine>>& halfFills(bool triplet) {
    static const QVector<QVector<SDrumLine>> straight = {
        {{SNARE, "xxxxX.X."}},
        {{SNARE, "xx......"}, {50, "..xx...."}, {47, "....xx.."}, {43, "......xx"}},
        {{SNARE, "..x..x.X"}, {KICK, "x..x..x."}},
        {{SNARE, "o.oxoxXX"}},
        {{SNARE, "x..x...."}, {KICK, "..x..x.."}, {47, "....x.x."}, {43, ".......X"}}
    };
    static const QVector<QVector<SDrumLine>> ternary = {
        {{SNARE, "x.xX.x"}},
        {{SNARE, "xx...."}, {50, "..xx.."}, {43, "....xx"}},
        {{SNARE, "..x..X"}, {KICK, "x..x.."}},
        {{SNARE, "oxoxXX"}},
        {{47, "x.x..."}, {SNARE, ".x..x."}, {43, "...x.X"}}
    };

    return triplet ? ternary : straight;
}

static int stepVelocity(char code) {
    return code == 'X' ? 112 : code == 'x' ? 88 : code == 'o' ? 46 : 0;
}

CBandGenerator::CBandGenerator(const SBandStyle& style, unsigned int seed) : style(style), random(seed) {
    voicingChord = breakBar = -1;
    swing = 2.0 / 3;
    take = nullptr;
    phraseStart = 0;
}

int CBandGenerator::pick(int count) {
    return static_cast<int>(random() % static_cast<unsigned>(count));
}

bool CBandGenerator::chance(double probability) {
    return pick(10000) < probability * 10000;
}

double CBandGenerator::gauss(double deviation) {
    return qBound(-2.5 * deviation, std::normal_distribution<double>(0, deviation)(random), 2.5 * deviation);
}

bool CBandGenerator::isChange(int beat) const {
    return beat == 0 || beatChord[beat] != beatChord[beat - 1];
}

// Position réellement jouée : balancement, placement du style, dérive du musicien et petite imprécision
int CBandGenerator::place(EBandPart part, int tick, int note) {
    int beat = tick / TICKS_PER_BEAT, inBeat = tick % TICKS_PER_BEAT;
    int offset = part == bpBass ? style.feel.bass : part == bpKeys ? style.feel.keys : note == SNARE ? style.feel.snare : 0;

    if(style.triplet) {
        const int weak = TICKS_PER_BEAT * 2 / 3;
        double position = swing * TICKS_PER_BEAT;

        inBeat = qRound(inBeat <= weak ? inBeat * position / weak
                                       : position + (inBeat - weak) * (TICKS_PER_BEAT - position) / (TICKS_PER_BEAT - weak));
    }else if(inBeat % (TICKS_PER_BEAT / 2) == TICKS_PER_BEAT / 4) {
        inBeat += style.feel.swing16;
    }

    return beat * TICKS_PER_BEAT + inBeat + offset + qRound(drift[part][beat] + gauss(part == bpDrums ? 2.5 : 4));
}

// Les positions sont relatives au début de la grille, le décompte est ajouté ici
void CBandGenerator::add(EBandPart part, int tick, int length, int note, int velocity) {
    int beat = tick / TICKS_PER_BEAT, bar = tick / TICKS_PER_BAR;

    if(bar == breakBar && part != bpDrums) {
        if(tick % TICKS_PER_BEAT != 0 || (beat % BEATS_PER_BAR != 0 && !isChange(beat))) {
            return;
        }
        length = qMin(length, TICKS_PER_BEAT / 2);
        velocity += 12;
    }

    velocity = qBound(1, qRound(velocity * (0.80 + 0.32 * intensity[bar]) + gauss(5)), 127);
    song.notes.append({place(part, tick, note) + TICKS_PER_BAR, length, part, note, velocity});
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

SBandSong CBandGenerator::generate(const CChordGrid& grid, int nbChorus, int tempo) {
    int nbGridBars = static_cast<int>(grid.bars.size());
    int nbBars = nbGridBars * nbChorus;

    song = SBandSong();
    song.bassProgram = style.bassProgram;
    song.keysProgram = style.keysProgram;
    chords.clear();
    beatChord.clear();
    voicing.clear();
    keysPhrase.clear();
    voicingChord = breakBar = -1;
    topNote = KEYS_TOP;
    arpeggiate = false;
    drummerBar = nullptr;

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

    // Plus c'est rapide, plus le swing se redresse
    swing = qBound(0.58, 0.69 - (tempo - 90) * 0.0008, 0.69);

    // La basse et le clavier se calent sur le swing du batteur
    chooseTake(tempo);
    if(take != nullptr && style.triplet) {
        swing = take->swing;
    }

    // Chaque musicien avance ou retarde lentement, au lieu de trembler au hasard à chaque note
    for(int part=0;part<bpNbPart;part++) {
        double value = 0;

        drift[part].clear();
        for(int beat=0;beat<beatChord.size();beat++) {
            value = value * 0.85 + gauss(part == bpDrums ? 1.5 : 3);
            drift[part].append(value);
        }
    }

    // Le morceau monte de grille en grille, et chaque phrase de 8 mesures respire
    intensity.clear();
    for(int bar=0;bar<=nbBars;bar++) {
        double progress = nbChorus > 1 ? static_cast<double>(qMin(bar / nbGridBars, nbChorus - 1)) / (nbChorus - 1) : 0.5;

        intensity.append(qBound(0.0, 0.25 + 0.5 * progress + 0.2 * (bar % FILL_EVERY) / FILL_EVERY + gauss(0.04), 1.0));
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
        bool lastChorus = nbChorus > 1 && bar >= nbBars - nbGridBars;
        bool softStyle = std::none_of(style.fill.begin(), style.fill.end(), [](const SDrumLine& line) { return line.note == SNARE; });
        int fill = 0;

        // 1 : dernier temps, 2 : deux derniers temps, 3 : relance propre au style
        if(softStyle) {
            fill = lastOfSection ? 3 : 0;
        }else if(lastOfSection) {
            fill = chance(0.35) ? 3 : chance(0.75) ? 2 : 1;
        }else if(sectionBar % FILL_EVERY == FILL_EVERY - 1) {
            fill = chance(0.5) ? 2 : 1;
        }else if(sectionBar % PHRASE_BARS == PHRASE_BARS - 1 && chance(0.35)) {
            fill = 1;
        }

        // De temps en temps, tout le monde s'arrête en fin de grille et laisse la batterie relancer
        breakBar = !softStyle && !style.walking && index == nbGridBars - 1 && nbGridBars >= PHRASE_BARS && chance(0.3) ? bar : -1;

        song.bars.append(index);
        crash = crash && (index == 0 || chance(intensity[bar]));
        drummerBar = nullptr;
        if(take != nullptr && bar != breakBar) {
            generateGroove(bar, sectionBar, sectionB || lastChorus, fill, crash);
        }else {
            generateDrums(bar, sectionB || lastChorus, fill, crash);
        }
        if(!style.walking) {
            generateBass(bar, lastOfSection);
        }
        generateKeys(bar, sectionB);

        crash = lastOfSection;
        sectionBar++;
    }

    breakBar = -1;
    if(style.walking) {
        generateWalking(nbBars * BEATS_PER_BAR);
    }

    generateEnding(nbBars);
    song.bars.append(-1);
    finalize();

    return song;
}

// Un seul batteur pour tout le morceau, de préférence enregistré à un tempo proche
void CBandGenerator::chooseTake(int tempo) {
    const QVector<SGrooveTake>& takes = CGrooveLibrary::takes(style.id);
    QVector<double> weights;
    double total = 0;

    take = nullptr;
    for(const SGrooveTake& candidate : takes) {
        double distance = std::log(static_cast<double>(tempo) / candidate.tempo) / 0.2;

        weights.append(std::exp(-distance * distance / 2) + 0.001);
        total += weights.last();
    }

    double draw = total * pick(10000) / 10000;
    for(int i=0;i<takes.size();i++) {
        draw -= weights[i];
        if(draw < 0 || i == takes.size() - 1) {
            take = &takes[i];
            return;
        }
    }
}

// Rejoue des phrases entières de la prise, choisies selon l'énergie du moment
void CBandGenerator::generateGroove(int bar, int sectionBar, bool sectionB, int fill, bool crash) {
    int inPhrase = sectionBar % PHRASE_BARS, start = bar * TICKS_PER_BAR, end = TICKS_PER_BAR, steps = style.triplet ? 12 : 16;
    bool hasSnare = std::any_of(style.fill.begin(), style.fill.end(), [](const SDrumLine& line) { return line.note == SNARE; });

    if(inPhrase == 0) {
        double wanted = qBound(0.0, intensity[bar] + (sectionB ? 0.15 : -0.1) + gauss(0.12), 1.0);

        phraseStart = take->phrases[qRound(wanted * (take->phrases.size() - 1))];
    }

    const CGrooveBar *hits = &take->bars[phraseStart + inPhrase];
    if(fill >= 2 && !take->fills.isEmpty() && (!hasSnare || chance(0.7))) {
        hits = &take->fills[pick(static_cast<int>(take->fills.size()))];
        fill = 0;
    }else if(fill != 0 && hasSnare) {
        end = fill == 1 ? TICKS_PER_BAR - TICKS_PER_BEAT : TICKS_PER_BAR / 2;
    }

    drummerBar = hits;
    for(const SGrooveHit& hit : *hits) {
        if(crash && hit.tick < TICKS_PER_BEAT / 8 && (hit.note == CRASH || hit.note == 57)) {
            crash = false;
        }
        // Une note juste avant la relance ferait doublon avec elle
        if(hit.tick < end - (end < TICKS_PER_BAR ? TICKS_PER_BEAT / 10 : 0)) {
            int velocity = qBound(1, qRound(hit.velocity * (0.86 + 0.22 * intensity[bar])), 127);

            song.notes.append({start + TICKS_PER_BAR + hit.tick, TICKS_PER_BEAT / 8, bpDrums, hit.note, velocity});
        }
    }

    if(end < TICKS_PER_BAR) {
        addFill(bar, end * steps / TICKS_PER_BAR);
    }
    if(crash) {
        add(bpDrums, start, TICKS_PER_BEAT, CRASH, 95);
    }
}

// Relance de fin de mesure, à partir du pas "fillStart"
void CBandGenerator::addFill(int bar, int fillStart) {
    const QVector<QVector<SDrumLine>>& fills = halfFills(style.triplet);
    int nbSteps = style.triplet ? 12 : 16, perBeat = nbSteps / BEATS_PER_BAR;

    for(const SDrumLine& line : fills[pick(static_cast<int>(fills.size()))]) {
        for(int step=fillStart;step<nbSteps;step++) {
            int velocity = stepVelocity(line.steps[step - nbSteps / 2]);

            if(velocity != 0) {
                // La relance pousse vers la mesure suivante
                add(bpDrums, bar * TICKS_PER_BAR + step * TICKS_PER_BAR / nbSteps, TICKS_PER_BEAT / 8, line.note, velocity - 10 + 14 * (step - fillStart) / perBeat);
            }
        }
    }
}

void CBandGenerator::generateDrums(int bar, bool sectionB, int fill, bool crash) {
    const QVector<SDrumLine>& lines = fill == 3 ? style.fill : sectionB ? style.drumsB : style.drumsA;
    int nbSteps = style.triplet ? 12 : 16, perBeat = nbSteps / BEATS_PER_BAR;
    int start = bar * TICKS_PER_BAR, stepTicks = TICKS_PER_BAR / nbSteps;
    int fillStart = fill == 1 ? nbSteps - perBeat : fill == 2 ? nbSteps / 2 : nbSteps;
    double level = intensity[bar];
    bool stopped = bar == breakBar, hasSnare = false;
    QVector<bool> snare(nbSteps, false), kick(nbSteps, false);

    if(stopped) {
        fillStart = nbSteps / 2;
    }

    for(const SDrumLine& line : lines) {
        for(int step=0;step<fillStart;step++) {
            char code = line.steps[step];
            int note = line.note, velocity = code == 'r' && chance(0.15 + 0.25 * level) ? 40 : stepVelocity(code);

            if(velocity == 0 || (stopped && step != 0)) {
                continue;
            }

            // Le charley s'ouvre parfois avant de retomber sur le temps suivant
            if(note == HAT && step == nbSteps - (style.triplet ? 1 : 2) && chance(0.2 * level)) {
                note = HAT_OPEN;
            }
            snare[step] = snare[step] || note == SNARE;
            kick[step] = kick[step] || note == KICK;
            add(bpDrums, start + step * stepTicks, TICKS_PER_BEAT / 8, note, velocity);
        }
        hasSnare = hasSnare || line.note == SNARE;
    }

    if(stopped) {
        add(bpDrums, start, TICKS_PER_BEAT, KICK, 112);
        crash = true;
    }else if(hasSnare) {
        // Notes fantômes de caisse claire et grosse caisse en plus, entre les temps
        for(int step=1;step<fillStart;step++) {
            if(step % perBeat == 0 || snare[step] || kick[step]) {
                continue;
            }
            if(chance(0.03 + 0.07 * level)) {
                add(bpDrums, start + step * stepTicks, TICKS_PER_BEAT / 8, SNARE, 32 + pick(12));
            }else if(step % perBeat == perBeat - 1 && step > nbSteps / 4 && chance(0.10 * level)) {
                add(bpDrums, start + step * stepTicks, TICKS_PER_BEAT / 8, KICK, 72);
            }
        }
    }

    if(fillStart < nbSteps) {
        addFill(bar, fillStart);
    }

    if(crash) {
        add(bpDrums, start, TICKS_PER_BEAT, CRASH, 95);
    }
}

void CBandGenerator::generateBass(int bar, bool lastOfSection) {
    const char *steps = style.bass[bar % style.bass.size()];
    int nbSteps = static_cast<int>(strlen(steps));
    int stepTicks = TICKS_PER_BAR / nbSteps;
    int start = bar * TICKS_PER_BAR;
    int lastBeat = bar * BEATS_PER_BAR + BEATS_PER_BAR - 1, limit = start + TICKS_PER_BAR;
    int next = beatChord[lastBeat + 1];
    QVector<int> hits;

    // Une petite montée vers l'accord suivant remplace parfois le dernier temps
    bool walkUp = bar != breakBar && !isChange(lastBeat) && isChange(lastBeat + 1)
            && !chords[next].noChord && !chords[beatChord[lastBeat]].noChord && chance(lastOfSection ? 0.5 : 0.3);
    if(walkUp) {
        int target = bassRoot(next), side = target - 2 < BASS_LOWEST || chance(0.25) ? 1 : -1;

        limit = lastBeat * TICKS_PER_BEAT;
        add(bpBass, limit, TICKS_PER_BEAT * 2 / 5, target + 2 * side, 90);
        add(bpBass, limit + (style.triplet ? TICKS_PER_BEAT * 2 / 3 : TICKS_PER_BEAT / 2), TICKS_PER_BEAT / 4, target + side, 97);
    }

    for(int step=0;step<nbSteps;step++) {
        char code = steps[step];
        int tick = start + step * stepTicks, end = tick + stepTicks;

        if(code == '.' || code == '-') {
            continue;
        }
        for(int s=step+1;s<nbSteps && steps[s] == '-';s++) {
            end += stepTicks;
        }
        end = qMin(end, limit);

        while(tick < end) {
            int beat = tick / TICKS_PER_BEAT;
            int stop = qMin(end, nextChange(beat) * TICKS_PER_BEAT);
            int chord = beatChord[beat];

            hits.append(tick);
            if(!chords[chord].noChord) {
                int note = bassRoot(chord);

                if(code == 'a' || code == 'y') {
                    int following = beatChord[beat + 1];

                    if(!chords[following].noChord) {
                        note = bassRoot(following) + (code == 'y' ? 0 : bassRoot(following) == BASS_LOWEST || pick(3) == 0 ? 1 : -1);
                    }
                }else {
                    note += chords[chord].degree(code);
                    if(code == '1' && step % (nbSteps / 2) != 0 && !isChange(beat) && chance(0.12)) {
                        note += 12;
                    }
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

// Neuvième à ajouter à un accord de septième, 0 si elle jurerait avec les accords voisins
int CBandGenerator::keysNinth(int chord) const {
    const CChord& current = chords[chord];
    const CChord& next = chords[qMin(chord + 1, static_cast<int>(chords.size()) - 1)];
    bool dominant = current.intervals == QVector<int>({0, 4, 7, 10});

    if(!style.keysFeel.rich || (!dominant && current.intervals != QVector<int>({0, 3, 7, 10}) && current.intervals != QVector<int>({0, 4, 7, 11}))) {
        return 0;
    }

    // Une dominante qui résout sur un accord mineur appelle la neuvième bémol
    if(dominant && !next.noChord && next.intervals.contains(3) && (next.root - current.root + 12) % 12 == 5) {
        return 13;
    }

    for(int c=qMax(0, chord-1);c<=qMin(chord+1, static_cast<int>(chords.size())-1);c++) {
        if(c != chord && !chords[c].noChord && chords[c].intervals.contains((current.root + 13 - chords[c].root) % 12)) {
            return 0;
        }
    }

    return 14;
}

// Main gauche : tierce et septième. Main droite : les couleurs, avec une note du haut qui avance par petits pas.
void CBandGenerator::chooseVoicing(int chord) {
    const CChord& current = chords[chord];
    int third = current.degree('3'), fifth = current.degree('5'), ninth = keysNinth(chord);
    bool seventh = current.intervals.size() > 3;
    QVector<int> left, right, best;
    int bestCost = 0;

    if(seventh) {
        left = {third, current.degree('7')};
        right = {ninth != 0 ? ninth : 0, fifth, third};
        if(ninth == 14 && third == 4 && left[1] == 10 && chance(0.5)) {
            right[1] = 21;
        }
        for(int interval : current.intervals) {
            if(interval > 12) {
                right[0] = interval;
            }
        }
    }else {
        left = {0, fifth};
        right = {0, third, fifth};
        for(int interval : current.intervals) {
            if(interval > 12) {
                right.append(interval);
            }
        }
    }

    // La note du haut vise un pas de deux à quatre demi-tons, en revenant vers son registre
    int wanted = topNote + (2 + pick(3)) * (chance(0.5 + (KEYS_TOP - topNote) * 0.08) ? 1 : -1);
    QVector<int> pitches;
    for(int note=RIGHT_LOWEST;note<=RIGHT_HIGHEST;note++) {
        for(int interval : right) {
            if((current.root + interval) % 12 == note % 12 && !pitches.contains(note)) {
                pitches.append(note);
            }
        }
    }

    for(int a=0;a<pitches.size();a++) {
        for(int b=a+1;b<pitches.size();b++) {
            for(int c=b+1;c<pitches.size();c++) {
                int low = pitches[a], middle = pitches[b], top = pitches[c];
                int cost = 3 * abs(top - wanted) + (top == topNote ? 5 : 0) + qMax(0, top - low - 10) * 4;

                if(low % 12 == middle % 12 || middle % 12 == top % 12 || low % 12 == top % 12) cost += 8;
                if(top - middle == 1) cost += 12;
                if(middle - low == 1) cost += 4;
                if(best.isEmpty() || cost < bestCost) {
                    best = {low, middle, top};
                    bestCost = cost;
                }
            }
        }
    }

    voicing.clear();
    for(int i=0;i<left.size();i++) {
        int note = LEFT_LOWEST + (current.root + left[i] - LEFT_LOWEST % 12 + 12) % 12;

        if(!best.contains(note)) {
            voicing.append(note);
        }
    }
    voicing += best;
    std::sort(voicing.begin(), voicing.end());
    if(!best.isEmpty()) {
        topNote = best.last();
    }
    voicingChord = chord;
}

// Les doigts ne tombent pas tous ensemble, et la note du haut ressort
void CBandGenerator::playVoicing(int tick, int length, int transpose, int velocity) {
    int spread = 0;

    for(int i=0;i<voicing.size();i++) {
        int before = static_cast<int>(song.notes.size());

        add(bpKeys, tick, length, voicing[i] + transpose, velocity + (i == voicing.size() - 1 ? 9 : voicing[i] < RIGHT_LOWEST ? -10 : -4));
        if(song.notes.size() > before) {
            song.notes.last().tick += spread;
        }
        spread += 1 + pick(6);
    }
}

void CBandGenerator::addKeys(int tick, int length, int chord, int velocity) {
    int beat = tick / TICKS_PER_BEAT, bar = tick / TICKS_PER_BAR;

    if(chords[chord].noChord) {
        return;
    }
    if(chord != voicingChord || voicing.isEmpty()) {
        chooseVoicing(chord);
    }

    if(arpeggiate && length > TICKS_PER_BEAT && bar < intensity.size() - 1) {
        // La main gauche tient, la droite égrène en croches
        const int eighth = TICKS_PER_BEAT / 2;
        int split = qMin(2, static_cast<int>(voicing.size()) - 1), nbRight = static_cast<int>(voicing.size()) - split;
        int shape = pick(2), index = 0;

        for(int i=0;i<split;i++) {
            add(bpKeys, tick, length, voicing[i], velocity - 6);
        }
        for(int offset=0;offset+eighth/2<length;offset+=eighth,index++) {
            int turn = nbRight < 2 ? 0 : index % (2 * nbRight - 2);
            int finger = turn < nbRight ? turn : 2 * nbRight - 2 - turn;

            if(offset != 0 || shape == 0) {
                add(bpKeys, tick + offset, qMin(length - offset, TICKS_PER_BEAT * 2), voicing[split + finger], velocity - 8 + (finger == nbRight - 1 ? 8 : 0));
            }
        }
        return;
    }

    if(bar != breakBar && tick >= TICKS_PER_BEAT && chance(style.keysFeel.grace)) {
        const int early = TICKS_PER_BEAT / 8;

        playVoicing(tick - early, early - 12, -1, velocity - 26);
    }

    // Un accord bref n'a jamais tout à fait la même longueur
    if(length <= TICKS_PER_BEAT / 3) {
        length = qRound(length * (0.7 + 0.08 * pick(10)));
    }
    playVoicing(tick, length, 0, velocity + (beat % 2 == 1 ? 4 : 0));
}

// Petite phrase à la main droite sur les deux derniers temps, vers l'accord suivant
void CBandGenerator::addLick(int bar) {
    int beat = bar * BEATS_PER_BAR + 2, chord = beatChord[beat], next = beatChord[beat + 2];
    int step = style.triplet ? TICKS_PER_BEAT * 2 / 3 : TICKS_PER_BEAT / 2;
    int direction = topNote > KEYS_TOP ? -1 : 1, note = topNote;
    const int nbNotes = 3 + pick(2);

    for(int i=0;i<nbNotes;i++) {
        int current = beatChord[beat + i / 2];
        QVector<int> scale = chords[current].intervals.contains(3) ? QVector<int>({0, 3, 5, 7, 10})
                           : chords[current].intervals.contains(10) ? QVector<int>({0, 3, 4, 7, 9, 10}) : QVector<int>({0, 2, 4, 7, 9});

        if(chords[current].noChord || chords[chord].noChord || chords[next].noChord) {
            return;
        }
        do {
            note += direction;
        }while(!scale.contains((note - chords[current].root + 120) % 12));

        if(note > RIGHT_HIGHEST + 3 || note < RIGHT_LOWEST) {
            return;
        }

        add(bpKeys, (beat + i / 2) * TICKS_PER_BEAT + (i % 2) * step, i % 2 == 0 ? step - 20 : TICKS_PER_BEAT - step, note, 70 + (i % 2 == 1 ? 8 : 0));
        if(chance(0.25)) {
            direction = -direction;
        }
    }
    topNote = note;
}

// En jazz, le piano reprend les accents que le batteur place entre les temps
bool CBandGenerator::answerDrummer(int bar) {
    int last = -TICKS_PER_BEAT, count = 0;

    if(drummerBar == nullptr) {
        return false;
    }

    for(const SGrooveHit& hit : *drummerBar) {
        int beat = qMax(0, hit.tick) / TICKS_PER_BEAT;
        int third = qRound((qMax(0, hit.tick) % TICKS_PER_BEAT) * 3.0 / TICKS_PER_BEAT);

        if((hit.note != SNARE && hit.note != KICK) || hit.velocity < 45 || count == 3) {
            continue;
        }
        if(third == 3) {
            third = 0;
            beat++;
        }

        int tick = beat * TICKS_PER_BEAT + third * TICKS_PER_BEAT / 3;
        if(tick >= TICKS_PER_BAR || tick - last < TICKS_PER_BEAT * 2 / 3 || third == 1) {
            continue;
        }

        // Sur la dernière croche d'un temps, on joue déjà l'accord qui arrive
        int global = bar * BEATS_PER_BAR + beat;
        addKeys(bar * TICKS_PER_BAR + tick, chance(0.6) ? TICKS_PER_BEAT / 3 : TICKS_PER_BEAT, beatChord[third == 2 ? global + 1 : global], 60 + hit.velocity / 4);
        last = tick;
        count++;
    }

    return count != 0;
}

void CBandGenerator::generateKeys(int bar, bool sectionB) {
    const QVector<const char *>& patterns = sectionB ? style.keysB : style.keysA;
    int inPhrase = bar % PHRASE_BARS, limit = (bar + 1) * TICKS_PER_BAR;

    // Une idée de deux mesures, répétée puis variée : ça s'écoute mieux qu'un tirage à chaque mesure
    if(inPhrase == 0 || keysPhrase.size() != PHRASE_BARS) {
        const QVector<const char *>& other = chance(intensity[bar] * 0.4) ? style.keysB : patterns;
        const char *first = patterns[pick(static_cast<int>(patterns.size()))];
        const char *second = other[pick(static_cast<int>(other.size()))];

        keysPhrase = {first, second, first, other[pick(static_cast<int>(other.size()))]};
        arpeggiate = chance(style.keysFeel.arpeggio);
    }

    // Le pianiste de jazz laisse parfois de l'air
    if(style.walking && inPhrase != 0 && chance(0.12)) {
        return;
    }

    if(style.walking && bar != breakBar && chance(0.45) && answerDrummer(bar)) {
        return;
    }

    if(inPhrase == PHRASE_BARS - 1 && bar != breakBar && chance(style.keysFeel.lick)) {
        limit -= 2 * TICKS_PER_BEAT;
    }

    const char *steps = keysPhrase[inPhrase];
    int nbSteps = static_cast<int>(strlen(steps));
    int stepTicks = TICKS_PER_BAR / nbSteps;

    for(int step=0;step<nbSteps;step++) {
        char code = steps[step];
        int tick = bar * TICKS_PER_BAR + step * stepTicks, end = tick + stepTicks;

        if(code == '.' || code == '-' || tick >= limit) {
            continue;
        }
        for(int s=step+1;s<nbSteps && steps[s] == '-';s++) {
            end += stepTicks;
        }

        if(code == 'y') {
            addKeys(tick, end - tick + TICKS_PER_BEAT / 2, beatChord[tick / TICKS_PER_BEAT + 1], 82);
            continue;
        }

        end = qMin(end, limit);
        while(tick < end) {
            int beat = tick / TICKS_PER_BEAT;
            int stop = qMin(end, nextChange(beat) * TICKS_PER_BEAT);

            // Quand l'accord dure, la main se déplace d'une attaque à l'autre
            if(beatChord[beat] == voicingChord && chance(0.35)) {
                voicingChord = -1;
            }
            addKeys(tick, stop - tick - stepTicks / 8, beatChord[beat], code == 'X' ? 92 : 76);
            tick = stop;
        }
    }

    if(limit < (bar + 1) * TICKS_PER_BAR) {
        addLick(bar);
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
