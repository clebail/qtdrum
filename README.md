<p align="center">
  <img src="resources/images/drum-icon.svg" alt="qtdrum icon" width="128">
</p>

# 🥁 qtdrum

> A tiny, no-nonsense drum machine for **Linux** and **macOS**, built with Qt & RtMidi — because sometimes a guitarist just needs a robot to keep the beat.

![qtdrum in action](https://github.com/clebail/qtdrum/raw/master/resources/images/screen_shot_1.png "qtdrum")

## What is this thing?

I wanted a metronome with attitude. Something I could point at while practicing guitar that wouldn't judge my timing, wouldn't crash, and wouldn't need a 4 GB DAW just to go *boom-tss-boom-tss*.

So `qtdrum` was born: a featherweight loop sequencer that fires MIDI notes at your favorite soft synth (FluidSynth, Timidity, whatever you've got plugged in) with rock-solid timing courtesy of **POSIX timers**. No fluff. No subscriptions. Just groove.

## ✨ Features

- 🎛️ **WYSIWYG loop editor** — click the grid, build your beat, watch it play. What you punch in is what you get.
- 🔢 **Fully tweakable grid** — choose how many beats and how many subdivisions per beat. From a lazy 4/4 to a math-rock nightmare.
- 🗣️ **Spoken bar count** — a human voice counts every minute up to 20 so you never lose track (and yes, you can shut it up).
- 🤫 **Smart muting** — silence *X measures out of N* on a loop. Perfect for practicing those "leave space for the singer" moments.
- 🦶 **Footswitch-friendly** — start/stop with a single key (defaults to `B`) so your hands stay on the guitar. Bump the tempo up/down or reset on the fly too.
- 🎤 **Start on a note** — arm it, play the chosen note on your guitar (or sing it), and the drums kick in. Note, octave (or any octave), audio input, sensitivity and hold time are all set from the Options dialog, with a live "what I hear" meter and a *Learn* button. Toggle it with the **Mic start** checkbox.
- ⏱️ **POSIX timers under the hood** — tight, drift-resistant timing instead of flaky GUI timers.
- 💾 **Save & load your grooves** — store your patterns as plain-text `.qdr` files and bring them back any time.

## 🎷 Accompaniment

Need more than a drummer? Switch to the **Accompaniment** tab, pick a style, type your chords and hit play: drums, bass and keys are generated for the whole song, with fills, a count-in and an ending. Every take is a little different.

```
[A] F7 | Bb7 | F7 | %
Bb7 | % | F7 | D7
Gm7 | C7 | F7 D7 | Gm7 C7
```

- `|` separates bars, `%` repeats the previous one, and `C / / G7` gives one beat to each item.
- `[A]` sections use the main variation of the style, any other letter (`[B]`, `[C]`...) the second one.
- **Styles**: jazz swing, blues shuffle, bossa nova, rock, pop ballad, funk, reggae, country. All in 4/4.
- Chords are saved in the `.qdr` file next to the drum pattern. The **Drums** tab is still the plain drum machine.

The drums are played by real drummers: `resources/grooves.txt` holds bars picked from Google's [Groove MIDI Dataset](https://magenta.tensorflow.org/datasets/groove), with their original timing and dynamics. Each song sticks to one drummer, recorded close to your tempo, and bass and keys follow their swing.

Bass and keys are plain text patterns in `CBandStyles.cpp`, so adding a style takes a few lines.

> Grooves adapted from the Groove MIDI Dataset, © Google LLC, licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Gillick, Roberts, Engel, Eck and Bamman, *Learning to Groove with Inverse Sequence Transformations*, ICML 2019. Extracted with `tools/extract_grooves.py`.

## 🎹 How it works

`qtdrum` doesn't make a single sound on its own — it's a conductor, not an orchestra. It sends **MIDI** to whatever synth you point it at:

```bash
# Pick your poison:
./startFluidsynth.sh   # FluidSynth
./startTimidity.sh     # Timidity
```

Then launch `qtdrum`, choose the MIDI port, paint a pattern, and hit play. 🎸

The FluidSynth script expects the General MIDI soundfont at `/usr/share/sounds/sf2/FluidR3_GM.sf2`. On Debian / Ubuntu:

```bash
sudo apt install fluidsynth fluid-soundfont-gm   # or: timidity
```

## 🔨 Building

You'll need **Qt6** (core, gui, widgets, multimedia) and **RtMidi**.

On Debian / Ubuntu:

```bash
sudo apt install qt6-base-dev qt6-multimedia-dev qt6-tools-dev-tools librtmidi-dev
```

Then:

```bash
qmake6
make
./qtdrum
```

Upgrading from an old Qt5 build? Wipe the generated files first, or `make` will pick up stale Qt5 `moc_*` / `ui_*` files:

```bash
git clean -fX   # removes only git-ignored build artifacts
qmake6 && make
```

### 🍎 macOS

With [Homebrew](https://brew.sh):

```bash
brew install qt rtmidi fluid-synth
qmake
make
open qtdrum.app
```

`qmake` builds a proper `qtdrum.app` bundle (icon and French translation included). macOS has no POSIX timers (`timer_create`), so the beat is driven by a strict GCD dispatch timer instead.

macOS doesn't expose a MIDI synth on its own, so start FluidSynth first — it shows up as a CoreMIDI port. Homebrew doesn't ship a General MIDI soundfont: download one (e.g. FluidR3_GM.sf2) and pass it to the script:

```bash
./startFluidsynth.sh ~/Music/FluidR3_GM.sf2   # or: SOUNDFONT=... ./startFluidsynth.sh
```

Then launch `qtdrum` and pick the FluidSynth port. If no MIDI port is available, qtdrum still opens — it just stays silent until you pick one.

## ⌨️ Default shortcuts

| Key   | Action              |
|-------|---------------------|
| `B`   | Play / Stop         |
| `+`   | Tempo up (+5 BPM)   |
| `-`   | Tempo down (-5 BPM) |
| `0`   | Reset the loop      |

All remappable from the Options dialog — click a field and press the key (or your trusty footswitch).

No footswitch? Build one: [`arduino/`](arduino/README.md) has a 4-button **Bluetooth pedal** for an ESP32-C3 SuperMini (a few euros), seen by the computer as a keyboard.

## 🎤 Start on a microphone note

Tick **Mic start** in the main window (or the *Start on microphone note* group in Options): while stopped, qtdrum listens to the selected audio input and starts the loop as soon as it hears the configured note for the hold time (80 ms by default). It stops listening while playing, so the drums can't re-trigger it, and listens again once you hit stop.

- **Open string** — pick a guitar (standard tuning) or bass open string in one click; it fills in the note and octave below.
- **Start note / octave** — e.g. `E` + `2` for the low E string, or *Any octave* to accept every E. Hit a note and press *Learn* to pick it up.
- **Sensitivity threshold** — anything quieter (in dBFS) is ignored; watch the level bar (it turns green above the threshold) and click or drag on it to set the threshold just above the room noise.
- **Hold time** — how long the note must ring before starting, to avoid false starts.

Pitch is detected with the YIN algorithm, from about 40 Hz (low E of a bass) to 1.5 kHz. On macOS the system asks for microphone access the first time.

## 📜 What's new

- 🎤 **Start on a microphone note** — the loop starts when you play a configurable note; can be switched on and off.
- 🦶 **DIY Bluetooth pedal** — ESP32-C3 SuperMini sketch and wiring in `arduino/`.
- 🪟 **Redesigned Options dialog** — press the key to assign a shortcut, open-string presets, and a level meter you click to set the threshold.
- 🍎 **macOS support** — GCD timer instead of POSIX timers, Homebrew RtMidi via `pkg-config`, `.app` bundle with its own icon, CoreAudio/CoreMIDI FluidSynth script.
- 🚀 **Ported to Qt6** — builds with `qmake6`; the spoken bar count now plays through `QAudioOutput`.
- 🐢 **Slow tempos fixed** — the beat no longer refuses to start at 60 BPM or below with one subdivision per beat.
- 🔁 **Reset key remappable** — the reset shortcut list in the Options dialog is no longer empty.
- 🎚️ **Finer tempo steps** — `+` / `-` now move the tempo by 5 BPM instead of 10.
- 🎨 **New icon colour** — the drum kit is now purple, so it stays visible on light themes too.

---

Made with 🥁 and a guitar that needed a drummer. Happy jamming!
