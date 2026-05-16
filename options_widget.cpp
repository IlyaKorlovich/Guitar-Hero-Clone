#include "options_widget.h"
#include "main_window.h"
#include "game_widget.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QDataStream>
#include <QtMath>

// ─── Button styles ────────────────────────────────────────────────────────────
static const char *BTN_PRIMARY =
    "QPushButton{"
    " background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #FF7A45,stop:1 #C84010);"
    " color:white; border:none; border-radius:12px;"
    " font-size:14px; font-weight:bold; padding:0 18px;}"
    "QPushButton:hover{"
    " background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #FF8E5A,stop:1 #D85525);}"
    "QPushButton:pressed{ background:#AA3508; }";

static const char *BTN_GHOST =
    "QPushButton{"
    " background:rgba(255,255,255,0.05); color:rgba(200,195,230,0.85);"
    " border:1px solid rgba(255,255,255,0.10); border-radius:12px;"
    " font-size:14px; font-weight:bold; padding:0 18px;}"
    "QPushButton:hover{"
    " background:rgba(255,255,255,0.11); color:white;"
    " border:1px solid rgba(255,160,50,0.40);}"
    "QPushButton:pressed{ background:rgba(0,0,0,0.20); }";

static const char *BTN_DANGER =
    "QPushButton{"
    " background:rgba(255,255,255,0.04); color:rgba(255,110,110,0.80);"
    " border:1px solid rgba(200,50,50,0.30); border-radius:12px;"
    " font-size:13px; font-weight:bold; letter-spacing:1px; padding:0 16px;}"
    "QPushButton:hover{"
    " background:rgba(180,20,20,0.25); color:#FF8888;"
    " border:1px solid rgba(255,80,80,0.50);}";

// ─── Constructor ──────────────────────────────────────────────────────────────
OptionsWidget::OptionsWidget(MainWindow *mainWindow, QWidget *parent)
    : QWidget(parent)
    , mainWindow_(mainWindow)
    , removeBgBtn_(nullptr)
    , perspectiveCheck_(nullptr)
    , previewPlayer_(new QMediaPlayer(this))
    , previewOutput_(new QAudioOutput(this))
{
    previewPlayer_->setAudioOutput(previewOutput_);

    bgPixmap_ = QPixmap(":/images/background.png");
    setupUI();
    loadCurrentSettings();
}

// ── Background control ────────────────────────────────────────────────────────
void OptionsWidget::setBackgroundPixmap(const QPixmap &px)
{
    customBgPixmap_   = px;
    customBackground_ = true;
    update();
}

void OptionsWidget::resetDefaultBackground()
{
    customBgPixmap_   = QPixmap();
    customBackground_ = false;
    update();
}

// ─── paintEvent ───────────────────────────────────────────────────────────────
void OptionsWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // Dark base
    QLinearGradient base(0, 0, 0, height());
    base.setColorAt(0.0, QColor( 7,  4, 20));
    base.setColorAt(0.5, QColor(11,  7, 28));
    base.setColorAt(1.0, QColor( 5,  2, 14));
    p.fillRect(rect(), base);

    // GH characters — subtle background texture
    if (customBackground_ && !customBgPixmap_.isNull()) {
        QPixmap sc = customBgPixmap_.scaled(
            size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.setOpacity(0.75);
        p.drawPixmap((width() - sc.width()) / 2,
                     (height() - sc.height()) / 2, sc);
        p.setOpacity(1.0);
    } else if (!bgPixmap_.isNull()) {
        QPixmap sc = bgPixmap_.scaled(
            QSize(99999, height()), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        p.setOpacity(0.13);
        p.drawPixmap((width() - sc.width()) / 2, (height() - sc.height()) / 2, sc);
        p.setOpacity(1.0);
    }

    // Dark overlay
    p.fillRect(rect(), QColor(0, 0, 10, 140));

    // Edge vignette
    QRadialGradient vig(width() / 2.0, height() / 2.0, qMax(width(), height()) * 0.72);
    vig.setColorAt(0.50, Qt::transparent);
    vig.setColorAt(1.0,  QColor(0, 0, 0, 200));
    p.fillRect(rect(), vig);
}

// ─── Helpers ─────────────────────────────────────────────────────────────────

// Thin gradient separator between sections
static QWidget* makeSep(QWidget *parent)
{
    QWidget *w = new QWidget(parent);
    w->setFixedHeight(1);
    w->setStyleSheet(
        "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        " stop:0   transparent,"
        " stop:0.1 rgba(255,107,53,0.18),"
        " stop:0.5 rgba(255,107,53,0.32),"
        " stop:0.9 rgba(255,107,53,0.18),"
        " stop:1   transparent);");
    return w;
}

// Coloured uppercase section label
static QLabel* secLabel(const QString &icon, const QString &text,
                         const QString &color, QWidget *parent)
{
    QLabel *l = new QLabel(icon + "  " + text, parent);
    l->setStyleSheet(QString(
        "QLabel{ color:%1; font-size:10px; font-weight:bold;"
        " letter-spacing:3px; background:transparent; }").arg(color));
    return l;
}

// ─── setupUI ─────────────────────────────────────────────────────────────────
void OptionsWidget::setupUI()
{
    setStyleSheet("background:transparent;");

    // Shared widget styles
    const QString INPUT =
        "QLineEdit{"
        " background:rgba(255,255,255,0.06); color:#E0DCF8;"
        " border:1px solid rgba(255,255,255,0.10); border-radius:11px;"
        " padding:10px 14px; font-size:14px;}"
        "QLineEdit:focus{"
        " border:1px solid rgba(255,107,53,0.65); color:white;"
        " background:rgba(255,255,255,0.09);}";

        const QString SLIDER =
        "QSlider::groove:horizontal{"
        " height:6px; background:rgba(255,255,255,0.12); border-radius:3px;"
        "}"
        "QSlider::sub-page:horizontal{"
        " background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        "   stop:0 #FF6B35, stop:1 #FFB347);"
        " border-radius:3px;"
        "}"
        "QSlider::handle:horizontal{"
        " width:22px; height:22px; background:qradialgradient(cx:0.4,cy:0.4,radius:0.6,"
        "   stop:0 #FFFFFF, stop:0.4 #FFD700, stop:1 #FF8C00);"
        " border-radius:11px; margin:-8px 0;"
        " border:1px solid rgba(255,215,0,0.80);"
        "}"
        "QSlider::handle:horizontal:hover{"
        " background:qradialgradient(cx:0.4,cy:0.4,radius:0.6,"
        "   stop:0 #FFFFFF, stop:0.3 #FFEA80, stop:1 #FFA500);"
        " border:1px solid #FFD700;"
        "}"
        "QSlider::handle:horizontal:pressed{"
        " background:qradialgradient(cx:0.4,cy:0.4,radius:0.6,"
        "   stop:0 #FFE0A0, stop:0.5 #FFB347, stop:1 #E06500);"
        " border:1px solid #FFB347;"
        "}";

    const QString KEY_EDIT =
        "QKeySequenceEdit{"
        " background:rgba(255,255,255,0.06); color:#E0DCF8;"
        " border:1px solid rgba(255,255,255,0.10); border-radius:9px;"
        " padding:5px 10px; font-size:13px; font-weight:bold;}"
        "QKeySequenceEdit:focus{"
        " border:1px solid rgba(255,107,53,0.65);"
        " background:rgba(255,255,255,0.09);}";

    // ── Root ──────────────────────────────────────────────────────────────────
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(60, 36, 60, 30);
    root->setSpacing(0);

    // ── Title ─────────────────────────────────────────────────────────────────
    QLabel *title = new QLabel("OPTIONS", this);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet(
        "QLabel{ color:#FFD700; font-size:30px; font-weight:900;"
        " letter-spacing:8px; background:transparent;}");
    root->addWidget(title);
    root->addSpacing(8);

    // Gold title underline
    QWidget *titleLine = new QWidget(this);
    titleLine->setFixedHeight(2);
    titleLine->setStyleSheet(
        "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        " stop:0 transparent, stop:0.15 rgba(255,150,30,200),"
        " stop:0.50 rgba(255,215,0,255),"
        " stop:0.85 rgba(255,150,30,200), stop:1 transparent);");
    root->addWidget(titleLine);
    root->addSpacing(20);

    // ── Scroll area ───────────────────────────────────────────────────────────
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(
        "QScrollArea{ background:transparent; border:none; }"
        "QScrollBar:vertical{ background:transparent; width:6px; }"
        "QScrollBar::handle:vertical{"
        " background:rgba(255,107,53,0.35); border-radius:3px; min-height:20px;}"
        "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{ height:0; }");
    scroll->viewport()->setAutoFillBackground(false);
    scroll->viewport()->setStyleSheet("background:transparent;");

    QWidget *content = new QWidget();
    content->setAutoFillBackground(false);
    content->setStyleSheet("background:transparent;");
    QVBoxLayout *cl = new QVBoxLayout(content);
    cl->setContentsMargins(0, 0, 8, 0);
    cl->setSpacing(0);

    // ══════════════════════════════════════════════════════════════════════════
    // SECTION: PLAYER NAME
    // ══════════════════════════════════════════════════════════════════════════
    cl->addWidget(secLabel("\u25c8", "PLAYER NAME", "#FF8C35", content));
    cl->addSpacing(10);

    nameEdit_ = new QLineEdit(content);
    nameEdit_->setPlaceholderText("Enter your name...");
    nameEdit_->setFixedHeight(44);
    nameEdit_->setStyleSheet(INPUT);
    connect(nameEdit_, &QLineEdit::textChanged, this, &OptionsWidget::onNameChanged);
    cl->addWidget(nameEdit_);
    cl->addSpacing(22);
    cl->addWidget(makeSep(content));
    cl->addSpacing(22);

    // ════════════════════════════════════════════════════════════════════════════
    // SECTION: VOLUME
    // ════════════════════════════════════════════════════════════════════════════
    {
        QHBoxLayout *volHdr = new QHBoxLayout();
        volHdr->addWidget(secLabel("\u266b", "VOLUME", "#60A0FF", content));
        volHdr->addStretch();
        volumeLabel_ = new QLabel("80%", content);
        volumeLabel_->setStyleSheet(
            "QLabel{ color:#FFD700; font-size:15px; font-weight:bold;"
            " background:transparent; }");
        volHdr->addWidget(volumeLabel_);
        cl->addLayout(volHdr);
        cl->addSpacing(10);
    }

    volumeSlider_ = new QSlider(Qt::Horizontal, content);
    volumeSlider_->setRange(0, 100);
    volumeSlider_->setFixedHeight(28);
    volumeSlider_->setStyleSheet(SLIDER);
    connect(volumeSlider_, &QSlider::valueChanged, this, &OptionsWidget::onVolumeChanged);
    connect(volumeSlider_, &QSlider::sliderReleased, this, &OptionsWidget::onVolumePreview);

    {
        QHBoxLayout *slRow = new QHBoxLayout();
        slRow->setSpacing(10);
        auto ico = [&](const QString &s, const QString &col) -> QLabel* {
            QLabel *l = new QLabel(s, content);
            l->setStyleSheet(QString(
                "QLabel{color:%1;font-size:15px;background:transparent;}").arg(col));
            return l;
        };
        slRow->addWidget(ico("\u266a", "rgba(150,145,195,0.65)"));
        slRow->addWidget(volumeSlider_, 1);
        slRow->addWidget(ico("\u266b", "rgba(255,140,50,0.85)"));
        cl->addLayout(slRow);
    }
    cl->addSpacing(22);
    cl->addWidget(makeSep(content));
    cl->addSpacing(22);

    // ══════════════════════════════════════════════════════════════════════════
    // SECTION: BACKGROUND IMAGE
    // ══════════════════════════════════════════════════════════════════════════
    cl->addWidget(secLabel("\u25ce", "BACKGROUND IMAGE", "#A060FF", content));
    cl->addSpacing(10);

    backgroundLabel_ = new QLabel("Default (built-in artwork)", content);
    backgroundLabel_->setStyleSheet(
        "QLabel{ color:rgba(160,150,200,0.60); font-size:13px; background:transparent; }");
    cl->addWidget(backgroundLabel_);
    cl->addSpacing(10);

    {
        QHBoxLayout *bgRow = new QHBoxLayout();
        bgRow->setSpacing(10);

        QPushButton *chooseBtn = new QPushButton("Choose Image…", content);
        chooseBtn->setFixedHeight(40);
        chooseBtn->setCursor(Qt::PointingHandCursor);
        chooseBtn->setStyleSheet(BTN_GHOST);
        connect(chooseBtn, &QPushButton::clicked, this, &OptionsWidget::onChangeBackground);

        removeBgBtn_ = new QPushButton("Use Default", content);
        removeBgBtn_->setFixedHeight(40);
        removeBgBtn_->setEnabled(false);
        removeBgBtn_->setCursor(Qt::PointingHandCursor);
        removeBgBtn_->setStyleSheet(
            "QPushButton{"
            " background:transparent; color:rgba(150,120,220,0.40);"
            " border:1px solid rgba(130,100,200,0.18); border-radius:12px;"
            " font-size:14px; font-weight:bold; padding:0 16px;}"
            "QPushButton:enabled{ color:rgba(180,140,255,0.85);"
            " border:1px solid rgba(160,110,250,0.38);}"
            "QPushButton:enabled:hover{ background:rgba(100,50,200,0.18);"
            " color:white; border:1px solid rgba(200,160,255,0.55);}");
        connect(removeBgBtn_, &QPushButton::clicked, this, &OptionsWidget::onRemoveBackground);

        bgRow->addWidget(chooseBtn, 3);
        bgRow->addWidget(removeBgBtn_, 2);
        bgRow->addStretch();
        cl->addLayout(bgRow);
    }
    cl->addSpacing(22);
    cl->addWidget(makeSep(content));
    cl->addSpacing(22);

    // ══════════════════════════════════════════════════════════════════════════
    // SECTION: KEY MAPPINGS
    // ══════════════════════════════════════════════════════════════════════════
    cl->addWidget(secLabel("\u2b21", "KEY MAPPINGS", "#50E0A0", content));
    cl->addSpacing(6);

    {
        QLabel *hint = new QLabel(
            "Press the assigned key when a note reaches the glowing circle.", content);
        hint->setWordWrap(true);
        hint->setStyleSheet(
            "QLabel{ color:rgba(160,150,200,0.55); font-size:12px; background:transparent; }");
        cl->addWidget(hint);
        cl->addSpacing(14);

        struct Lane { QString name; QString color; };
        const QVector<Lane> lanes = {
            {"LANE 1","#FF5050"}, {"LANE 2","#50DD50"},
            {"LANE 3","#6090FF"}, {"LANE 4","#FFD700"}, {"LANE 5","#DD50FF"}
        };

        // 3 + 2 grid
        QGridLayout *grid = new QGridLayout();
        grid->setHorizontalSpacing(20);
        grid->setVerticalSpacing(10);

        for (int i = 0; i < 5; ++i) {
            QLabel *dot = new QLabel("\u25cf", content);
            dot->setFixedWidth(16);
            dot->setAlignment(Qt::AlignCenter);
            dot->setStyleSheet(QString(
                "QLabel{ color:%1; font-size:17px; background:transparent; }")
                .arg(lanes[i].color));

            QLabel *lbl = new QLabel(lanes[i].name, content);
            lbl->setStyleSheet(QString(
                "QLabel{ color:%1; font-size:11px; font-weight:bold;"
                " letter-spacing:1px; background:transparent; }")
                .arg(lanes[i].color));

            QKeySequenceEdit *ke = new QKeySequenceEdit(content);
            ke->setFixedSize(108, 36);
            ke->setStyleSheet(KEY_EDIT);
            connect(ke, &QKeySequenceEdit::editingFinished,
                    this, &OptionsWidget::onKeyMappingChanged);
            keyEdits_[i] = ke;

            QWidget *cell = new QWidget(content);
            cell->setStyleSheet("background:transparent;");
            QHBoxLayout *cl2 = new QHBoxLayout(cell);
            cl2->setContentsMargins(0, 0, 0, 0);
            cl2->setSpacing(6);
            cl2->addWidget(dot);
            cl2->addWidget(lbl);
            cl2->addSpacing(4);
            cl2->addWidget(ke);

            grid->addWidget(cell, i / 3, i % 3);
        }
        cl->addLayout(grid);
    }
    cl->addSpacing(22);
    cl->addWidget(makeSep(content));
    cl->addSpacing(20);

    // ═══════════════════════════════════════════════════════════════════════════
    // SECTION: FRETBOARD STYLE
    // ═══════════════════════════════════════════════════════════════════════════
    cl->addWidget(secLabel("\u2b21", "FRETBOARD STYLE", "#FF8C35", content));
    cl->addSpacing(10);

    perspectiveCheck_ = new QCheckBox("Perspective (tilted)", content);
    perspectiveCheck_->setStyleSheet(
        "QCheckBox{ color:#D0CCF0; font-size:13px; spacing:8px; background:transparent; }"
        "QCheckBox::indicator{ width:16px; height:16px; }"
        "QCheckBox::indicator:checked{ background:#FF8C35; border-radius:3px; }"
        "QCheckBox::indicator:unchecked{ background:rgba(255,255,255,0.10); border-radius:3px; }");
    // Initial state from saved settings
    {
        GameSettings &s = mainWindow_->gameWidget()->getSettings();
        perspectiveCheck_->setChecked(s.perspectiveEnabled);
    }
    connect(perspectiveCheck_, &QCheckBox::toggled, this, [this](bool checked) {
        mainWindow_->gameWidget()->getSettings().perspectiveEnabled = checked;
        mainWindow_->gameWidget()->saveSettings();
    });
    cl->addWidget(perspectiveCheck_);
    cl->addSpacing(22);
    cl->addWidget(makeSep(content));
    cl->addSpacing(20);

    // ══════════════════════════════════════════════════════════════════════════
    // SECTION: RESET DATA
    // ══════════════════════════════════════════════════════════════════════════
    {
        QHBoxLayout *row = new QHBoxLayout();
        row->setSpacing(16);

        QLabel *warnIco = new QLabel("\u26a0", content);
        warnIco->setStyleSheet(
            "QLabel{ color:rgba(255,80,80,0.65); font-size:18px; background:transparent; }");

        QVBoxLayout *txtCol = new QVBoxLayout();
        txtCol->setSpacing(2);
        QLabel *dangerHead = new QLabel("DANGER ZONE", content);
        dangerHead->setStyleSheet(
            "QLabel{ color:rgba(255,80,80,0.65); font-size:10px; font-weight:bold;"
            " letter-spacing:3px; background:transparent; }");
        QLabel *desc = new QLabel("Permanently delete all saved high scores.", content);
        desc->setStyleSheet(
            "QLabel{ color:rgba(160,140,180,0.50); font-size:12px; background:transparent; }");
        txtCol->addWidget(dangerHead);
        txtCol->addWidget(desc);

        QPushButton *resetBtn = new QPushButton("CLEAR SCORES", content);
        resetBtn->setFixedSize(150, 40);
        resetBtn->setCursor(Qt::PointingHandCursor);
        resetBtn->setStyleSheet(BTN_DANGER);
        connect(resetBtn, &QPushButton::clicked, this, &OptionsWidget::onResetScores);

        row->addWidget(warnIco);
        row->addLayout(txtCol, 1);
        row->addWidget(resetBtn);
        cl->addLayout(row);
    }

    cl->addStretch();

    scroll->setWidget(content);
    root->addWidget(scroll, 1);
    root->addSpacing(16);

    // ── Back button ───────────────────────────────────────────────────────────
    QHBoxLayout *footer = new QHBoxLayout();
    QPushButton *backBtn = new QPushButton("\u2190  BACK TO MENU", this);
    backBtn->setFixedSize(220, 50);
    backBtn->setCursor(Qt::PointingHandCursor);
    backBtn->setStyleSheet(BTN_GHOST);
    connect(backBtn, &QPushButton::clicked, this, &OptionsWidget::backClicked);
    footer->addStretch();
    footer->addWidget(backBtn);
    footer->addStretch();
    root->addLayout(footer);
}

// ─── loadCurrentSettings ─────────────────────────────────────────────────────
void OptionsWidget::loadCurrentSettings()
{
    nameEdit_->setText(mainWindow_->playerName());
    volumeSlider_->setValue(mainWindow_->volume());

    GameSettings &s = mainWindow_->gameWidget()->getSettings();
    for (int i = 0; i < 5; ++i) {
        if (keyEdits_.contains(i) && s.keyMapping.contains(i))
            keyEdits_[i]->setKeySequence(QKeySequence(s.keyMapping[i]));
    }

    // Update perspective checkbox to reflect current settings
    if (perspectiveCheck_)
        perspectiveCheck_->setChecked(s.perspectiveEnabled);

    // Restore background label and button state from saved settings
    QString bg = mainWindow_->currentBackground();
    if (!bg.isEmpty() && removeBgBtn_ && backgroundLabel_) {
        backgroundLabel_->setText(QFileInfo(bg).fileName());
        backgroundLabel_->setStyleSheet(
            "QLabel{ color:rgba(100,220,100,0.85); font-size:13px; background:transparent; }");
        removeBgBtn_->setEnabled(true);
    } else if (removeBgBtn_ && backgroundLabel_) {
        backgroundLabel_->setText("Default (built-in artwork)");
        backgroundLabel_->setStyleSheet(
            "QLabel{ color:rgba(160,150,200,0.60); font-size:13px; background:transparent; }");
        removeBgBtn_->setEnabled(false);
    }
}

// ─── Slots ───────────────────────────────────────────────────────────────────
void OptionsWidget::onResetScores()
{
    auto reply = QMessageBox::question(this, "Clear High Scores",
        "Delete ALL high scores?\nThis cannot be undone.",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        QFile f(QDir::home().filePath(".guitar_hero_scores.json"));
        if (f.exists()) f.remove();
        emit resetScoresClicked();
        QMessageBox::information(this, "Done", "All high scores have been cleared.");
    }
}

void OptionsWidget::onChangeBackground()
{
    QString fn = QFileDialog::getOpenFileName(
        this, "Choose Background Image", "",
        "Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)");
    if (!fn.isEmpty()) {
        backgroundLabel_->setText(QFileInfo(fn).fileName());
        backgroundLabel_->setStyleSheet(
            "QLabel{ color:rgba(100,220,100,0.85); font-size:13px; background:transparent; }");
        removeBgBtn_->setEnabled(true);
        emit backgroundChanged(fn);
    }
}

void OptionsWidget::onRemoveBackground()
{
    backgroundLabel_->setText("Default (built-in artwork)");
    backgroundLabel_->setStyleSheet(
        "QLabel{ color:rgba(160,150,200,0.60); font-size:13px; background:transparent; }");
    removeBgBtn_->setEnabled(false);
    emit backgroundChanged("");
}

void OptionsWidget::onVolumeChanged(int value)
{
    volumeLabel_->setText(QString("%1%").arg(value));
    emit volumeChanged(value);
}

void OptionsWidget::onVolumePreview()
{
    int value = volumeSlider_->value();

    // ── Генерируем синусоидальный тон 440 Гц, 0.4 сек ──
    const int   sampleRate = 44100;
    const int   numSamples = sampleRate * 4 / 10;  // 0.4 сек
    const float frequency  = 440.0f;

    QByteArray pcmData;
    pcmData.resize(numSamples * 2);
    qint16 *samples = reinterpret_cast<qint16*>(pcmData.data());

    for (int i = 0; i < numSamples; ++i) {
        float t      = static_cast<float>(i) / sampleRate;
        float fade   = 1.0f - t / 0.4f;
        float sample = qSin(2.0f * static_cast<float>(M_PI) * frequency * t) * fade;
        samples[i]   = static_cast<qint16>(sample * 28000);
    }

    // ── Собираем WAV-заголовок ──
    QByteArray wavData;
    {
        QDataStream ds(&wavData, QIODevice::WriteOnly);
        ds.setByteOrder(QDataStream::LittleEndian);

        quint32 dataSize  = static_cast<quint32>(pcmData.size());
        quint32 chunkSize = 36 + dataSize;

        ds.writeRawData("RIFF", 4);
        ds << chunkSize;
        ds.writeRawData("WAVE", 4);
        ds.writeRawData("fmt ", 4);
        ds << quint32(16);          // subchunk size
        ds << quint16(1);           // PCM
        ds << quint16(1);           // mono
        ds << quint32(sampleRate);
        ds << quint32(sampleRate * 2); // byte rate
        ds << quint16(2);           // block align
        ds << quint16(16);          // bits per sample
        ds.writeRawData("data", 4);
        ds << dataSize;
        ds.writeRawData(pcmData.constData(), pcmData.size());
    }

    // ── Пишем во временный файл и воспроизводим ──
    QString tmpPath = QDir::temp().filePath("gh_volume_preview.wav");
    QFile tmpFile(tmpPath);
    if (tmpFile.open(QIODevice::WriteOnly)) {
        tmpFile.write(wavData);
        tmpFile.close();
    }

    previewPlayer_->stop();
    previewOutput_->setVolume(value / 100.0f);
    previewPlayer_->setSource(QUrl::fromLocalFile(tmpPath));
    previewPlayer_->play();
}

void OptionsWidget::onNameChanged(const QString &text)
{
    emit nameChanged(text);
}

void OptionsWidget::onKeyMappingChanged()
{
    // Identify which edit triggered the signal
    QKeySequenceEdit *changed = qobject_cast<QKeySequenceEdit*>(sender());
    if (!changed || changed->keySequence().isEmpty()) return;

    const int newKey = changed->keySequence()[0].toCombined();

    // If any OTHER lane already has this key, silently clear it there
    for (auto it = keyEdits_.begin(); it != keyEdits_.end(); ++it) {
        if (it.value() == changed) continue;          // skip the lane being edited
        if (it.value()->keySequence().isEmpty()) continue;
        if (it.value()->keySequence()[0].toCombined() == newKey) {
            // Block signals so we don't recurse
            it.value()->blockSignals(true);
            it.value()->setKeySequence(QKeySequence());
            it.value()->blockSignals(false);
        }
    }

    // Build and save the complete mapping
    QMap<int, int> newMappings;
    for (auto it = keyEdits_.begin(); it != keyEdits_.end(); ++it) {
        if (!it.value()->keySequence().isEmpty())
            newMappings[it.key()] = it.value()->keySequence()[0].toCombined();
    }
    if (!newMappings.isEmpty()) {
        GameSettings &s = mainWindow_->gameWidget()->getSettings();
        s.keyMapping = newMappings;
        mainWindow_->gameWidget()->saveSettings();
    }
}