#ifndef CBANDPANEL_H
#define CBANDPANEL_H

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QWidget>
#include "CBandGenerator.h"
#include "CChordGridWidget.h"

class CBandPanel : public QWidget {
    Q_OBJECT
public:
    explicit CBandPanel(QWidget *parent = nullptr);

    CChordGrid getGrid(void) const;
    const SBandStyle& getStyle(void) const;
    int getNbChorus(void) const;
    int getVolume(EBandPart part) const;
    bool isMuted(EBandPart part) const;

    void setEditable(bool editable);
    void setPosition(int playedBar, int gridBar, int beat);
    void clearPosition(void);

    // Lignes "Band: ..." et "Chords: ..." du fichier .qdr
    void reset(void);
    QString toFile(bool active) const;
    // Vrai si le fichier a été enregistré depuis cet onglet
    bool isActiveInFile(void) const;
    bool loadFileLine(const QString& key, const QString& value);
signals:
    void edited(void);
    void styleTempo(int tempo);
    void volumeChanged(int part, int volume);
    void muteChanged(int part, bool mute);
private slots:
    void onStyleActivated(int index);
    void onGridChanged(void);
private:
    QComboBox *cbStyle;
    QSpinBox *spChorus, *spTranspose;
    QPlainTextEdit *teChords;
    QLabel *lbStatus;
    QScrollArea *scrollArea;
    CChordGridWidget *gridWidget;
    bool activeInFile;
    QSlider *sliders[bpCount];
    QCheckBox *checks[bpCount];
};

#endif // CBANDPANEL_H
