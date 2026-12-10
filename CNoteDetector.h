#ifndef CNOTEDETECTOR_H
#define CNOTEDETECTOR_H

#include <QObject>
#include <QAudioFormat>
#include <QVector>

class QAudioSource;
class QIODevice;

// Écoute une entrée audio (micro) et détecte la hauteur de la note jouée (algorithme YIN).
class CNoteDetector : public QObject {
    Q_OBJECT
public:
    explicit CNoteDetector(QObject *parent = nullptr);
    ~CNoteDetector();

    // deviceId vide = entrée par défaut. Demande l'accès au micro si nécessaire.
    void start(const QByteArray &deviceId);
    void stop(void);
    bool isRunning(void) const;

    // Seuil de déclenchement en dBFS (ex : -40) : en dessous, le son est ignoré.
    void setThreshold(int dB);

    static QString noteName(int midiNote);
    static QString pitchClassName(int pitchClass);
signals:
    // Émis à chaque fenêtre d'analyse : midiNote = -1 si aucune note n'est reconnue.
    void noteDetected(int midiNote, double frequency);
    // Niveau RMS de la dernière fenêtre, en dBFS.
    void levelChanged(double dB);
    void error(const QString &message);
private slots:
    void onReadyRead(void);
private:
    QAudioSource *audioSource;
    QIODevice *ioDevice;
    QAudioFormat format;
    QVector<float> samples;
    double threshold;
    bool wanted;

    void open(const QByteArray &deviceId);
    void analyse(const float *window);
    double detectPitch(const float *window, int sampleRate) const;
};

#endif // CNOTEDETECTOR_H
