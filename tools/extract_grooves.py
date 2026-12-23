#!/usr/bin/env python3
"""Construit resources/grooves.txt à partir du Groove MIDI Dataset (Google LLC, CC BY 4.0).

https://magenta.tensorflow.org/datasets/groove
Usage : python3 -I tools/extract_grooves.py <dossier groove décompressé> resources/grooves.txt
"""
import csv
import math
import os
import statistics
import sys

BEAT = 480
BAR = BEAT * 4
EARLY = 70          # Une note jouée juste avant la barre appartient à la mesure suivante
MAX_BARS = 48       # Mesures gardées par prise
MAX_TAKES = 6       # Prises gardées par style

# Style de qtdrum : (styles du jeu de données, tempo min, tempo max, ternaire)
STYLES = {
    'swing': (('jazz/swing', 'jazz/mediumfast', 'jazz'), 90, 220, True),
    'shuffle': (('blues/shuffle', 'rock/shuffle'), 70, 140, True),
    'bossa': (('latin/brazilian-bossa',), 100, 150, False),
    'rock': (('rock', 'rock/groove8'), 90, 150, False),
    'ballad': (('rock', 'pop/soft', 'rock/groove8', 'rock/folk'), 50, 90, False),
    'funk': (('funk', 'funk/groove1', 'funk/groove2', 'funk/groove5'), 80, 140, False),
    'reggae': (('reggae', 'reggae/slow'), 60, 145, False),
    'country': (('country',), 70, 130, False),
}

# Pads Roland TD-11 hors General MIDI, ou dont le son GM ne convient pas
NOTES = {22: 42, 26: 46, 40: 38, 58: 43, 50: 48, 55: 49, 52: 57, 59: 51}
KICK, SNARES, TOMS = 36, (37, 38), (43, 45, 47, 48)
CYMBALS = (42, 46, 51, 53)


def read_midi(path):
    data = open(path, 'rb').read()
    division = int.from_bytes(data[12:14], 'big')
    pos, notes = 14, []
    while pos < len(data):
        end = pos + 8 + int.from_bytes(data[pos + 4:pos + 8], 'big')
        pos += 8
        tick = status = 0

        def varlen():
            nonlocal pos
            value = 0
            while True:
                byte = data[pos]
                pos += 1
                value = value << 7 | byte & 127
                if byte < 128:
                    return value

        while pos < end:
            tick += varlen()
            if data[pos] & 128:
                status = data[pos]
                pos += 1
            if status == 255:
                pos += 1
                size = varlen()
                pos += size
            elif status in (240, 247):
                size = varlen()
                pos += size
            elif status >> 4 in (12, 13):
                pos += 1
            else:
                if status >> 4 == 9 and data[pos + 1] > 0:
                    notes.append((tick * BEAT / division, NOTES.get(data[pos], data[pos]), data[pos + 1]))
                pos += 2
        pos = end
    return notes


def load_take(path, triplet):
    notes = [n for n in read_midi(path) if not (n[1] == 44 and n[2] < 25)]
    grid = BEAT / 3 if triplet else BEAT / 4
    if len(notes) < 40:
        return None

    # Retire l'avance ou le retard moyen du batteur, en gardant ses écarts d'une note à l'autre
    onbeat = [(t + BEAT / 2) % BEAT - BEAT / 2 for t, n, v in notes]
    onbeat = [d for d in onbeat if abs(d) < EARLY]
    offset = statistics.median(onbeat)
    spread = statistics.pstdev(onbeat)

    # Place réelle de la croche faible
    weak = [(t - offset) % BEAT / BEAT for t, n, v in notes if n in CYMBALS + SNARES + (KICK,)]
    weak = [w for w in weak if 0.55 < w < 0.80]
    swing = statistics.median(weak) if len(weak) > 8 else 0.5

    # Part des notes tombant sur le ternaire, face à la croche et à la double croche
    ternary = sum(abs(((t - offset) % BEAT / BEAT) - 2 / 3) < 0.04 for t, n, v in notes)
    binary = sum(min(abs(((t - offset) % BEAT / BEAT) - x) for x in (0.25, 0.5, 0.75)) < 0.04 for t, n, v in notes)
    if (ternary > binary) != triplet:
        return None

    loud = sorted(v for t, n, v in notes)[int(len(notes) * 0.9)]
    bars = {}
    for t, n, v in notes:
        t -= offset
        bar = math.floor((t + EARLY) / BAR)
        bars.setdefault(bar, []).append((round(t - bar * BAR), n, max(1, min(127, round(v * 108 / loud)))))

    steps = round(BAR / grid)

    def vector(hits):
        out = {}
        for t, n, v in hits:
            family = 'k' if n == KICK else 's' if n in SNARES else 'c' if n in CYMBALS else 't' if n in TOMS else 'x'
            if family in 'ksc' and v > 35:
                out[family, round(t / grid) % steps] = 1
        return out

    vectors = {b: vector(h) for b, h in bars.items()}
    mean = {}
    for vec in vectors.values():
        for key in vec:
            mean[key] = mean.get(key, 0) + 1 / len(vectors)
    norm = math.sqrt(sum(x * x for x in mean.values()))

    result = []
    for b in sorted(bars):
        hits, vec = bars[b], vectors[b]
        if b < 0 or len(hits) < 4 or not vec:
            continue
        likeness = sum(mean[k] for k in vec) / (norm * math.sqrt(len(vec)))
        toms = sum(n in TOMS for t, n, v in hits)
        busy = sum(n in SNARES or n in TOMS for t, n, v in hits if t > BAR / 2)
        if likeness > 0.72 and toms <= 1:
            result.append(('G', b, likeness, hits))
        elif busy >= 4 and likeness > 0.3 and sum(t < BAR / 2 for t, n, v in hits) >= 3:
            result.append(('F', b, likeness, hits))
    grooves = [r for r in result if r[0] == 'G']
    if not grooves:
        return None
    downbeat = mean.get(('k', 0), 0)
    return {'bars': result, 'total': len(bars), 'grooves': len(grooves), 'swing': swing if triplet else 0.5, 'spread': spread,
            'downbeat': downbeat, 'likeness': statistics.mean(r[2] for r in grooves)}


def main(source, target):
    rows = list(csv.DictReader(open(os.path.join(source, 'info.csv'))))
    lines = ['# Extrait du Groove MIDI Dataset, (c) Google LLC, licence CC BY 4.0, adapté pour qtdrum',
             '# https://magenta.tensorflow.org/datasets/groove',
             '# Gillick, Roberts, Engel, Eck, Bamman, "Learning to Groove with Inverse Sequence Transformations", ICML 2019',
             '# T style tempo swing nom / G ou F (rythme ou relance) mesure position:note:force ...']
    for style, (names, low, high, triplet) in STYLES.items():
        takes = []
        for row in rows:
            if row['style'] not in names or row['beat_type'] != 'beat' or row['time_signature'] != '4-4' or not low <= int(row['bpm']) <= high:
                continue
            take = load_take(os.path.join(source, row['midi_filename']), triplet)
            if take is None or take['grooves'] < 12 or take['grooves'] < take['total'] * (0.3 if style == 'swing' else 0.45):
                continue
            if triplet and take['swing'] < 0.58:
                continue
            if style not in ('swing', 'reggae', 'bossa') and take['downbeat'] < 0.6:
                continue
            take.update(name=row['id'], bpm=int(row['bpm']), drummer=row['drummer'])
            takes.append(take)

        # Les prises les plus régulières, en variant les tempos et les batteurs
        takes.sort(key=lambda t: -(t['likeness'] + min(t['grooves'], 40) / 200 - t['spread'] / 200))
        kept = []
        for strict in (True, False):
            for take in takes:
                close = any(abs(math.log(take['bpm'] / k['bpm'])) < 0.08 for k in kept)
                if take not in kept and len(kept) < MAX_TAKES and not (strict and close):
                    kept.append(take)
        for take in sorted(kept, key=lambda t: t['bpm']):
            bars = take['bars'][:MAX_BARS]
            fills = [b for b in take['bars'][MAX_BARS:] if b[0] == 'F'][:8]
            print(f"{style:8} {take['name']:24} {take['bpm']:3} bpm  swing {take['swing']:.2f}  régularité {take['likeness']:.2f}  "
                  f"précision ±{take['spread']:.0f} ticks  kick/1 {take['downbeat']:.2f}  G {sum(b[0] == 'G' for b in bars)} F {sum(b[0] == 'F' for b in bars + fills)} / {take['total']}")
            lines.append(f"T {style} {take['bpm']} {take['swing']:.3f} {take['name']}")
            for kind, number, _, hits in bars + fills:
                lines.append(f"{kind} {number} " + ' '.join(f'{t}:{n}:{v}' for t, n, v in sorted(hits)))
        print(f'  -> {len(takes)} prises utilisables')
    open(target, 'w').write('\n'.join(lines) + '\n')


main(sys.argv[1], sys.argv[2])
