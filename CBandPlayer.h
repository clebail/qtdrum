#ifndef CBANDPLAYER_H
#define CBANDPLAYER_H

#include <QObject>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include "CBandGenerator.h"

// Joue un morceau généré dans son propre thread, sur des échéances absolues pour ne pas dériver
class CBandPlayer : public QObject {
    Q_OBJECT
public:
    explicit CBandPlayer(QObject *parent = nullptr);
    ~CBandPlayer();

    void start(const SBandSong& song, int tempo);
    void stop(void);
    bool isRunning(void) const;
    void setTempo(int tempo);
    void setVolume(EBandPart part, int volume);
    void setMute(EBandPart part, bool mute);
signals:
    // playedBar compte les mesures depuis la fin du décompte, gridBar vaut -1 hors de la grille
    void beat(int playedBar, int gridBar, int beat);
    void finished(int session);
public:
    int getSession(void) const;
private:
    std::thread thread;
    std::mutex mutex;
    std::condition_variable condition;
    bool stopRequested;
    bool running;
    int session;
    std::atomic<int> tempo;
    std::atomic<int> volumes[bpNbPart];
    std::atomic<bool> mutes[bpNbPart];

    void run(SBandSong song, int session);
    void sendVolume(EBandPart part);
};

#endif // CBANDPLAYER_H
