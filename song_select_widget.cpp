#include "song_select_widget.h"
#include "main_window.h"
#include "database_manager.h"
#include <QPainter>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QFrame>
#include <QGraphicsDropShadowEffect>

// ── Shared style constants ────────────────────────────────────────────────────

static const char *BTN_PRIMARY =
    "QPushButton{"
    " background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #FF7A45,stop:1 #C84010);"
    " color:white; border:1px solid rgba(255,200,120,0.30); border-radius:14px;"
    " font-size:15px; font-weight:bold; letter-spacing:1px;"
    "}"
    "QPushButton:hover{"
    " background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #FF8E5A,stop:1 #D85525);"
    " border:1px solid rgba(255,215,0,0.45);"
    "}"
    "QPushButton:pressed{ background:#AA3508; }";

static const char *BTN_GHOST =
    "QPushButton{"
    " background:rgba(22,17,46,190); color:#9090BA;"
    " border:1px solid rgba(110,90,170,0.35); border-radius:14px;"
    " font-size:15px; font-weight:bold;"
    "}"
    "QPushButton:hover{"
    " background:rgba(38,30,75,215); color:white;"
    " border:1px solid rgba(160,130,230,0.50);"
    "}";

// ── Constructor ───────────────────────────────────────────────────────────────

SongSelectWidget::SongSelectWidget(MainWindow *mainWindow, QWidget *parent)
    : QWidget(parent)
    , mainWindow_(mainWindow)
    , selectedSong_(0)
    , selectedDifficulty_(1)
{
    // Загружаем песни из БД
    QList<SongEntry> dbSongs = DatabaseManager::instance().getAllSongs();
    if (!dbSongs.isEmpty()) {
        for (const SongEntry &s : dbSongs) {
            songs_     << s.name;
            songIcons_ << "\U0001f3b8";
        }
    } else {
        // Fallback если БД пуста
        songs_     << "gazan 67" << "A4 - KIDS" << "2hollis - poster boy";
        songIcons_ << "\U0001f3b8" << "\U0001f918" << "\U0001f3b7";
    }

    // Иконки по порядку
    const QStringList icons = { "\U0001f3b8", "\U0001f918", "\U0001f3b7" };
    for (int i = 0; i < songIcons_.size(); ++i)
        songIcons_[i] = icons.value(i, "\U0001f3b8");

    bgPixmap_ = QPixmap(":/images/background.png");
    setupUI();
}

// ── Background control ────────────────────────────────────────────────────────
void SongSelectWidget::setBackgroundPixmap(const QPixmap &px)
{
    customBgPixmap_  = px;
    customBackground_ = true;
    update();
}

void SongSelectWidget::resetDefaultBackground()
{
    customBgPixmap_   = QPixmap();
    customBackground_ = false;
    update();
}

// ── paintEvent ────────────────────────────────────────────────────────────────

void SongSelectWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // 1. Dark base
    QLinearGradient base(0, 0, 0, height());
    base.setColorAt(0.0, QColor( 6,  3, 18));
    base.setColorAt(0.5, QColor(10,  6, 26));
    base.setColorAt(1.0, QColor( 4,  2, 12));
    p.fillRect(rect(), base);

    // 2. GH characters art — centred, semi-transparent
    if (customBackground_ && !customBgPixmap_.isNull()) {
        QPixmap sc = customBgPixmap_.scaled(
            size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.setOpacity(0.75);
        p.drawPixmap((width() - sc.width()) / 2,
                     (height() - sc.height()) / 2, sc);
        p.setOpacity(1.0);
    } else if (!bgPixmap_.isNull()) {
        QPixmap sc = bgPixmap_.scaled(
            QSize(99999, height()), Qt::KeepAspectRatio,
            Qt::SmoothTransformation);
        p.setOpacity(0.35);
        p.drawPixmap((width() - sc.width()) / 2,
                     (height() - sc.height()) / 2, sc);
        p.setOpacity(1.0);
    }

    // 3. Dark overlay so the cards stay readable
    p.fillRect(rect(), QColor(0, 0, 8, 140));

    // 4. Edge vignette
    QRadialGradient vig(width() / 2.0, height() / 2.0,
                        qMax(width(), height()) * 0.68);
    vig.setColorAt(0.45, Qt::transparent);
    vig.setColorAt(1.0,  QColor(0, 0, 0, 190));
    p.fillRect(rect(), vig);
}

// ── setupUI ───────────────────────────────────────────────────────────────────

void SongSelectWidget::setupUI()
{
    setStyleSheet("background: transparent;");

    // ── Root layout ───────────────────────────────────────────────────────────
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(60, 44, 60, 40);
    root->setSpacing(0);

    // ── Title ─────────────────────────────────────────────────────────────────
    QLabel *title = new QLabel("SELECT SONG", this);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet(
        "QLabel{"
        " color:#FFD700;"
        " font-size:34px;"
        " font-weight:bold;"
        " letter-spacing:6px;"
        " background:transparent;"
        "}");

    auto *titleGlow = new QGraphicsDropShadowEffect(title);
    titleGlow->setBlurRadius(28);
    titleGlow->setColor(QColor(255, 165, 0, 160));
    titleGlow->setOffset(0, 0);
    title->setGraphicsEffect(titleGlow);

    root->addWidget(title);
    root->addSpacing(8);

    // ── Accent divider ────────────────────────────────────────────────────────
    QFrame *divider = new QFrame(this);
    divider->setFixedHeight(2);
    divider->setStyleSheet(
        "background:qlineargradient("
        " x1:0,y1:0,x2:1,y2:0,"
        " stop:0 transparent,"
        " stop:0.3 rgba(255,107,53,0.70),"
        " stop:0.7 rgba(255,200,80,0.70),"
        " stop:1 transparent);");
    root->addWidget(divider);
    root->addSpacing(32);

    // ── Song cards row ────────────────────────────────────────────────────────
    QHBoxLayout *cardsRow = new QHBoxLayout();
    cardsRow->setSpacing(22);
    cardsRow->setAlignment(Qt::AlignCenter);

    for (int i = 0; i < songs_.size(); ++i) {
        QPushButton *btn = createSongButton(songs_[i], songIcons_[i], i);
        songButtons_.append(btn);
        cardsRow->addWidget(btn);
    }

    root->addLayout(cardsRow);
    root->addSpacing(36);

    // ── Difficulty section label ───────────────────────────────────────────────
    QLabel *diffLabel = new QLabel("D I F F I C U L T Y", this);
    diffLabel->setAlignment(Qt::AlignCenter);
    diffLabel->setStyleSheet(
        "QLabel{"
        " color:#7A76A0;"
        " font-size:11px;"
        " font-weight:bold;"
        " letter-spacing:4px;"
        " background:transparent;"
        "}");
    root->addWidget(diffLabel);
    root->addSpacing(14);

    // ── Difficulty pills ──────────────────────────────────────────────────────
    difficultyGroup_ = new QButtonGroup(this);

    QHBoxLayout *diffRow = new QHBoxLayout();
    diffRow->setSpacing(12);
    diffRow->setAlignment(Qt::AlignCenter);

    const char *diffNames[3]  = { "EASY",             "NORMAL",            "HARD"             };
    const char *diffColors[3]  = { "#4CAF50",          "#FFD700",           "#F44336"          };
    const char *diffBgSels[3]  = { "rgba(76,175,80,0.28)", "rgba(255,215,0,0.22)", "rgba(244,67,54,0.28)" };

    for (int i = 0; i < 3; ++i) {
        QPushButton *pill = new QPushButton(diffNames[i], this);
        pill->setFixedSize(120, 44);
        pill->setCheckable(true);
        pill->setCursor(Qt::PointingHandCursor);

        const QString c  = diffColors[i];
        const QString bg = diffBgSels[i];
        pill->setStyleSheet(QString(
            "QPushButton{"
            " background:rgba(18,14,38,180);"
            " color:%1;"
            " border:1px solid rgba(150,140,180,0.28);"
            " border-radius:22px;"
            " font-size:12px; font-weight:bold; letter-spacing:2px;"
            "}"
            "QPushButton:hover{"
            " background:%2;"
            " border:1px solid %1;"
            "}"
            "QPushButton:checked{"
            " background:%2;"
            " border:2px solid %1;"
            " color:white;"
            "}").arg(c, bg));

        if (i == selectedDifficulty_)
            pill->setChecked(true);

        difficultyGroup_->addButton(pill, i);
        diffRow->addWidget(pill);
    }

    connect(difficultyGroup_,
            QOverload<QAbstractButton *>::of(&QButtonGroup::buttonClicked),
            this, [this](QAbstractButton *b) {
                onDifficultyClicked(difficultyGroup_->id(b));
            });

    root->addLayout(diffRow);
    root->addStretch();

    // ── Bottom action row ─────────────────────────────────────────────────────
    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->setSpacing(16);

    QPushButton *backBtn  = new QPushButton("\u2190  BACK",  this);
    QPushButton *startBtn = new QPushButton("START  \u25b6", this);

    backBtn->setFixedSize(150, 52);
    startBtn->setFixedSize(190, 52);
    backBtn->setCursor(Qt::PointingHandCursor);
    startBtn->setCursor(Qt::PointingHandCursor);

    backBtn->setStyleSheet(BTN_GHOST);
    startBtn->setStyleSheet(BTN_PRIMARY);

    auto *startGlow = new QGraphicsDropShadowEffect(startBtn);
    startGlow->setBlurRadius(22);
    startGlow->setColor(QColor(255, 100, 40, 140));
    startGlow->setOffset(0, 4);
    startBtn->setGraphicsEffect(startGlow);

    connect(backBtn,  &QPushButton::clicked, this, &SongSelectWidget::backClicked);
    connect(startBtn, &QPushButton::clicked, this, &SongSelectWidget::onStartClicked);

    btnRow->addStretch();
    btnRow->addWidget(backBtn);
    btnRow->addWidget(startBtn);
    btnRow->addStretch();

    root->addLayout(btnRow);
}

// ── createSongButton ──────────────────────────────────────────────────────────

QPushButton *SongSelectWidget::createSongButton(const QString &name,
                                                 const QString &icon,
                                                 int index)
{
    QPushButton *btn = new QPushButton(this);
    btn->setFixedSize(200, 175);
    btn->setCursor(Qt::PointingHandCursor);

    // Stack the emoji icon above the song name
    btn->setText(icon + "\n" + name);

    btn->setStyleSheet(
        "QPushButton{"
        " background:rgba(20,15,42,210);"
        " color:#C8C4E8;"
        " border:1px solid rgba(110,90,170,0.38);"
        " border-radius:20px;"
        " font-size:15px; font-weight:bold;"
        " padding:10px;"
        "}"
        "QPushButton:hover{"
        " background:rgba(36,28,70,230);"
        " color:white;"
        " border:1px solid rgba(255,107,53,0.55);"
        "}"
        "QPushButton:pressed{"
        " background:rgba(14,10,30,240);"
        "}");

    // Subtle card glow
    auto *shadow = new QGraphicsDropShadowEffect(btn);
    shadow->setBlurRadius(20);
    shadow->setColor(QColor(80, 60, 160, 90));
    shadow->setOffset(0, 6);
    btn->setGraphicsEffect(shadow);

    connect(btn, &QPushButton::clicked, this, [this, index]() {
        onSongClicked(index);
    });

    return btn;
}

// ── Interaction logic (unchanged) ─────────────────────────────────────────────

void SongSelectWidget::onSongClicked(int songIndex)
{
    selectedSong_ = songIndex;

    for (int i = 0; i < songButtons_.size(); ++i) {
        if (i == songIndex) {
            songButtons_[i]->setStyleSheet(
                "QPushButton{"
                " background:rgba(255,107,53,0.22);"
                " color:white;"
                " border:2px solid rgba(255,107,53,0.75);"
                " border-radius:20px;"
                " font-size:15px; font-weight:bold;"
                " padding:10px;"
                "}"
                "QPushButton:hover{ background:rgba(255,107,53,0.30); }");
        } else {
            songButtons_[i]->setStyleSheet(
                "QPushButton{"
                " background:rgba(20,15,42,210);"
                " color:#C8C4E8;"
                " border:1px solid rgba(110,90,170,0.38);"
                " border-radius:20px;"
                " font-size:15px; font-weight:bold;"
                " padding:10px;"
                "}"
                "QPushButton:hover{"
                " background:rgba(36,28,70,230); color:white;"
                " border:1px solid rgba(255,107,53,0.55);"
                "}");
        }
    }
}

void SongSelectWidget::onDifficultyClicked(int difficulty)
{
    selectedDifficulty_ = difficulty;
}

void SongSelectWidget::onStartClicked()
{
    if (selectedSong_ >= 0 && selectedSong_ < songs_.size())
        emit startGame(songs_[selectedSong_], selectedDifficulty_);
}
