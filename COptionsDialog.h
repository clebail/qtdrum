#ifndef COPTIONSDIALOG_H
#define COPTIONSDIALOG_H

#include <QDialog>
#include <QKeySequenceEdit>
#include "ui_COptionsDialog.h"

class CNoteDetector;

class COptionsDialog : public QDialog, private Ui::COptionsDialog {
    Q_OBJECT
public:
    explicit COptionsDialog(QWidget *parent = nullptr);
    ~COptionsDialog();

    void setPlayStopButton(int key);
    void setSpeechLanguage(QString language);
    void setUpTempoButton(int key);
    void setDownTempoButton(int key);
    void setResetButton(int key);
    int getPlayStopButton(void);
    QString getSpeechLanguage(void);
    int getUpTempoButton(void);
    int getDownTempoButton(void);
    int getResetButton(void);

    void setMicStartEnabled(bool enabled);
    void setMicDevice(const QByteArray &deviceId);
    void setMicNote(int pitchClass);
    void setMicOctave(int octave);
    void setMicThreshold(int dB);
    void setMicHold(int ms);
    bool getMicStartEnabled(void);
    QByteArray getMicDevice(void);
    int getMicNote(void);
    int getMicOctave(void);
    int getMicThreshold(void);
    int getMicHold(void);
private slots:
    void updateMicPreview(void);
    void onMicNoteDetected(int midiNote, double frequency);
    void onMicLevelChanged(double dB);
    void onMicError(const QString &message);
    void on_pbMicLearn_clicked(bool);
    void updateMicControls(void);
    void onMicPresetActivated(int index);
    void syncMicPreset(void);
private:
    CNoteDetector *previewDetector;
    int lastHeardNote;

    static void setKey(QKeySequenceEdit *edit, int key);
    static int getKey(QKeySequenceEdit *edit);
};


#endif // COPTIONSDIALOG_H
