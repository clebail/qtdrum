#include <QAudioSource>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QCoreApplication>
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QPermissions>
#endif
#include <QStringList>
#include <QtMath>
#include "CNoteDetector.h"

#define MIN_FREQUENCY           (40.0)      // ~ Mi grave de la basse
#define MAX_FREQUENCY           (1500.0)
#define YIN_THRESHOLD           (0.15)

CNoteDetector::CNoteDetector(QObject *parent) : QObject(parent) {
    audioSource = nullptr;
    ioDevice = nullptr;
    threshold = -40.0;
    wanted = false;
}

CNoteDetector::~CNoteDetector() {
    stop();
}

void CNoteDetector::start(const QByteArray &deviceId) {
    stop();
    wanted = true;

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0) && QT_CONFIG(permissions)
    QMicrophonePermission permission;

    switch(qApp->checkPermission(permission)) {
    case Qt::PermissionStatus::Undetermined:
        qApp->requestPermission(permission, this, [this, deviceId](const QPermission &result) {
            if(result.status() == Qt::PermissionStatus::Granted) {
                if(wanted) {
                    open(deviceId);
                }
            }else {
                emit(error(tr("Microphone access denied")));
            }
        });
        return;
    case Qt::PermissionStatus::Denied:
        emit(error(tr("Microphone access denied")));
        return;
    case Qt::PermissionStatus::Granted:
        break;
    }
#endif

    open(deviceId);
}

void CNoteDetector::open(const QByteArray &deviceId) {
    QAudioDevice device = QMediaDevices::defaultAudioInput();

    if(!deviceId.isEmpty()) {
        const QList<QAudioDevice> devices = QMediaDevices::audioInputs();

        for(const QAudioDevice &d : devices) {
            if(d.id() == deviceId) {
                device = d;
                break;
            }
        }
    }

    if(device.isNull()) {
        emit(error(tr("No audio input available")));
        return;
    }

    format.setSampleRate(48000);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Float);
    if(!device.isFormatSupported(format)) {
        format = device.preferredFormat();
    }

    samples.clear();
    audioSource = new QAudioSource(device, format, this);
    ioDevice = audioSource->start();
    if(ioDevice == nullptr) {
        delete audioSource;
        audioSource = nullptr;
        emit(error(tr("Unable to open audio input")));
        return;
    }

    connect(ioDevice, &QIODevice::readyRead, this, &CNoteDetector::onReadyRead);
}

void CNoteDetector::stop(void) {
    wanted = false;

    if(audioSource != nullptr) {
        audioSource->stop();
        delete audioSource;
        audioSource = nullptr;
    }
    ioDevice = nullptr;
    samples.clear();
}

bool CNoteDetector::isRunning(void) const {
    return audioSource != nullptr;
}

void CNoteDetector::setThreshold(int dB) {
    threshold = dB;
}

QString CNoteDetector::pitchClassName(int pitchClass) {
    static const char *names[12] = {
        QT_TRANSLATE_NOOP("CNoteDetector", "C"), QT_TRANSLATE_NOOP("CNoteDetector", "C#"),
        QT_TRANSLATE_NOOP("CNoteDetector", "D"), QT_TRANSLATE_NOOP("CNoteDetector", "D#"),
        QT_TRANSLATE_NOOP("CNoteDetector", "E"), QT_TRANSLATE_NOOP("CNoteDetector", "F"),
        QT_TRANSLATE_NOOP("CNoteDetector", "F#"), QT_TRANSLATE_NOOP("CNoteDetector", "G"),
        QT_TRANSLATE_NOOP("CNoteDetector", "G#"), QT_TRANSLATE_NOOP("CNoteDetector", "A"),
        QT_TRANSLATE_NOOP("CNoteDetector", "A#"), QT_TRANSLATE_NOOP("CNoteDetector", "B")
    };

    return QCoreApplication::translate("CNoteDetector", names[((pitchClass % 12) + 12) % 12]);
}

QString CNoteDetector::noteName(int midiNote) {
    // Convention MIDI 60 = Do4 (C4).
    return pitchClassName(midiNote % 12) + QString::number(midiNote / 12 - 1);
}

void CNoteDetector::onReadyRead(void) {
    if(ioDevice == nullptr) {
        return;
    }

    const QByteArray data = ioDevice->readAll();
    const int bytesPerFrame = format.bytesPerFrame();
    const int bytesPerSample = format.bytesPerSample();
    const int channels = format.channelCount();

    if(bytesPerFrame <= 0) {
        return;
    }

    // Conversion en mono flottant (moyenne des canaux).
    const char *ptr = data.constData();
    const int nbFrames = static_cast<int>(data.size()) / bytesPerFrame;
    for(int i=0;i<nbFrames;i++) {
        float value = 0;

        for(int c=0;c<channels;c++) {
            value += format.normalizedSampleValue(ptr + c * bytesPerSample);
        }
        samples.append(value / channels);
        ptr += bytesPerFrame;
    }

    // Fenêtres de 2 périodes de la fréquence la plus grave, avec recouvrement de moitié.
    const int maxTau = qCeil(format.sampleRate() / MIN_FREQUENCY);
    const int windowSize = 2 * maxTau;

    while(samples.size() >= windowSize) {
        analyse(samples.constData());
        samples.remove(0, maxTau);
    }
}

void CNoteDetector::analyse(const float *window) {
    const int sampleRate = format.sampleRate();
    const int windowSize = 2 * qCeil(sampleRate / MIN_FREQUENCY);
    double sum = 0;

    for(int i=0;i<windowSize;i++) {
        sum += static_cast<double>(window[i]) * window[i];
    }

    double rms = qSqrt(sum / windowSize);
    double dB = (rms > 0 ? 20.0 * std::log10(rms) : -100.0);

    emit(levelChanged(dB));

    if(dB < threshold) {
        emit(noteDetected(-1, 0));
        return;
    }

    double frequency = detectPitch(window, sampleRate);
    if(frequency <= 0) {
        emit(noteDetected(-1, 0));
        return;
    }

    int midiNote = qRound(69.0 + 12.0 * std::log2(frequency / 440.0));
    emit(noteDetected(midiNote, frequency));
}

// Algorithme YIN (de Cheveigné & Kawahara, 2002).
double CNoteDetector::detectPitch(const float *window, int sampleRate) const {
    const int maxTau = qCeil(sampleRate / MIN_FREQUENCY);
    const int minTau = qMax(2, qFloor(sampleRate / MAX_FREQUENCY));
    const int integration = maxTau;
    QVector<double> d(maxTau + 1, 0.0);
    double runningSum = 0;
    int tau;

    // Fonction de différence puis différence moyenne normalisée cumulée.
    d[0] = 1;
    for(tau=1;tau<=maxTau;tau++) {
        double diff = 0;

        for(int j=0;j<integration;j++) {
            double delta = static_cast<double>(window[j]) - window[j + tau];
            diff += delta * delta;
        }

        runningSum += diff;
        d[tau] = (runningSum > 0 ? diff * tau / runningSum : 1);
    }

    // Premier creux sous le seuil absolu.
    for(tau=minTau;tau<maxTau;tau++) {
        if(d[tau] < YIN_THRESHOLD) {
            while(tau + 1 < maxTau && d[tau + 1] < d[tau]) {
                tau++;
            }
            break;
        }
    }

    if(tau >= maxTau) {
        return -1;
    }

    // Interpolation parabolique pour affiner la période.
    double betterTau = tau;
    if(tau > 1 && tau < maxTau) {
        double s0 = d[tau - 1], s1 = d[tau], s2 = d[tau + 1];
        double denom = 2 * (2 * s1 - s2 - s0);

        if(denom != 0) {
            betterTau = tau + (s2 - s0) / denom;
        }
    }

    return sampleRate / betterTau;
}
