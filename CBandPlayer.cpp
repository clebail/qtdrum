#include <algorithm>
#include <chrono>
#include "CBandPlayer.h"
#include "CDrumKit.h"

#define NOTE_OFF                0x80
#define NOTE_ON                 0x90
#define CONTROL_CHANGE          0xb0
#define PROGRAM_CHANGE          0xc0
#define CC_VOLUME               7
#define CC_ALL_NOTES_OFF        123

static const int channels[bpNbPart] = {9, 0, 1, 9};

typedef enum _EEventType { etNoteOff = 0, etBeat, etNoteOn }EEventType;

typedef struct _SEvent {
    int tick;
    EEventType type;
    EBandPart part;
    int note, velocity;
}SEvent;

CBandPlayer::CBandPlayer(QObject *parent) : QObject(parent) {
    stopRequested = running = false;
    session = 0;
    tempo = 120;
    for(int i=0;i<bpNbPart;i++) {
        volumes[i] = 100;
        mutes[i] = false;
    }
}

CBandPlayer::~CBandPlayer() {
    stop();
}

void CBandPlayer::start(const SBandSong& song, int tempo) {
    stop();

    this->tempo = tempo;
    stopRequested = false;
    running = true;
    session++;

    CDrumKit::getInstance()->send(PROGRAM_CHANGE | channels[bpBass], song.bassProgram);
    CDrumKit::getInstance()->send(PROGRAM_CHANGE | channels[bpKeys], song.keysProgram);
    sendVolume(bpDrums);
    sendVolume(bpBass);
    sendVolume(bpKeys);

    thread = std::thread(&CBandPlayer::run, this, song, session);
}

void CBandPlayer::stop(void) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        stopRequested = true;
    }
    condition.notify_all();

    if(thread.joinable()) {
        thread.join();
    }

    if(running) {
        running = false;
        // La boîte à rythmes seule joue à plein volume
        CDrumKit::getInstance()->send(CONTROL_CHANGE | channels[bpDrums], CC_VOLUME, 127);
    }
}

bool CBandPlayer::isRunning(void) const {
    return running;
}

int CBandPlayer::getSession(void) const {
    return session;
}

void CBandPlayer::setTempo(int tempo) {
    this->tempo = tempo;
}

void CBandPlayer::setVolume(EBandPart part, int volume) {
    volumes[part] = volume;
    if(running) {
        sendVolume(part);
    }
}

void CBandPlayer::setMute(EBandPart part, bool mute) {
    mutes[part] = mute;
}

void CBandPlayer::sendVolume(EBandPart part) {
    CDrumKit::getInstance()->send(CONTROL_CHANGE | channels[part], CC_VOLUME, volumes[part]);
}

void CBandPlayer::run(SBandSong song, int session) {
    CDrumKit *kit = CDrumKit::getInstance();
    QVector<SEvent> events;

    for(const SBandNote& note : song.notes) {
        events.append({note.tick, etNoteOn, note.part, note.note, note.velocity});
        events.append({note.tick + qMax(1, note.length), etNoteOff, note.part, note.note, 0});
    }
    for(int i=0;i<song.bars.size()*BEATS_PER_BAR;i++) {
        events.append({i * TICKS_PER_BEAT, etBeat, bpCount, 0, 0});
    }
    std::stable_sort(events.begin(), events.end(), [](const SEvent& a, const SEvent& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.type < b.type;
    });

    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now();
    int tick = 0;
    bool stopped = false;

    for(const SEvent& event : events) {
        if(event.tick != tick) {
            std::unique_lock<std::mutex> lock(mutex);

            deadline += std::chrono::nanoseconds((event.tick - tick) * 60000000000LL / (static_cast<long long>(tempo) * TICKS_PER_BEAT));
            tick = event.tick;
            condition.wait_until(lock, deadline, [this] { return stopRequested; });
            stopped = stopRequested;
        }
        if(stopped) {
            break;
        }

        switch(event.type) {
        case etNoteOff:
            kit->send(NOTE_OFF | channels[event.part], event.note, 0);
            break;
        case etNoteOn:
            if(!mutes[event.part]) {
                kit->send(NOTE_ON | channels[event.part], event.note, event.velocity);
            }
            break;
        case etBeat: {
            int index = event.tick / TICKS_PER_BEAT;
            emit beat(index / BEATS_PER_BAR - 1, song.bars[index / BEATS_PER_BAR], index % BEATS_PER_BAR);
            break;
        }
        }
    }

    for(int part=bpDrums;part<=bpKeys;part++) {
        kit->send(CONTROL_CHANGE | channels[part], CC_ALL_NOTES_OFF, 0);
    }

    if(!stopped) {
        emit finished(session);
    }
}
