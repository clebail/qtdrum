#include <QCoreApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include "CBandPanel.h"

#define DEFAULT_STYLE           "shuffle"
#define DEFAULT_CHORUS          3
#define DEFAULT_CHORDS          "[A] F7 | Bb7 | F7 | %\nBb7 | % | F7 | D7\nGm7 | C7 | F7 D7 | Gm7 C7"

static const int defaultVolumes[bpCount] = {100, 105, 80};

CBandPanel::CBandPanel(QWidget *parent) : QWidget(parent) {
    QVBoxLayout *layout = new QVBoxLayout(this);
    QGridLayout *settings = new QGridLayout();
    QGridLayout *mixer = new QGridLayout();
    const QString names[bpCount] = {tr("Drums"), tr("Bass"), tr("Keys")};

    cbStyle = new QComboBox(this);
    for(const SBandStyle& style : bandStyles()) {
        cbStyle->addItem(QCoreApplication::translate("CBandStyles", style.name));
    }
    spChorus = new QSpinBox(this);
    spChorus->setRange(1, 99);
    spTranspose = new QSpinBox(this);
    spTranspose->setRange(-11, 11);

    settings->addWidget(new QLabel(tr("Style :"), this), 0, 0);
    settings->addWidget(cbStyle, 0, 1);
    settings->addWidget(new QLabel(tr("Choruses :"), this), 0, 2);
    settings->addWidget(spChorus, 0, 3);
    settings->addWidget(new QLabel(tr("Transpose :"), this), 0, 4);
    settings->addWidget(spTranspose, 0, 5);
    settings->setColumnStretch(1, 1);
    layout->addLayout(settings);

    teChords = new QPlainTextEdit(this);
    teChords->setPlaceholderText(tr("[A] F7 | Bb7 | % | Cm7 F7"));
    teChords->setToolTip(tr("Bars are separated by |, % repeats the previous bar, [A] and [B] start a section.\nC / / G7 gives one beat to each item. Press Escape to leave the editor."));
    teChords->setMinimumHeight(90);
    teChords->setMaximumHeight(150);
    layout->addWidget(teChords);

    lbStatus = new QLabel(this);
    lbStatus->setWordWrap(true);
    layout->addWidget(lbStatus);

    gridWidget = new CChordGridWidget(this);
    scrollArea = new QScrollArea(this);
    scrollArea->setWidget(gridWidget);
    scrollArea->setWidgetResizable(true);
    scrollArea->setMinimumWidth(gridWidget->minimumWidth() + 24);
    layout->addWidget(scrollArea, 1);

    for(int i=0;i<bpCount;i++) {
        checks[i] = new QCheckBox(names[i], this);
        checks[i]->setFocusPolicy(Qt::NoFocus);
        sliders[i] = new QSlider(Qt::Horizontal, this);
        sliders[i]->setRange(0, 127);
        sliders[i]->setFocusPolicy(Qt::NoFocus);
        mixer->addWidget(checks[i], 0, i * 2);
        mixer->addWidget(sliders[i], 0, i * 2 + 1);

        connect(sliders[i], &QSlider::valueChanged, this, [this, i](int value) { emit volumeChanged(i, value); emit edited(); });
        connect(checks[i], &QCheckBox::toggled, this, [this, i](bool on) { emit muteChanged(i, !on); emit edited(); });
    }
    layout->addLayout(mixer);

    connect(cbStyle, SIGNAL(activated(int)), this, SLOT(onStyleActivated(int)));
    connect(cbStyle, SIGNAL(currentIndexChanged(int)), this, SIGNAL(edited()));
    connect(spChorus, SIGNAL(valueChanged(int)), this, SIGNAL(edited()));
    connect(spTranspose, SIGNAL(valueChanged(int)), this, SLOT(onGridChanged()));
    connect(teChords, SIGNAL(textChanged()), this, SLOT(onGridChanged()));

    reset();
}

CChordGrid CBandPanel::getGrid(void) const {
    return CChordGrid::parse(teChords->toPlainText(), spTranspose->value());
}

const SBandStyle& CBandPanel::getStyle(void) const {
    return bandStyles()[cbStyle->currentIndex()];
}

int CBandPanel::getNbChorus(void) const {
    return spChorus->value();
}

bool CBandPanel::isActiveInFile(void) const {
    return activeInFile;
}

int CBandPanel::getVolume(EBandPart part) const {
    return sliders[part]->value();
}

bool CBandPanel::isMuted(EBandPart part) const {
    return !checks[part]->isChecked();
}

void CBandPanel::setEditable(bool editable) {
    cbStyle->setEnabled(editable);
    spChorus->setEnabled(editable);
    spTranspose->setEnabled(editable);
    teChords->setEnabled(editable);
}

void CBandPanel::setPosition(int playedBar, int gridBar, int beat) {
    gridWidget->setPosition(gridBar, beat);
    if(gridBar != -1) {
        int nbBars = static_cast<int>(getGrid().bars.size());
        QRect rect = gridWidget->barRect(gridBar);

        lbStatus->setText(tr("Chorus %1/%2, bar %3/%4").arg(playedBar / nbBars + 1).arg(getNbChorus()).arg(gridBar + 1).arg(nbBars));
        scrollArea->ensureVisible(rect.center().x(), rect.center().y(), 0, rect.height());
    }else {
        lbStatus->setText(playedBar < 0 ? tr("Count-in") : tr("Ending"));
    }
}

void CBandPanel::clearPosition(void) {
    gridWidget->setPosition(-1, -1);
    QSignalBlocker blocker(this);
    onGridChanged();
}

void CBandPanel::onStyleActivated(int index) {
    emit styleTempo(bandStyles()[index].tempo);
}

void CBandPanel::onGridChanged(void) {
    CChordGrid grid = getGrid();

    gridWidget->setGrid(grid);
    if(grid.errors.isEmpty()) {
        lbStatus->setStyleSheet("");
        lbStatus->setText(tr("%n bar(s)", "", static_cast<int>(grid.bars.size())));
    }else {
        lbStatus->setStyleSheet("color: #c0392b;");
        lbStatus->setText(grid.errors.first());
    }

    emit edited();
}

void CBandPanel::reset(void) {
    cbStyle->setCurrentIndex(bandStyleIndex(DEFAULT_STYLE));
    activeInFile = false;
    spChorus->setValue(DEFAULT_CHORUS);
    spTranspose->setValue(0);
    for(int i=0;i<bpCount;i++) {
        sliders[i]->setValue(defaultVolumes[i]);
        checks[i]->setChecked(true);
    }
    teChords->setPlainText(DEFAULT_CHORDS);
}

QString CBandPanel::toFile(bool active) const {
    QStringList params;
    QString content;

    params << getStyle().id << QString::number(getNbChorus()) << QString::number(spTranspose->value()) << (active ? "0" : "1");
    for(int i=0;i<bpCount;i++) {
        params << QString::number(sliders[i]->value()) << (checks[i]->isChecked() ? "1" : "0");
    }

    content = "Band: " + params.join(",") + "\n";
    const QStringList lines = teChords->toPlainText().split('\n');
    for(QString line : lines) {
        // ": " sépare la clé de la valeur dans le fichier
        content += "Chords: " + line.replace(": ", ":") + "\n";
    }

    return content;
}

bool CBandPanel::loadFileLine(const QString& key, const QString& value) {
    if(key == "Band") {
        QStringList params = value.split(",");

        if(params.size() == 4 + 2 * bpCount) {
            cbStyle->setCurrentIndex(bandStyleIndex(params[0]));
            spChorus->setValue(params[1].toInt());
            spTranspose->setValue(params[2].toInt());
            activeInFile = params[3] == "0";
            for(int i=0;i<bpCount;i++) {
                sliders[i]->setValue(params[4 + i * 2].toInt());
                checks[i]->setChecked(params[5 + i * 2] == "1");
            }
        }
        teChords->clear();

        return true;
    }

    if(key == "Chords") {
        teChords->setPlainText(teChords->document()->isEmpty() ? value : teChords->toPlainText() + "\n" + value);

        return true;
    }

    return false;
}
