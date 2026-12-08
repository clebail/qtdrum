#!/bin/sh

# Usage : ./startFluidsynth.sh [soundfont.sf2]
case "$(uname)" in
    Darwin)
        DRIVER=coreaudio
        MIDI_DRIVER=coremidi
        DEFAULT_SF2="$(brew --prefix 2>/dev/null)/share/soundfonts/default.sf2"
        ;;
    *)
        DRIVER=alsa
        MIDI_DRIVER=alsa_seq
        DEFAULT_SF2=/usr/share/sounds/sf2/FluidR3_GM.sf2
        ;;
esac

SF2="${1:-${SOUNDFONT:-$DEFAULT_SF2}}"

if [ ! -f "$SF2" ]; then
    echo "Soundfont introuvable : $SF2" >&2
    echo "Usage : $0 /chemin/vers/soundfont.sf2" >&2
    exit 1
fi

fluidsynth -a "$DRIVER" -m "$MIDI_DRIVER" -l --server -i -g 1.5 "$SF2" &
