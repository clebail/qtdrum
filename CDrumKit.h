#ifndef CDRUMKIT_H
#define CDRUMKIT_H

#include <QStringList>
#include <RtMidi.h>
#include <mutex>

class CDrumKit {
public:
    static CDrumKit * getInstance(void);

    void init(int portNumber);
    void playNote(char note);
    void send(int status, int data1, int data2 = -1);
    QStringList getMidiPorts(void);
private:
    RtMidiOut *midiOut;
    std::mutex mutex;

    CDrumKit(void);


};

#endif // CDRUMKIT_H
