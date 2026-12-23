#!/bin/sh

# Usage : [AUDIO_DEVICE="Nom du périphérique"] ./startFluidsynth.sh [soundfont.sf2]
#   AUDIO_DEVICE : sortie audio à utiliser (ex. "JBL GO Essential").
#                  Par défaut, la sortie par défaut du système au lancement.
case "$(uname)" in
    Darwin)
        DRIVER=coreaudio
        DEVICE_OPT=audio.coreaudio.device
        MIDI_DRIVER=coremidi
        DEFAULT_SF2="$(brew --prefix 2>/dev/null)/share/soundfonts/default.sf2"
        ;;
    *)
        DRIVER=alsa
        DEVICE_OPT=audio.alsa.device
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

if [ -n "$AUDIO_DEVICE" ]; then
    set -- -o "$DEVICE_OPT=$AUDIO_DEVICE"
else
    set --
fi

fluidsynth -a "$DRIVER" -m "$MIDI_DRIVER" "$@" -l --server -i -g 1.5 "$SF2" &
