#include <QMediaDevices>
#include <QAudioDevice>
#include <QPushButton>
#include "COptionsDialog.h"
#include "CNoteDetector.h"

#define MIN_OCTAVE              (0)
#define MAX_OCTAVE              (7)

COptionsDialog::COptionsDialog(QWidget *parent) : QDialog(parent) {
    setupUi(this);

    // Un peu d'air au-dessus des sections qui suivent la première.
    lbSectionSpeech->setContentsMargins(0, 12, 0, 0);
    lbSectionMic->setContentsMargins(0, 12, 0, 0);

    // Texte d'aide discret.
    QFont hintFont = lbMicHint->font();
    hintFont.setPointSizeF(hintFont.pointSizeF() * 0.85);
    lbMicHint->setFont(hintFont);
    lbMicHint->setForegroundRole(QPalette::PlaceholderText);

    const QList<QKeySequenceEdit *> keyEdits = { kseqPlayStop, kseqUpTempo, kseqDownTempo, kseqReset };
    for(QKeySequenceEdit *edit : keyEdits) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        edit->setMaximumSequenceLength(1);
#endif
        edit->setClearButtonEnabled(true);
        // Pas de focus clavier automatique : sinon le premier champ se met en saisie dès l'ouverture.
        edit->setFocusPolicy(Qt::ClickFocus);
    }

    cbSpeech->addItem("English", "en");
    cbSpeech->addItem("Français", "fr");

    cbMicDevice->addItem(tr("Default"), QByteArray());
    const QList<QAudioDevice> inputs = QMediaDevices::audioInputs();
    for(const QAudioDevice &device : inputs) {
        cbMicDevice->addItem(device.description(), device.id());
    }

    for(int i=0;i<12;i++) {
        cbMicNote->addItem(CNoteDetector::pitchClassName(i), i);
    }

    cbMicOctave->addItem(tr("Any octave"), -1);
    for(int i=MIN_OCTAVE;i<=MAX_OCTAVE;i++) {
        cbMicOctave->addItem(tr("Octave %1").arg(i), i);
    }

    // Cordes à vide (accordage standard), en notes MIDI.
    struct SOpenString { const char *instrument; int string; int midiNote; };
    static const SOpenString openStrings[] = {
        { QT_TR_NOOP("Guitar"), 6, 40 }, { QT_TR_NOOP("Guitar"), 5, 45 }, { QT_TR_NOOP("Guitar"), 4, 50 },
        { QT_TR_NOOP("Guitar"), 3, 55 }, { QT_TR_NOOP("Guitar"), 2, 59 }, { QT_TR_NOOP("Guitar"), 1, 64 },
        { QT_TR_NOOP("Bass"), 4, 28 }, { QT_TR_NOOP("Bass"), 3, 33 }, { QT_TR_NOOP("Bass"), 2, 38 },
        { QT_TR_NOOP("Bass"), 1, 43 }
    };

    cbMicPreset->addItem(tr("Custom"), -1);
    for(const SOpenString &os : openStrings) {
        if(os.midiNote == 28) {
            cbMicPreset->insertSeparator(cbMicPreset->count());
        }
        cbMicPreset->addItem(tr("%1 - string %2 (%3)").arg(tr(os.instrument)).arg(os.string).arg(CNoteDetector::noteName(os.midiNote)), os.midiNote);
    }
    connect(cbMicPreset, &QComboBox::activated, this, &COptionsDialog::onMicPresetActivated);
    connect(cbMicNote, &QComboBox::currentIndexChanged, this, &COptionsDialog::syncMicPreset);
    connect(cbMicOctave, &QComboBox::currentIndexChanged, this, &COptionsDialog::syncMicPreset);

    lastHeardNote = -1;

    previewDetector = new CNoteDetector(this);
    connect(previewDetector, &CNoteDetector::noteDetected, this, &COptionsDialog::onMicNoteDetected);
    connect(previewDetector, &CNoteDetector::levelChanged, this, &COptionsDialog::onMicLevelChanged);
    connect(previewDetector, &CNoteDetector::error, this, &COptionsDialog::onMicError);

    // Seuil : la case numérique et le repère du vumètre restent synchronisés.
    connect(spMicThreshold, &QSpinBox::valueChanged, lmMicLevel, &CLevelMeter::setThreshold);
    connect(lmMicLevel, &CLevelMeter::thresholdChanged, spMicThreshold, &QSpinBox::setValue);
    connect(spMicThreshold, &QSpinBox::valueChanged, previewDetector, &CNoteDetector::setThreshold);

    connect(chkMicStart, &QCheckBox::toggled, this, &COptionsDialog::updateMicControls);
    connect(cbMicDevice, &QComboBox::currentIndexChanged, this, &COptionsDialog::updateMicPreview);

    updateMicControls();

    buttonBox->button(QDialogButtonBox::Ok)->setFocus();
}

COptionsDialog::~COptionsDialog() {
    previewDetector->stop();
}

void COptionsDialog::setKey(QKeySequenceEdit *edit, int key) {
    edit->setKeySequence(key != 0 ? QKeySequence(key) : QKeySequence());
}

int COptionsDialog::getKey(QKeySequenceEdit *edit) {
    // Seule la touche compte (pas les modificateurs) : c'est ce que compare la fenêtre principale.
    QKeySequence sequence = edit->keySequence();

    return sequence.isEmpty() ? 0 : static_cast<int>(sequence[0].key());
}

void COptionsDialog::setPlayStopButton(int key) {
    setKey(kseqPlayStop, key);
}

void COptionsDialog::setSpeechLanguage(QString language) {
    int index = cbSpeech->findData(language);

    cbSpeech->setCurrentIndex(index == -1 ? 0 : index);
}

void COptionsDialog::setUpTempoButton(int key) {
    setKey(kseqUpTempo, key);
}

void COptionsDialog::setDownTempoButton(int key) {
    setKey(kseqDownTempo, key);
}

void COptionsDialog::setResetButton(int key) {
    setKey(kseqReset, key);
}

int COptionsDialog::getPlayStopButton(void) {
    return getKey(kseqPlayStop);
}

QString COptionsDialog::getSpeechLanguage(void) {
    return cbSpeech->currentData().toString();
}

int COptionsDialog::getUpTempoButton(void) {
    return getKey(kseqUpTempo);
}

int COptionsDialog::getDownTempoButton(void) {
    return getKey(kseqDownTempo);
}

int COptionsDialog::getResetButton(void) {
    return getKey(kseqReset);
}

void COptionsDialog::setMicStartEnabled(bool enabled) {
    chkMicStart->setChecked(enabled);
    updateMicControls();
}

void COptionsDialog::setMicDevice(const QByteArray &deviceId) {
    int index = cbMicDevice->findData(deviceId);

    cbMicDevice->setCurrentIndex(index == -1 ? 0 : index);
}

void COptionsDialog::setMicNote(int pitchClass) {
    int index = cbMicNote->findData(pitchClass);

    cbMicNote->setCurrentIndex(index == -1 ? 0 : index);
}

void COptionsDialog::setMicOctave(int octave) {
    int index = cbMicOctave->findData(octave);

    cbMicOctave->setCurrentIndex(index == -1 ? 0 : index);
}

void COptionsDialog::setMicThreshold(int dB) {
    spMicThreshold->setValue(dB);
    lmMicLevel->setThreshold(dB);
    previewDetector->setThreshold(dB);
}

void COptionsDialog::setMicHold(int ms) {
    spMicHold->setValue(ms);
}

bool COptionsDialog::getMicStartEnabled(void) {
    return chkMicStart->isChecked();
}

QByteArray COptionsDialog::getMicDevice(void) {
    return cbMicDevice->currentData().toByteArray();
}

int COptionsDialog::getMicNote(void) {
    return cbMicNote->currentData().toInt();
}

int COptionsDialog::getMicOctave(void) {
    return cbMicOctave->currentData().toInt();
}

int COptionsDialog::getMicThreshold(void) {
    return spMicThreshold->value();
}

int COptionsDialog::getMicHold(void) {
    return spMicHold->value();
}

void COptionsDialog::updateMicControls(void) {
    bool enabled = chkMicStart->isChecked();
    const QList<QWidget *> widgets = {
        lbMicDevice, cbMicDevice, lbMicPreset, cbMicPreset, lbMicNote, cbMicNote, cbMicOctave,
        lbMicLevel, lmMicLevel, lbMicHeard, lbMicThreshold, spMicThreshold, lbMicHold, spMicHold, lbMicHint
    };

    for(QWidget *widget : widgets) {
        widget->setEnabled(enabled);
    }
    pbMicLearn->setEnabled(enabled && lastHeardNote >= 0);

    updateMicPreview();
}

void COptionsDialog::updateMicPreview(void) {
    // Écoute en direct pour régler le seuil et vérifier la note reconnue.
    if(chkMicStart->isChecked()) {
        previewDetector->setThreshold(spMicThreshold->value());
        previewDetector->start(getMicDevice());
    }else {
        previewDetector->stop();
        lmMicLevel->reset();
        lbMicHeard->setText(QString::fromUtf8("–"));
    }
}

void COptionsDialog::onMicNoteDetected(int midiNote, double frequency) {
    if(midiNote < 0) {
        return;
    }

    lastHeardNote = midiNote;
    pbMicLearn->setEnabled(chkMicStart->isChecked());
    lbMicHeard->setText(QString("<b>%1</b> &nbsp;%2 Hz").arg(CNoteDetector::noteName(midiNote)).arg(frequency, 0, 'f', 1));
}

void COptionsDialog::onMicLevelChanged(double dB) {
    lmMicLevel->setLevel(dB);
}

void COptionsDialog::onMicError(const QString &message) {
    lbMicHeard->setText(message);
}

void COptionsDialog::on_pbMicLearn_clicked(bool) {
    if(lastHeardNote >= 0) {
        setMicNote(lastHeardNote % 12);
        if(getMicOctave() != -1) {
            setMicOctave(lastHeardNote / 12 - 1);
        }
    }
}

void COptionsDialog::onMicPresetActivated(int index) {
    int midiNote = cbMicPreset->itemData(index).toInt();

    if(midiNote >= 0) {
        setMicNote(midiNote % 12);
        setMicOctave(midiNote / 12 - 1);
    }
}

void COptionsDialog::syncMicPreset(void) {
    // Affiche la corde à vide correspondant à la note choisie, sinon « Personnalisée ».
    int octave = getMicOctave();
    int index = (octave == -1 ? -1 : cbMicPreset->findData((octave + 1) * 12 + getMicNote()));

    cbMicPreset->setCurrentIndex(index == -1 ? 0 : index);
}
