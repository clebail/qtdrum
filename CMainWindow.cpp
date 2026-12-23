#include <QtDebug>
#include <QApplication>
#include <QFontDatabase>
#include <QMessageBox>
#include <QCloseEvent>
#include <QFileDialog>
#include <QKeyEvent>
#include <QUrl>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QPlainTextEdit>
#include <QRandomGenerator>
#include "CMainWindow.h"
#include "CDrumKit.h"
#include "COptionsDialog.h"
#include "CTheme.h"
#include "CNoteDetector.h"

#define ONE_MINUTE              (static_cast<int>(60000))
#define ONE_SECOND              (static_cast<int>(1000))
#define TEMPO_STEP              (static_cast<int>(5))

static QList<SPad*> emptyList(void) {
    QList<SPad*> list;
    return list;
}

#ifndef Q_OS_MACOS
static struct itimerspec intervalToItimerspec(int intervalMS) {
    struct itimerspec itimer;

    itimer.it_interval.tv_sec = intervalMS / ONE_SECOND;
    itimer.it_interval.tv_nsec = (static_cast<long>(intervalMS % ONE_SECOND)) * 1000000L;
    itimer.it_value = itimer.it_interval;

    return itimer;
}
#endif

static void timerTick(CTimerParams *timerParams) {

    if(timerParams->timerValue < timerParams->nbTemps) {
        if(timerParams->timerValue % timerParams->nbDiv == 0) {
            CDrumKit::getInstance()->playNote(42);
        }
    }else {
        bool mute = false;
        QList<QByteArray> matrices = timerParams->drumWidget->getMatrices();

        timerParams->curMeasure+=(timerParams->curTemps+1 > timerParams->nbTemps ? 1 : 0);
        timerParams->emitTempsUpdate(((timerParams->curTemps - 1) / timerParams->nbDiv) + 1, timerParams->curTemps - 1);

        if(timerParams->nbMute != 0 && timerParams->nbMuteOver != 0) {
            int curMInBcl = timerParams->curMeasure % (timerParams->nbMuteOver + 1);

            if(curMInBcl > timerParams->nbMuteOver - timerParams->nbMute) {
                mute = true;
            }
        }

        if(!mute) {
            for(int i=0;i<matrices.length();i++) {
                int tps = timerParams->curTemps - 1;
                QByteArray map = matrices.at(i);

                if(map.at(tps) == '1' && !timerParams->pads->at(i)->mute) {
                    CDrumKit::getInstance()->playNote(static_cast<char>(timerParams->pads->at(i)->note));
                }
            }
        }

        timerParams->curTemps++;
        if(timerParams->curTemps > timerParams->nbTemps) {
            timerParams->curTemps = 1;
        }
    }

    timerParams->timerValue++;
}

#ifdef Q_OS_MACOS
static void timerHandler(void *context) {
    timerTick(static_cast<CTimerParams *>(context));
}
#else
static void timerHandler(union sigval sigval) {
    timerTick(static_cast<CTimerParams *>(sigval.sival_ptr));
}
#endif

void CTimerParams::emitTempsUpdate(int value, int temps) {
    emit(tempsUpdate(value, temps));
}

CMainWindow::CMainWindow(QWidget *parent) : QMainWindow(parent) {
    setupUi(this);

    pads = emptyList()  << new SPad(QString::fromUtf8("Bass Drum 2"), 35, QByteArray("1000000110000000"))
                        << new SPad(QString::fromUtf8("Bass Drum 1"), 36, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Side Stick/Rimshot"), 37, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Snare Drum 1"), 38, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Hand Clap"), 39, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Snare Drum 2"), 40, QByteArray("0000100000001000"))
                        << new SPad(QString::fromUtf8("Low Tom 2"), 41, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Closed Hi-hat"), 42, QByteArray("1010100010101000"))
                        << new SPad(QString::fromUtf8("Low Tom 1"), 43, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Pedal Hi-hat"), 44, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Mid Tom 2"), 45, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Open Hi-hat"), 46, QByteArray("0000001000000010"))
                        << new SPad(QString::fromUtf8("Mid Tom 1"), 47, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("High Tom 2"), 48, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Crash Cymbal 1"), 49, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("High Tom 1"), 50, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Ride Cymbal 1"), 51, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Splash Cymbal"), 55, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Crash Cymbal 2"), 57, QByteArray("0000000000000000"))
                        << new SPad(QString::fromUtf8("Ride Cymbal 2"), 59, QByteArray("0000000000000000"))
                        ;


    settings = new QSettings("clebail", "qtdrum");

    speechPlayer = new QMediaPlayer(this);
    speechOutput = new QAudioOutput(this);
    speechPlayer->setAudioOutput(speechOutput);

    spNbBeat->setMinimum(MIN_BEAT);
    spNbBeat->setMaximum(MAX_BEAT);
    spNbDiv->setMinimum(MIN_DIV);
    spNbDiv->setMaximum(MAX_DIV);


    cbMidiPort->addItems(CDrumKit::getInstance()->getMidiPorts());

    drumWidget->addPads(&pads);

    playing = false;
    applyTheme();
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &CMainWindow::applyTheme);
#endif
#ifdef Q_OS_MACOS
    posixTimer = nullptr;
#endif
    timerParams.drumWidget = drumWidget;

    realTimeTimer = new QTimer(this);
    realTimeTimer->setInterval(ONE_SECOND);
    connect(realTimeTimer, SIGNAL(timeout()), this, SLOT(onRealTimeTimer()));

    isOpenFileUnsaved = false;
    setOpenFileName("unamed.qdr", "unamed.qdr");

    CDrumKit::getInstance()->init(cbMidiPort->currentIndex());

    connect(&timerParams, SIGNAL(tempsUpdate(int, int)), this, SLOT(onTempsUpdate(int, int)));

    actMute = new QAction("Mute", this);
    connect(actMute, SIGNAL(triggered()), this, SLOT(onMute()));
    popupMenu = new QMenu(drumWidget);
    popupMenu->addAction(actMute);
    currentPad2Mute = nullptr;

    micHolding = false;
    optionsOpen = false;
    noteDetector = new CNoteDetector(this);
    connect(noteDetector, &CNoteDetector::noteDetected, this, &CMainWindow::onMicNoteDetected);
    connect(noteDetector, &CNoteDetector::error, this, &CMainWindow::onMicError);
    updateMicStartLabel();
    cbMicStart->setChecked(settings->value("micStartEnabled", false).toBool());

    posixTimerRunning = false;
    isBandUsed = false;
    initBand();

    qApp->installEventFilter(this);
}

CMainWindow::~CMainWindow() {
    noteDetector->stop();
    settings->sync();

    for(int i=0;i<pads.length();i++) {
        delete pads.takeLast();
    }

    delete settings;
}

bool CMainWindow::eventFilter(QObject *object, QEvent *event) {
    int keyPlayStop = settings->value("playStopButton", Qt::Key_B).toInt();
    int keyUpTempo = settings->value("upTempoButton", Qt::Key_Plus).toInt();
    int keyDownTempo = settings->value("downTempoButton", Qt::Key_Minus).toInt();
    int keyReset = settings->value("resetButton", Qt::Key_0).toInt();

    // Pas de raccourcis globaux quand un dialogue est ouvert (ex : saisie d'une touche dans Options).
    if(event->type() == QEvent::KeyPress && QApplication::activeModalWidget() == nullptr) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        QWidget *editor = qobject_cast<QPlainTextEdit *>(QApplication::focusWidget());

        // Dans la grille d'accords, "Bb7" ne doit pas lancer la lecture
        if(editor != nullptr) {
            if(keyEvent->key() == Qt::Key_Escape) {
                editor->clearFocus();
                return true;
            }

            return QObject::eventFilter(object, event);
        }

        if(keyEvent->key() == keyPlayStop) {
            on_pbPlayPause_clicked();

            return true;
        }

        if(keyEvent->key() == keyUpTempo) {
            if(spTempo->value() <= spTempo->maximum() - TEMPO_STEP) {
                spTempo->setValue(spTempo->value() + TEMPO_STEP);
                return true;
            }
        }

        if(keyEvent->key() == keyDownTempo) {
            if(spTempo->value() > TEMPO_STEP) {
                spTempo->setValue(spTempo->value() - TEMPO_STEP);
                return true;
            }
        }

        if(keyEvent->key() == keyReset) {
            if(playing) {
                pause();
                play();
                return true;
            }
        }
    }

    return QObject::eventFilter(object, event);
}

void CMainWindow::on_pbPlayPause_clicked(bool) {
    playing = !playing;

    if(playing) {
        play();
    }else {
        pause();
    }
}

void CMainWindow::on_cbMidiPort_currentIndexChanged(int value) {
    CDrumKit::getInstance()->init(value);
}

void CMainWindow::onRealTimeTimer(void) {
    int sec, min;
    QString language = settings->value("speechLanguage", "fr").toString();

    realTime++;

    sec = realTime % 60;
    min = realTime / 60;

    if(sec == 0 && min != 0 && min <= 20 && cbSoundEMinute->isChecked()) {
        speechPlayer->setSource(QUrl(QString("qrc:/qtdrum/resources/sounds/%1/%2.ogg").arg(language).arg(min)));
        speechPlayer->play();
    }

    taTimer->setValues(min, sec);
}

void CMainWindow::on_actNewFile_triggered(bool) {
    if(!isOpenFileUnsaved || QMessageBox::question(this, tr("Confirmation"), tr("Current file not save, create new ?"), QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
        isOpenFileUnsaved = false;
        setOpenFileName("unamed.qdr", "unamed.qdr");

        drumWidget->clear();
        {
            QSignalBlocker blocker(bandPanel);
            bandPanel->reset();
        }
        isBandUsed = false;

        for(int i=0;i<pads.length();i++) {
           pads.at(i)->mute = false;
        }
    }
}

void CMainWindow::on_actOpenFile_triggered(bool) {
    if(!isOpenFileUnsaved || QMessageBox::question(this, tr("Confirmation"), tr("Current file not save, open other ?"), QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
        QString fileName = QFileDialog::getOpenFileName(this, tr("Open qtdrum file"), QString(), tr("qtdum file (*.qdr)"));

        if(!fileName.isEmpty()) {
            QFile file(fileName);

            if(file.open(QIODevice::ReadOnly)) {
                QTextStream stream(&file);
                QString fileContent;

                fileContent = stream.readAll();

                if(loadFile(fileContent)) {
                    QFileInfo fileInfo(file);

                    isOpenFileUnsaved = false;
                    setOpenFileName(fileInfo.fileName(), fileName);
                }

                 file.close();

                 for(int i=0;i<pads.length();i++) {
                    pads.at(i)->mute = false;
                 }
            }else {
                QMessageBox::critical(this, tr("Error"), tr("Unable to load file"));
                return;
            }
        }
    }
}

void CMainWindow::on_actSave_triggered(bool) {
    if(saveFile(fullOpenFileName)) {
        isOpenFileUnsaved = false;
    }
}

void CMainWindow::on_actSaveAs_triggered(bool) {
    QString fileName = QFileDialog::getSaveFileName(this, tr("Open qtdrum file"), fullOpenFileName, tr("qtdum file (*.qdr)"), nullptr, QFileDialog::DontConfirmOverwrite);

    if(!fileName.isEmpty()) {
        QFileInfo fileInfo(fileName);

        if(fileInfo.completeSuffix().isEmpty()) {
            fileName += ".qdr";
            fileInfo = QFileInfo(fileName);
        }

        if(saveFile(fileName)) {
            isOpenFileUnsaved = false;
            setOpenFileName(fileInfo.fileName(), fileName);
        }
    }
}

void CMainWindow::on_actQuit_triggered(bool) {
    pause();
    this->close();
}

void CMainWindow::on_actOptions_triggered(bool) {
    COptionsDialog *optionsDialog = new COptionsDialog(this);

    optionsDialog->setPlayStopButton(settings->value("playStopButton", Qt::Key_B).toInt());
    optionsDialog->setSpeechLanguage(settings->value("speechLanguage", "fr").toString());
    optionsDialog->setUpTempoButton(settings->value("upTempoButton", Qt::Key_Plus).toInt());
    optionsDialog->setDownTempoButton(settings->value("downTempoButton", Qt::Key_Minus).toInt());
    optionsDialog->setResetButton(settings->value("resetButton", Qt::Key_0).toInt());
    optionsDialog->setMicDevice(settings->value("micInputDevice").toByteArray());
    optionsDialog->setMicNote(settings->value("micNote", 4).toInt());
    optionsDialog->setMicOctave(settings->value("micOctave", -1).toInt());
    optionsDialog->setMicThreshold(settings->value("micThreshold", -40).toInt());
    optionsDialog->setMicHold(settings->value("micHold", 80).toInt());

    // Le dialogue a sa propre écoute (aperçu) : on libère le micro pendant ce temps.
    optionsOpen = true;
    updateMicListening();
    optionsDialog->setMicStartEnabled(cbMicStart->isChecked());

    if(optionsDialog->exec() == QDialog::Accepted) {
        settings->setValue("playStopButton", optionsDialog->getPlayStopButton());
        settings->setValue("speechLanguage", optionsDialog->getSpeechLanguage());
        settings->setValue("upTempoButton", optionsDialog->getUpTempoButton());
        settings->setValue("downTempoButton", optionsDialog->getDownTempoButton());
        settings->setValue("resetButton", optionsDialog->getResetButton());
        settings->setValue("micInputDevice", optionsDialog->getMicDevice());
        settings->setValue("micNote", optionsDialog->getMicNote());
        settings->setValue("micOctave", optionsDialog->getMicOctave());
        settings->setValue("micThreshold", optionsDialog->getMicThreshold());
        settings->setValue("micHold", optionsDialog->getMicHold());
        updateMicStartLabel();
        cbMicStart->setChecked(optionsDialog->getMicStartEnabled());
    }

    delete optionsDialog;

    optionsOpen = false;
    updateMicListening();
}

void CMainWindow::on_drumWidget_edit(const SPad&, const QByteArray&, int) {
    isOpenFileUnsaved = true;
}

void CMainWindow::on_spTempo_valueChanged(int value) {
    // isOpenFileUnsaved = true;
    if(bandPlayer->isRunning()) {
        bandPlayer->setTempo(value);
    }else if(playing) {
        setPOSIXTimerTime(ONE_MINUTE / value / timerParams.nbDiv);
    }
}

void CMainWindow::on_spNbBeat_valueChanged(int value) {
    drumWidget->setNbBeat(value);
    isOpenFileUnsaved = true;
}

void CMainWindow::on_spNbDiv_valueChanged(int value) {
    drumWidget->setNbDivPerBeat(value);
    isOpenFileUnsaved = true;
}

void CMainWindow::onTempsUpdate(int value, int temps) {
    ssTemps->setValue(value);
    drumWidget->setCurTemps(temps);
}

void CMainWindow::on_drumWidget_mute(SPad *pad, const QPoint &mnuPos) {
    currentPad2Mute = pad;
    popupMenu->exec(mnuPos);
}

void CMainWindow::onMute(void) {
    if(currentPad2Mute != nullptr) {
        currentPad2Mute->mute = !currentPad2Mute->mute;
        drumWidget->repaint();
        currentPad2Mute = nullptr;
    }
}

void CMainWindow::closeEvent(QCloseEvent *event) {
    if(!isOpenFileUnsaved || QMessageBox::question(this, tr("Confirmation"), tr("Current file not save, quit ?"), QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
        event->accept();
    }else {
        event->ignore();
    }
}

void CMainWindow::setOpenFileName(QString openFileName, QString fullOpenFileName) {
    this->openFileName = openFileName;
    this->fullOpenFileName = fullOpenFileName;

    actSave->setText(tr("&Save")+" "+openFileName);
}

QString CMainWindow::createFileContent(void) {
    QString fileContent = "";
    QList<QByteArray> matrice = drumWidget->getMatrices();

    fileContent += "Params: "+QString::number(spTempo->value())+","+QString::number(spNbBeat->value())+","+QString::number(spNbDiv->value())+"\n";
    for(int i=0;i<pads.size();i++) {
        fileContent += QString::number(pads[i]->note)+": "+QString(matrice[i])+"\n";
    }

    if(isBandUsed || isBandMode()) {
        fileContent += bandPanel->toFile(isBandMode());
    }

    return fileContent;
}

bool CMainWindow::loadFile(QString fileContent) {
    int tempo, nbBeat, nbDiv;

    if(fileContent.indexOf("Params: ") == 0) {
        int paramsSize = QString("Params: ").size();
        int i = fileContent.indexOf("\n") +1;
        QList<SPad> newPads;
        QList<QStringList> bandLines;

        QStringList params = fileContent.mid(paramsSize, i - paramsSize - 1).split(",");

        tempo = params[0].toInt();
        nbBeat = params[1].toInt();
        nbDiv = params[2].toInt();

        while(i<fileContent.size()) {
            int posCR = fileContent.indexOf("\n", i);
            QString line = (posCR == -1 ? fileContent.mid(i) : fileContent.mid(i, posCR-i));
            QStringList elts = line.split(": ");

            if(elts.size() == 2 && (elts[0] == "Band" || elts[0] == "Chords")) {
                bandLines.append(elts);
            }else if(elts.size() == 2) {
                newPads.append(SPad("", static_cast<unsigned char>(elts[0].toInt()), elts[1].toLatin1()));
            }else {
                return false;
            }

            i = (posCR == -1 ? fileContent.size() : posCR + 1);
        }

        drumWidget->clear();
        spTempo->setValue(tempo);
        spNbBeat->setValue(nbBeat);
        spNbDiv->setValue(nbDiv);

        drumWidget->setNbBeat(nbBeat);
        drumWidget->setNbDivPerBeat(nbDiv);

        for(i=0;i<newPads.size();i++) {
            drumWidget->setMatriceRow(newPads[i].note, newPads[i].map);
        }

        bandPanel->reset();
        for(const QStringList& line : bandLines) {
            bandPanel->loadFileLine(line[0], line[1]);
        }
        isBandUsed = !bandLines.isEmpty();
        if(isBandUsed && bandPanel->isActiveInFile()) {
            tabWidget->setCurrentWidget(bandPanel);
        }else {
            tabWidget->setCurrentWidget(tabDrums);
        }

        drumWidget->repaint();

        return true;
    }

    return false;
}

bool CMainWindow::saveFile(QString fileName) {
    QFile file(fileName);

    if(file.open(QIODevice::WriteOnly)) {
        QTextStream stream(&file);

        stream << createFileContent();

        file.close();

        return true;
    }

    QMessageBox::critical(this, tr("Error"), tr("Unable to save file"));

    return false;
}

QFont CMainWindow::getFont(QString resourceName) {
    int id = QFontDatabase::addApplicationFont(resourceName);
    QString family = QFontDatabase::applicationFontFamilies(id).at(0);

    return QFont(family);
}

#ifdef Q_OS_MACOS
// macOS n'a pas les timers POSIX (timer_create) : on utilise un timer GCD strict.
bool CMainWindow::startPOSIXTimer(int intervalMS) {
    dispatch_queue_t queue = dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0);

    posixTimer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, DISPATCH_TIMER_STRICT, queue);
    if(posixTimer == nullptr) {
        return false;
    }

    dispatch_set_context(posixTimer, static_cast<void *>(&timerParams));
    dispatch_source_set_event_handler_f(posixTimer, timerHandler);
    setPOSIXTimerTime(intervalMS);
    dispatch_resume(posixTimer);

    return true;
}

void CMainWindow::stopPOSIXTimer(void) {
    if(posixTimer != nullptr) {
        dispatch_source_cancel(posixTimer);
        dispatch_release(posixTimer);
        posixTimer = nullptr;
    }
}

bool CMainWindow::setPOSIXTimerTime(int intervalMS) {
    if(posixTimer == nullptr) {
        return false;
    }

    uint64_t interval = static_cast<uint64_t>(intervalMS) * NSEC_PER_MSEC;

    dispatch_source_set_timer(posixTimer, dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(interval)), interval, 0);

    return true;
}
#else
bool CMainWindow::startPOSIXTimer(int intervalMS) {
    struct itimerspec itimer = intervalToItimerspec(intervalMS);
    struct sigevent sigev;

    memset (&sigev, 0, sizeof (struct sigevent));
    sigev.sigev_value.sival_ptr = static_cast<void *>(&timerParams);
    sigev.sigev_notify = SIGEV_THREAD;
    sigev.sigev_notify_attributes = nullptr;
    sigev.sigev_notify_function = timerHandler;

    if(timer_create (CLOCK_REALTIME, &sigev, &posixTimer) == 0) {
        if(timer_settime (posixTimer, 0, &itimer, nullptr) == 0) {
            posixTimerRunning = true;
            return true;
        }
    }

    return false;
}

void CMainWindow::stopPOSIXTimer(void) {
    if(posixTimerRunning) {
        timer_delete(posixTimer);
        posixTimerRunning = false;
    }
}

bool CMainWindow::setPOSIXTimerTime(int intervalMS) {
    struct itimerspec itimer = intervalToItimerspec(intervalMS);

    if(timer_settime (posixTimer, 0, &itimer, nullptr) == 0) {
        return true;
    }

    return false;
}
#endif

void CMainWindow::applyTheme(void) {
    bool dark = CTheme::isDark();

    // En clair on garde le gris d'origine ; en sombre on laisse la couleur native de macOS.
    setStyleSheet(dark ? QString() : QString("QMainWindow { background-color: #efefef; }"));

    ssTemps->setSegmentColor(dark ? QColor(0xb0, 0x86, 0xdb) : QColor(0x93, 0x65, 0xb8));
    taTimer->setSegmentColor(dark ? QColor(0x2e, 0xcc, 0xc2) : QColor(0x1f, 0xb5, 0xac));
    taTimer->update();

    updatePlayIcon(playing);
}

void CMainWindow::updatePlayIcon(bool running) {
    QString path = running ? ":/qtdrum/resources/images/stop.png" : ":/qtdrum/resources/images/play.png";

    pbPlayPause->setIcon(CTheme::tintedIcon(path, CTheme::isDark() ? QColor(0xe5, 0xe5, 0xe7) : QColor(Qt::black)));
}

void CMainWindow::enableControls(bool enable) {
    cbMidiPort->setEnabled(enable);
    // spTempo->setEnabled(enable);
    spNbBeat->setEnabled(enable);
    spNbDiv->setEnabled(enable);
    spMute->setEnabled(enable);
    spMuteOver->setEnabled(enable);
    actOptions->setEnabled(enable);
    bandPanel->setEditable(enable);
    tabWidget->tabBar()->setEnabled(enable);
}

void CMainWindow::pause(void) {
    realTimeTimer->stop();

    ssTemps->setValue(0);
    taTimer->setValues(0, 0);

    enableControls(true);

    updatePlayIcon(false);

    stopPOSIXTimer();
    bandPlayer->stop();
    bandPanel->clearPosition();

    drumWidget->setCurTemps(-1);

    updateMicListening();
}

void CMainWindow::initBand(void) {
    bandPlayer = new CBandPlayer(this);

    connect(bandPanel, SIGNAL(edited()), this, SLOT(onBandEdited()));
    connect(bandPanel, SIGNAL(styleTempo(int)), this, SLOT(onBandStyleTempo(int)));
    connect(bandPanel, SIGNAL(volumeChanged(int, int)), this, SLOT(onBandVolume(int, int)));
    connect(bandPanel, SIGNAL(muteChanged(int, bool)), this, SLOT(onBandMute(int, bool)));
    connect(bandPlayer, SIGNAL(beat(int, int, int)), this, SLOT(onBandBeat(int, int, int)));
    connect(bandPlayer, SIGNAL(finished(int)), this, SLOT(onBandFinished(int)));
}

// Chaque onglet a son mode : la boîte à rythmes, ou le groupe complet
bool CMainWindow::isBandMode(void) const {
    return tabWidget->currentWidget() == bandPanel;
}

bool CMainWindow::playBand(void) {
    CChordGrid grid = bandPanel->getGrid();

    if(grid.bars.isEmpty() || !grid.errors.isEmpty()) {
        QMessageBox::warning(this, tr("Accompaniment"), grid.errors.isEmpty() ? tr("The chord grid is empty") : grid.errors.join("\n"));
        return false;
    }

    CBandGenerator generator(bandPanel->getStyle(), QRandomGenerator::global()->generate());

    for(int i=0;i<bpCount;i++) {
        bandPlayer->setVolume(static_cast<EBandPart>(i), bandPanel->getVolume(static_cast<EBandPart>(i)));
        bandPlayer->setMute(static_cast<EBandPart>(i), bandPanel->isMuted(static_cast<EBandPart>(i)));
    }
    bandPlayer->start(generator.generate(grid, bandPanel->getNbChorus(), spTempo->value()), spTempo->value());

    return true;
}

void CMainWindow::on_tabWidget_currentChanged(int) {
    // La mesure et la coupe ne concernent que la batterie seule
    widget->setVisible(!isBandMode());
    widget_3->setVisible(!isBandMode());
}

void CMainWindow::onBandEdited(void) {
    isBandUsed = true;
    isOpenFileUnsaved = true;
}

void CMainWindow::onBandStyleTempo(int tempo) {
    spTempo->setValue(tempo);
}

void CMainWindow::onBandVolume(int part, int volume) {
    bandPlayer->setVolume(static_cast<EBandPart>(part), volume);
}

void CMainWindow::onBandMute(int part, bool mute) {
    bandPlayer->setMute(static_cast<EBandPart>(part), mute);
}

void CMainWindow::onBandBeat(int playedBar, int gridBar, int beat) {
    // Un temps encore en file d'attente peut arriver après l'arrêt
    if(bandPlayer->isRunning()) {
        ssTemps->setValue(beat + 1);
        bandPanel->setPosition(playedBar, gridBar, beat);
    }
}

void CMainWindow::onBandFinished(int session) {
    if(playing && bandPlayer->isRunning() && session == bandPlayer->getSession()) {
        on_pbPlayPause_clicked();
    }
}

void CMainWindow::play(void) {
    if(isBandMode()) {
        if(!playBand()) {
            playing = false;
            return;
        }

        realTime = 0;
        enableControls(false);
        updatePlayIcon(true);
        updateMicListening();
        realTimeTimer->start();

        return;
    }

    timerParams.curTemps = 1;
    timerParams.curMeasure = 1;
    timerParams.nbMute = spMute->value();
    timerParams.nbMuteOver = spMuteOver->value();
    timerParams.timerValue = 0;
    realTime = 0;
    timerParams.nbBeat = spNbBeat->value();
    timerParams.nbDiv = spNbDiv->value();
    timerParams.nbTemps = timerParams.nbBeat * timerParams.nbDiv;
    timerParams.pads = &pads;

    enableControls(false);

    updatePlayIcon(true);

    updateMicListening();

    startPOSIXTimer(ONE_MINUTE / spTempo->value() / timerParams.nbDiv);

    realTimeTimer->start();
}

void CMainWindow::on_cbMicStart_toggled(bool checked) {
    settings->setValue("micStartEnabled", checked);
    updateMicListening();
}

void CMainWindow::updateMicListening(void) {
    micHolding = false;

    // On n'écoute qu'à l'arrêt : une fois lancé, la batterie ne doit pas se redéclencher.
    if(cbMicStart->isChecked() && !playing && !optionsOpen) {
        if(!noteDetector->isRunning()) {
            noteDetector->setThreshold(settings->value("micThreshold", -40).toInt());
            noteDetector->start(settings->value("micInputDevice").toByteArray());
        }
    }else {
        noteDetector->stop();
    }
}

void CMainWindow::updateMicStartLabel(void) {
    int note = settings->value("micNote", 4).toInt();
    int octave = settings->value("micOctave", -1).toInt();
    QString noteName = (octave == -1 ? CNoteDetector::pitchClassName(note) : CNoteDetector::noteName((octave + 1) * 12 + note));

    cbMicStart->setText(tr("Mic start (%1)").arg(noteName));
    cbMicStart->setToolTip(tr("Start playing when %1 is heard on the microphone").arg(noteName));
}

void CMainWindow::onMicNoteDetected(int midiNote, double) {
    int note = settings->value("micNote", 4).toInt();
    int octave = settings->value("micOctave", -1).toInt();
    bool match = midiNote >= 0 && midiNote % 12 == note && (octave == -1 || midiNote / 12 - 1 == octave);

    if(playing || !match) {
        micHolding = false;
        return;
    }

    // La note doit être tenue un minimum de temps pour éviter les faux départs.
    if(!micHolding) {
        micHolding = true;
        micHoldTimer.start();
    }else if(micHoldTimer.elapsed() >= settings->value("micHold", 80).toInt()) {
        micHolding = false;
        on_pbPlayPause_clicked();
    }
}

void CMainWindow::onMicError(const QString &message) {
    cbMicStart->setChecked(false);
    QMessageBox::warning(this, tr("Microphone"), message);
}
