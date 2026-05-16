#include "game_widget.h"
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPen>
#include <QDebug>
#include <QtMath>
#include <QJsonArray>
#include <QPainterPath>
#include <QFontMetrics>
#include <QCoreApplication>
#include <QShowEvent>

// ─── Game Constants ───────────────────────────────────────────────────────────
static const int   LANE_WIDTH           = 90;
static const int   FB_TOP_MARGIN        = 90;
static const int   FB_BOT_MARGIN        = 20;
static const int   HIT_ZONE_OFFSET      = 90;
static const int   NOTE_RADIUS          = 24;
static const float PERFECT_WIN          = 22.f;
static const float GOOD_WIN             = 50.f;
static const int   EFFECT_LIFETIME      = 55;

// ─── Perspective fretboard constants ─────────────────────────────────────────
// Vanishing point is placed below the visible area so the fretboard tilts
// toward the player.  t=0 is the far (top) edge, t=1 is the near (bottom) edge.
static const float VP_Y_RATIO           = 0.28f;  // vanishing-point Y as fraction of widget height
static const float FAR_WIDTH_RATIO      = 0.03f;  // fretboard width at far edge  (fraction of widget width)
static const float NEAR_WIDTH_RATIO     = 0.88f;  // fretboard width at near edge (fraction of widget width)

// ─── Constructor / Destructor ─────────────────────────────────────────────────
GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent)
    , gameTimer_(new QTimer(this))
    , spawnTimer_(new QTimer(this))
    , mediaPlayer_(new QMediaPlayer(this))
    , audioOutput_(new QAudioOutput(this))
    , countdownTimer_(new QTimer(this))
    , countdownValue_(3)
    , score_(0), combo_(0), maxCombo_(0)
    , misses_(0), perfectHits_(0)
    , isPaused_(false), isRunning_(false), isFinished_(false)
    , difficulty_(1)
    , fbHeight_(0)
    , clockTimer_(nullptr)
    , songDurationSec_(0)
    , elapsedSec_(0)
{
    setFocusPolicy(Qt::StrongFocus);
    setStyleSheet("background-color: #080510;");

    laneColors_ = {
        QColor(255,  70,  70),
        QColor( 60, 220,  60),
        QColor( 70, 130, 255),
        QColor(255, 215,   0),
        QColor(200,  60, 255)
    };

    auto mkLabel = [this](const QString &txt, const QString &css) -> QLabel* {
        auto *l = new QLabel(txt, this);
        l->setStyleSheet(css);
        return l;
    };

    QString panelCss =
        "QLabel { color:#FFD700; font-size:22px; font-weight:bold;"
        " background:rgba(0,0,0,170); padding:8px 14px; border-radius:8px; }";

    scoreLabel_      = mkLabel("Score: 0", panelCss);
    comboLabel_      = mkLabel("Combo: 0  \u00d71", panelCss.replace("#FFD700","#FF8C35"));
    multiplierLabel_ = mkLabel("", "QLabel{color:#00FF80;font-size:36px;font-weight:bold;background:transparent;}");
    multiplierLabel_->setAlignment(Qt::AlignCenter);
    multiplierLabel_->hide();
    songLabel_ = mkLabel("", panelCss);

    timeLabel_ = mkLabel("", 
        "QLabel { color:#A0C8FF; font-size:16px; font-weight:bold;"
        " background:rgba(0,0,0,150); padding:5px 12px; border-radius:8px; }");
    timeLabel_->setAlignment(Qt::AlignCenter);
    timeLabel_->hide();

    backButton_ = new QPushButton("\u2630 Menu", this);
    backButton_->setStyleSheet(
        "QPushButton{background:#C0392B;color:white;border:none;border-radius:8px;"
        "padding:8px 18px;font-size:14px;font-weight:bold;}"
        "QPushButton:hover{background:#E74C3C;}");

    pauseButton_ = new QPushButton("\u23f8 Pause", this);
    pauseButton_->setStyleSheet(
        "QPushButton{background:#2471A3;color:white;border:none;border-radius:8px;"
        "padding:8px 18px;font-size:14px;font-weight:bold;}"
        "QPushButton:hover{background:#2E86C1;}");

    // ─── Countdown label ──
    countdownLabel_ = new QLabel(this);
    countdownLabel_->setAlignment(Qt::AlignCenter);
    countdownLabel_->setStyleSheet(
        "QLabel { color: #FFD700; font-size: 120px; font-weight: 900;"
        " background: transparent; border: none; }");
    countdownLabel_->hide();

    // ─── Finish overlay widgets ──
    finishScoreLabel_ = new QLabel(this);
    finishScoreLabel_->setAlignment(Qt::AlignCenter);
    finishScoreLabel_->setStyleSheet(
        "QLabel { color: #FFD700; font-size: 28px; font-weight: bold; background: transparent; }");
    finishScoreLabel_->hide();

    finishComboLabel_ = new QLabel(this);
    finishComboLabel_->setAlignment(Qt::AlignCenter);
    finishComboLabel_->setStyleSheet(
        "QLabel { color: #FF8C35; font-size: 20px; font-weight: bold; background: transparent; }");
    finishComboLabel_->hide();

    finishMenuButton_ = new QPushButton("RETURN TO MENU", this);
    finishMenuButton_->setCursor(Qt::PointingHandCursor);
    finishMenuButton_->setStyleSheet(
    "QPushButton{"
    " background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #FF7A45,stop:1 #C84010);"
    " color:white; border:none; border-radius:16px;"
    " padding:16px 40px; font-size:18px; font-weight:bold; letter-spacing:3px;"
    "}"
    "QPushButton:hover{"
    " background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #FF8E5A,stop:1 #D85525);"
    " border:2px solid rgba(255,215,0,0.50);"
    "}"
    "QPushButton:pressed{ background:#AA3508; }");
    finishMenuButton_->hide();

    // ─── Connections ────────────────────────────────────────────────────────
    connect(backButton_, &QPushButton::clicked, this, [this]() {
        stopGame();
        emit backToMenu();
    });
    
    connect(pauseButton_, &QPushButton::clicked, this, [this]() {
        if (!isFinished_) {
            isPaused_ ? resumeGame() : pauseGame();
        }
    });
    
    connect(finishMenuButton_, &QPushButton::clicked, this, [this]() {
        hideFinishOverlay();
        emit backToMenu();
    });
    
    connect(gameTimer_, &QTimer::timeout, this, &GameWidget::updateGame);
    connect(spawnTimer_, &QTimer::timeout, this, &GameWidget::spawnNote);

    // ─── Countdown timer ──
    countdownTimer_->setInterval(1000);
    connect(countdownTimer_, &QTimer::timeout, this, &GameWidget::onCountdownTick);

    // ─── Clock timer (обратный отсчёт времени песни) ──
    clockTimer_ = new QTimer(this);
    clockTimer_->setInterval(1000);
    connect(clockTimer_, &QTimer::timeout, this, &GameWidget::onClockTick);

    // ─── Audio setup ──
    mediaPlayer_->setAudioOutput(audioOutput_);
    audioOutput_->setVolume(0.8);
    connect(mediaPlayer_, &QMediaPlayer::mediaStatusChanged,
            this, &GameWidget::onMediaStatusChanged);

    // ─── Song → file mapping ──
    QString musicDir = QDir::currentPath() + "/music/";
    songFileMap_["gazan 67"]              = musicDir + "song1.mp3";
    songFileMap_["A4 - KIDS"]             = musicDir + "song2.mp3";
    songFileMap_["2hollis - poster boy"]  = musicDir + "song3.mp3";

    // ─── Song → BPM mapping ──
    songBpmMap_["gazan 67"]              = 120;
    songBpmMap_["A4 - KIDS"]             = 142;
    songBpmMap_["2hollis - poster boy"]  = 111;

    loadSettings();
    perspectiveEnabled_ = settings_.perspectiveEnabled;
}

GameWidget::~GameWidget() { saveSettings(); }

// ─── Perspective helpers ────────────────────────────────────────────────────
// The fretboard occupies the lower portion of the screen.
// Far edge (t=0) is near the top; near edge (t=1) is near the bottom.
// A vanishing-point projection is used so the fretboard looks like it tilts
// away from the player (notes fly out of the screen toward the player).

float GameWidget::getFretboardHeight() const {
    // Logical height used for speed calculations (flat-mode compat).
    return (float)(height() - FB_TOP_MARGIN - FB_BOT_MARGIN);
}

float GameWidget::getHitZoneT() const {
    // Hit zone is close to the near (bottom) edge.
    float h = getFretboardHeight();
    if (h <= 0) return 0.88f;
    return 1.0f - HIT_ZONE_OFFSET / h;
}

// Y coordinate on screen for a note at depth t in [0,1].
// t=0 → far (top of fretboard area), t=1 → near (bottom of screen).
float GameWidget::screenY(float t) const {
    // Far edge sits at VP_Y_RATIO * height, near edge at (1 - FB_BOT_MARGIN/height).
    float farY  = VP_Y_RATIO * height();
    float nearY = height() - FB_BOT_MARGIN;
    return farY + t * (nearY - farY);
}

// Total fretboard width at depth t.
float GameWidget::getLaneTotalWidth(float t) const {
    float w = width();
    float farW  = FAR_WIDTH_RATIO  * w;
    float nearW = NEAR_WIDTH_RATIO * w;
    return farW + t * (nearW - farW);
}

// X coordinate of the left edge of lane `lane` at depth t.
float GameWidget::laneLeftEdge(int lane, float t) const {
    float totalW = getLaneTotalWidth(t);
    float left   = (width() - totalW) / 2.0f;
    return left + lane * (totalW / qMax(1, settings_.laneCount));
}

// X coordinate of the center of lane `lane` at depth t.
float GameWidget::screenX(int lane, float t) const {
    float totalW = getLaneTotalWidth(t);
    float left   = (width() - totalW) / 2.0f;
    float laneW  = totalW / qMax(1, settings_.laneCount);
    return left + (lane + 0.5f) * laneW;
}

// Scale factor for note size at depth t (1.0 at near edge).
float GameWidget::getScale(float t) const {
    float farW  = FAR_WIDTH_RATIO;
    float nearW = NEAR_WIDTH_RATIO;
    float ratio = (farW + t * (nearW - farW)) / nearW;
    return ratio;
}

// ─── Flat layout helpers ─────────────────────────────────────────────────────
QRect GameWidget::getFretboardRect() const
{
    int count = qMax(1, settings_.laneCount);
    int w = count * LANE_WIDTH;
    int x = (width()  - w) / 2;
    int y = FB_TOP_MARGIN;
    int h = height() - FB_TOP_MARGIN - FB_BOT_MARGIN;
    return QRect(x, y, w, h);
}

QRect GameWidget::getLaneRect(int lane) const
{
    QRect fb = getFretboardRect();
    return QRect(fb.x() + lane * LANE_WIDTH, fb.y(), LANE_WIDTH, fb.height());
}

float GameWidget::getHitZoneY() const
{
    QRect fb = getFretboardRect();
    return fb.bottom() - HIT_ZONE_OFFSET;
}

// ─── Layout update ───────────────────────────────────────────────────────────
void GameWidget::updateLayout()
{
    fbHeight_ = getFretboardHeight();
    scoreLabel_->setGeometry(20, 20, 220, 44);
    comboLabel_->setGeometry(20, 68, 220, 38);
    timeLabel_->setGeometry(20, 110, 220, 32);
    multiplierLabel_->setGeometry(width()/2 - 130, height()/2 - 55, 260, 60);
    int sw = qMin(420, width() - 300);
    songLabel_->setGeometry(width()/2 - sw/2, 20, sw, 42);
    backButton_->setGeometry(width() - 210, 20, 90, 42);
    pauseButton_->setGeometry(width() - 110, 20, 90, 42);

    if (countdownLabel_->isVisible()) {
        countdownLabel_->setGeometry(rect());
        countdownLabel_->raise();
    }
    
    if (isFinished_) {
        int panelW = 540;
        int panelH = 300;
        int panelX = (width() - panelW) / 2;
        int panelY = (height() - panelH) / 2;
        
        finishScoreLabel_->setGeometry(panelX + 40, panelY + 70, panelW - 80, 45);
        finishComboLabel_->setGeometry(panelX + 40, panelY + 130, panelW - 80, 35);
        
        // Кнопка по центру панели
        int buttonWidth = 300;
        int buttonHeight = 60;
        int buttonX = panelX + (panelW - buttonWidth) / 2;
        int buttonY = panelY + 200;
        finishMenuButton_->setGeometry(buttonX, buttonY, buttonWidth, buttonHeight);
    }
}

// ─── Show event ──────────────────────────────────────────────────────────────
void GameWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateLayout();
}

// ─── Resize event ────────────────────────────────────────────────────────────
void GameWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateLayout();
}

// ─── Public control ───────────────────────────────────────────────────────────
void GameWidget::startGame(const QString &song, int difficulty,
                            const QString &playerName)
{
    isRunning_ = true;
    isPaused_  = false;
    isFinished_ = false;
    score_ = combo_ = maxCombo_ = misses_ = perfectHits_ = 0;
    activeNotes_.clear();
    hitEffects_.clear();
    lanePressed_.clear();
    lanePressAnim_.clear();
    for (int i = 0; i < settings_.laneCount; ++i)
        lanePressAnim_[i] = 0.0f;

    currentSong_ = song;
    difficulty_  = difficulty;
    playerName_  = playerName;
    perspectiveEnabled_ = settings_.perspectiveEnabled;

    songLabel_->setText(song + "  \u2022  " + playerName);
    multiplierLabel_->hide();
    finishScoreLabel_->hide();
    finishComboLabel_->hide();
    finishMenuButton_->hide();
    updateScore();

    gameTimer_->stop();
    spawnTimer_->stop();
    mediaPlayer_->stop();
    clockTimer_->stop();
    elapsedSec_     = 0;
    songDurationSec_ = 0;
    timeLabel_->hide();

    updateLayout();
    startCountdown();
    setFocus();
}

void GameWidget::stopGame()
{
    if (!isRunning_ && !isFinished_) return;
    
    isRunning_ = false;
    isFinished_ = false;
    gameTimer_->stop();
    spawnTimer_->stop();
    clockTimer_->stop();
    countdownTimer_->stop();
    mediaPlayer_->stop();
    activeNotes_.clear();
    hitEffects_.clear();
    countdownLabel_->hide();
    finishScoreLabel_->hide();
    finishComboLabel_->hide();
    finishMenuButton_->hide();
}

void GameWidget::hideFinishOverlay()
{
    isFinished_ = false;
    isRunning_ = false;
    finishScoreLabel_->hide();
    finishComboLabel_->hide();
    finishMenuButton_->hide();
    mediaPlayer_->stop();
    update();
}

void GameWidget::pauseGame()
{
    if (!isRunning_ || isFinished_) return;
    isPaused_ = true;
    gameTimer_->stop();
    spawnTimer_->stop();
    clockTimer_->stop();
    mediaPlayer_->pause();
    pauseButton_->setText("\u25b6 Resume");
    update();
}

void GameWidget::resumeGame()
{
    if (!isRunning_ || isFinished_) return;
    isPaused_ = false;
    pauseButton_->setText("\u23f8 Pause");
    mediaPlayer_->play();
    gameTimer_->start(16);
    clockTimer_->start(1000);

    int bpm    = songBpmMap_.value(currentSong_, 120);
    int beatMs = 60000 / bpm;
    switch (difficulty_) {
        case 0: spawnTimer_->start(beatMs * 2); break;
        case 1: spawnTimer_->start(beatMs);     break;
        case 2: spawnTimer_->start(beatMs / 2); break;
        default: spawnTimer_->start(beatMs);    break;
    }
    setFocus();
    update();
}

void GameWidget::setVolume(int volume)
{
    if (audioOutput_)
        audioOutput_->setVolume(volume / 100.0);
}

void GameWidget::setBackgroundPixmap(const QPixmap &px)
{
    customBgPixmap_   = px;
    customBackground_ = true;
    update();
}

void GameWidget::resetDefaultBackground()
{
    customBgPixmap_   = QPixmap();
    customBackground_ = false;
    update();
}

// ─── Settings I/O ────────────────────────────────────────────────────────────
void GameWidget::loadSettings()
{
    settings_.laneCount     = 5;
    settings_.noteSpeed     = 6;
    settings_.spawnInterval = 800;
    settings_.keyMapping[0] = Qt::Key_A;
    settings_.keyMapping[1] = Qt::Key_S;
    settings_.keyMapping[2] = Qt::Key_D;
    settings_.keyMapping[3] = Qt::Key_F;
    settings_.keyMapping[4] = Qt::Key_G;
    settings_.perspectiveEnabled = true;

    QFile file(QDir::home().filePath(".guitar_hero_game.json"));
    if (!file.open(QIODevice::ReadOnly)) return;

    QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    settings_.laneCount     = obj["laneCount"].toInt(5);
    settings_.spawnInterval = obj["spawnInterval"].toInt(800);
    settings_.perspectiveEnabled = obj["perspectiveEnabled"].toBool(true);

    QJsonObject keysObj = obj["keyMappings"].toObject();
    if (!keysObj.isEmpty()) {
        settings_.keyMapping.clear();
        for (auto it = keysObj.begin(); it != keysObj.end(); ++it) {
            int lane = it.key().toInt();
            if (it.value().isArray()) {
                QJsonArray arr = it.value().toArray();
                if (!arr.isEmpty())
                    settings_.keyMapping[lane] = arr[0].toInt();
            } else {
                settings_.keyMapping[lane] = it.value().toInt();
            }
        }
    }

    if (settings_.laneCount < 3) settings_.laneCount = 3;
    if (settings_.laneCount > 5) settings_.laneCount = 5;
}

void GameWidget::saveSettings()
{
    QJsonObject obj;
    obj["laneCount"]     = settings_.laneCount;
    obj["spawnInterval"] = settings_.spawnInterval;
    obj["perspectiveEnabled"] = settings_.perspectiveEnabled;

    QJsonObject keysObj;
    for (auto it = settings_.keyMapping.begin(); it != settings_.keyMapping.end(); ++it)
        keysObj[QString::number(it.key())] = it.value();
    obj["keyMappings"] = keysObj;

    QFile file(QDir::home().filePath(".guitar_hero_game.json"));
    if (file.open(QIODevice::WriteOnly))
        file.write(QJsonDocument(obj).toJson());
}

// ─── Spawn ───────────────────────────────────────────────────────────────────
void GameWidget::spawnNote()
{
    if (!isRunning_ || isPaused_ || isFinished_) return;
    int laneCount = qMax(1, settings_.laneCount);

    auto makeNote = [&](int lane) {
        int roll = QRandomGenerator::global()->bounded(100);
        GameNote note;
        note.lane      = lane;
        note.hit       = false;
        note.missed    = false;
        note.isHold    = (roll < 28);
        note.isHolding = false;
        note.isStar    = (!note.isHold) && (roll >= 90);
        note.color     = (note.isStar && !note.isHold)
            ? QColor(255, 215, 0)
            : laneColors_[lane % laneColors_.size()];

        if (perspectiveEnabled_) {
            note.tProgress = -0.05f;
            note.holdLength = note.isHold
                ? (0.18f + (float)QRandomGenerator::global()->generateDouble() * 0.22f)
                : 0.f;
        } else {
            QRect fb = getFretboardRect();
            note.y = fb.top() - NOTE_RADIUS - 2;
            note.holdLength = note.isHold
                ? (90.f + QRandomGenerator::global()->generateDouble() * 140.f)
                : 0.f;
        }
        activeNotes_.append(note);
    };

    int primary = QRandomGenerator::global()->bounded(laneCount);
    makeNote(primary);

    if (QRandomGenerator::global()->bounded(100) < 20 && laneCount > 1) {
        int secondary = QRandomGenerator::global()->bounded(laneCount - 1);
        if (secondary >= primary) secondary++;
        makeNote(secondary);
    }
}

// ─── Game Update Loop ─────────────────────────────────────────────────────────
void GameWidget::updateGame()
{
    if (!isRunning_ || isPaused_ || isFinished_) return;

    if (perspectiveEnabled_) {
        float speed_t      = settings_.noteSpeed / getFretboardHeight();
        float hitZoneT     = getHitZoneT();
        float perfectWinT  = PERFECT_WIN / getFretboardHeight();
        float goodWinT     = GOOD_WIN / getFretboardHeight();
        float missLine     = 1.0f + NOTE_RADIUS / getFretboardHeight() + 0.02f;

        for (int i = activeNotes_.size() - 1; i >= 0; --i) {
            GameNote &note = activeNotes_[i];
            if (note.hit) { activeNotes_.removeAt(i); continue; }

            if (note.isHolding) {
                note.holdLength -= speed_t;
                if (note.holdLength <= 0.f) {
                    note.hit = true;
                    registerHit(true, note.lane, note.isStar);
                    addHitEffect("HOLD!", note.lane, QColor(0, 255, 180));
                }
                continue;
            }

            note.tProgress += speed_t;

            if (!note.missed && note.tProgress > hitZoneT + goodWinT) {
                note.missed = true;
                registerMiss(note.lane);
                addHitEffect("MISS", note.lane, QColor(255, 50, 50));
            }
            if (note.tProgress > missLine) {
                activeNotes_.removeAt(i);
            }
        }
    } else {
        float speed    = settings_.noteSpeed;
        float hitZoneY = getHitZoneY();
        QRect fb       = getFretboardRect();
        float missLine = fb.bottom() + NOTE_RADIUS + 4;

        for (int i = activeNotes_.size() - 1; i >= 0; --i) {
            GameNote &note = activeNotes_[i];
            if (note.hit) { activeNotes_.removeAt(i); continue; }

            if (note.isHolding) {
                note.holdLength -= speed;
                if (note.holdLength <= 0.f) {
                    note.hit = true;
                    registerHit(true, note.lane, note.isStar);
                    addHitEffect("HOLD!", note.lane, QColor(0, 255, 180));
                }
                continue;
            }

            note.y += speed;

            if (!note.missed && note.y > hitZoneY + GOOD_WIN) {
                note.missed = true;
                registerMiss(note.lane);
                addHitEffect("MISS", note.lane, QColor(255, 50, 50));
            }
            if (note.y > missLine) {
                activeNotes_.removeAt(i);
            }
        }
    }

    for (int i = hitEffects_.size() - 1; i >= 0; --i) {
        HitEffect &e = hitEffects_[i];
        e.lifetime--;
        e.y    -= 1.8f;
        e.alpha = (float)e.lifetime / EFFECT_LIFETIME * 255.f;
        if (e.lifetime <= 0) hitEffects_.removeAt(i);
    }

    if (perspectiveEnabled_)
        updatePressAnimations();

    updateScore();
    update();
}

void GameWidget::updatePressAnimations()
{
    const float animSpeed = 0.5f;
    for (auto it = lanePressAnim_.begin(); it != lanePressAnim_.end(); ++it) {
        int lane = it.key();
        float target = lanePressed_.value(lane, false) ? 6.0f : 0.0f;
        float &current = it.value();
        if (current < target)
            current = qMin(current + animSpeed, target);
        else if (current > target)
            current = qMax(current - animSpeed, target);
    }
}

// ─── Input handling ───────────────────────────────────────────────────────────
void GameWidget::pressLane(int lane)
{
    if (!isRunning_ || isPaused_ || isFinished_) return;
    if (lanePressed_.value(lane, false)) return;
    lanePressed_[lane] = true;

    if (perspectiveEnabled_) {
        float hitZoneT    = getHitZoneT();
        float goodWinT    = GOOD_WIN / getFretboardHeight();
        float perfectWinT = PERFECT_WIN / getFretboardHeight();

        float bestDist = goodWinT + 0.001f;
        int   bestIdx  = -1;

        for (int i = 0; i < activeNotes_.size(); ++i) {
            const GameNote &n = activeNotes_[i];
            if (n.hit || n.missed || n.isHolding) continue;
            if (n.lane != lane) continue;
            float dist = qAbs(n.tProgress - hitZoneT);
            if (dist < bestDist) { bestDist = dist; bestIdx = i; }
        }

        if (bestIdx >= 0) {
            GameNote &note = activeNotes_[bestIdx];
            bool perfect   = (bestDist < perfectWinT);
            registerHit(perfect, lane, note.isStar);
            QString txt    = perfect ? "PERFECT!" : "GOOD!";
            QColor  col    = perfect ? QColor(255, 215, 0) : QColor(80, 255, 120);
            addHitEffect(txt, lane, col);
            if (note.isHold) note.isHolding = true;
            else note.hit = true;
        }
    } else {
        float hitZoneY = getHitZoneY();
        float bestDist = GOOD_WIN + 1.f;
        int   bestIdx  = -1;

        for (int i = 0; i < activeNotes_.size(); ++i) {
            const GameNote &n = activeNotes_[i];
            if (n.hit || n.missed || n.isHolding) continue;
            if (n.lane != lane) continue;
            float dist = qAbs(n.y - hitZoneY);
            if (dist < bestDist) { bestDist = dist; bestIdx = i; }
        }

        if (bestIdx >= 0) {
            GameNote &note = activeNotes_[bestIdx];
            bool perfect   = (bestDist < PERFECT_WIN);
            registerHit(perfect, lane, note.isStar);
            QString txt    = perfect ? "PERFECT!" : "GOOD!";
            QColor  col    = perfect ? QColor(255, 215, 0) : QColor(80, 255, 120);
            addHitEffect(txt, lane, col);
            if (note.isHold) note.isHolding = true;
            else note.hit = true;
        }
    }
    update();
}

void GameWidget::releaseLane(int lane)
{
    lanePressed_[lane] = false;
    for (GameNote &note : activeNotes_) {
        if (note.lane != lane || !note.isHolding) continue;
        note.isHolding = false;
        note.missed    = true;
        combo_ = 0;
        misses_++;
        addHitEffect("BREAK!", lane, QColor(255, 140, 0));
        break;
    }
    update();
}

// ─── Score helpers ────────────────────────────────────────────────────────────
int GameWidget::getCurrentMultiplier() const
{
    if (combo_ >= 30) return 4;
    if (combo_ >= 20) return 3;
    if (combo_ >= 10) return 2;
    return 1;
}

void GameWidget::registerHit(bool perfect, int /*lane*/, bool isStar)
{
    combo_++;
    if (combo_ > maxCombo_) maxCombo_ = combo_;
    int pts = perfect ? 200 : 100;
    if (isStar) pts *= 2;
    score_ += pts * getCurrentMultiplier();
    if (perfect) perfectHits_++;
    if (combo_ == 10 || combo_ == 20 || combo_ == 30) {
        multiplierLabel_->setText(QString("x%1 COMBO!").arg(getCurrentMultiplier()));
        multiplierLabel_->show();
        QTimer::singleShot(1400, multiplierLabel_, &QLabel::hide);
    }
}

void GameWidget::registerMiss(int /*lane*/)
{
    combo_ = 0;
    misses_++;
}

void GameWidget::addHitEffect(const QString &text, int lane, QColor color)
{
    HitEffect e;
    e.text     = text;
    e.color    = color;
    e.lifetime = EFFECT_LIFETIME;
    if (perspectiveEnabled_) {
        float hitZoneT = getHitZoneT();
        e.x = screenX(lane, hitZoneT);
        e.y = screenY(hitZoneT) - 40.f;
    } else {
        QRect lr = getLaneRect(lane);
        e.x = lr.center().x();
        e.y = getHitZoneY() - 40.f;
    }
    e.alpha = 255.f;
    hitEffects_.append(e);
}

void GameWidget::updateScore()
{
    scoreLabel_->setText(QString("Score: %1").arg(score_));
    comboLabel_->setText(QString("Combo: %1  \u00d7%2").arg(combo_).arg(getCurrentMultiplier()));
    emit scoreChanged(score_, combo_, getCurrentMultiplier());
}

// ─── Show finish overlay ─────────────────────────────────────────────────────
void GameWidget::showFinishOverlay()
{
    isFinished_ = true;
    gameTimer_->stop();
    spawnTimer_->stop();
    
    finishScoreLabel_->setText(QString("FINAL SCORE: %1").arg(score_));
    finishComboLabel_->setText(QString("MAX COMBO: %1  |  PERFECT: %2").arg(maxCombo_).arg(perfectHits_));
    
    finishScoreLabel_->show();
    finishComboLabel_->show();
    finishMenuButton_->show();
    finishScoreLabel_->raise();
    finishComboLabel_->raise();
    finishMenuButton_->raise();
    
    updateLayout();
    emit gameFinished(score_, maxCombo_, perfectHits_, currentSong_, difficulty_);
    update();
}

// ─── Key Events ──────────────────────────────────────────────────────────────
void GameWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;
    int key = event->key();
    if (key == Qt::Key_Escape) { 
        if (isFinished_) {
            hideFinishOverlay();
        } else {
            stopGame();
        }
        emit backToMenu(); 
        return; 
    }
    if (isFinished_) return;
    if (key == Qt::Key_P || key == Qt::Key_Space) { 
        isPaused_ ? resumeGame() : pauseGame(); 
        return; 
    }
    if (isPaused_) return;
    for (auto it = settings_.keyMapping.cbegin(); it != settings_.keyMapping.cend(); ++it)
        if (it.value() == key) { pressLane(it.key()); return; }
}

void GameWidget::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat() || isFinished_) return;
    int key = event->key();
    for (auto it = settings_.keyMapping.cbegin(); it != settings_.keyMapping.cend(); ++it)
        if (it.value() == key) { releaseLane(it.key()); return; }
}

// ─── Paint ───────────────────────────────────────────────────────────────────
void GameWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QLinearGradient bgGrad(0, 0, 0, height());
    bgGrad.setColorAt(0.0, QColor(8,  5, 18));
    bgGrad.setColorAt(1.0, QColor(15, 8, 30));
    p.fillRect(rect(), bgGrad);

    if (customBackground_ && !customBgPixmap_.isNull()) {
        // Background intentionally not shown during gameplay
    }

    drawFretboard(p);
    drawNotes(p);
    drawHitZone(p);
    drawButtons(p);
    drawHitEffects(p);
    if (isPaused_) drawPauseOverlay(p);
    if (isFinished_) drawFinishOverlay(p);
}

// ─── drawFretboard ────────────────────────────────────────────────────────────
void GameWidget::drawFretboard(QPainter &p)
{
    if (perspectiveEnabled_) {
        int count = qMax(1, settings_.laneCount);

        // ── Lane polygons ──
        for (int i = 0; i < count; ++i) {
            float leftTop  = laneLeftEdge(i,   0.0f);
            float leftBot  = laneLeftEdge(i,   1.0f);
            float rightTop = laneLeftEdge(i+1, 0.0f);
            float rightBot = laneLeftEdge(i+1, 1.0f);
            float yTop     = screenY(0.0f);
            float yBot     = screenY(1.0f);

            QPolygonF poly;
            poly << QPointF(leftBot,  yBot)
                 << QPointF(rightBot, yBot)
                 << QPointF(rightTop, yTop)
                 << QPointF(leftTop,  yTop);

            // Gradient from dark-far to slightly lighter-near
            QLinearGradient laneBg(0, yTop, 0, yBot);
            QColor darkCol = (i % 2 == 0) ? QColor(14, 10, 28) : QColor(10, 7, 22);
            QColor nearCol = (i % 2 == 0) ? QColor(26, 18, 48) : QColor(20, 14, 38);
            laneBg.setColorAt(0.0, darkCol);
            laneBg.setColorAt(1.0, nearCol);
            p.setPen(Qt::NoPen);
            p.setBrush(laneBg);
            p.drawPolygon(poly);

            // Subtle color tint
            QColor tint = laneColors_[i % laneColors_.size()];
            tint.setAlpha(22);
            p.setBrush(tint);
            p.drawPolygon(poly);
        }

        // ── Fret lines (horizontal) ──
        int numFrets = 12;
        for (int f = 1; f < numFrets; ++f) {
            float t     = (float)f / numFrets;
            float left  = laneLeftEdge(0,     t);
            float right = laneLeftEdge(count, t);
            float y     = screenY(t);
            // Frets get brighter as they approach the player
            int alpha = 60 + (int)(t * 100);
            p.setPen(QPen(QColor(90, 70, 120, alpha), 1 + t * 1.5f));
            p.drawLine(QPointF(left, y), QPointF(right, y));
        }

        // ── Lane dividers (vertical perspective lines) ──
        for (int i = 0; i <= count; ++i) {
            QPointF topPt(laneLeftEdge(i, 0.0f), screenY(0.0f));
            QPointF botPt(laneLeftEdge(i, 1.0f), screenY(1.0f));
            bool isEdge = (i == 0 || i == count);
            QColor div = isEdge ? QColor(255, 107, 53, 220) : QColor(90, 70, 120, 180);
            p.setPen(QPen(div, isEdge ? 3 : 1.5f));
            p.drawLine(topPt, botPt);
        }

        // ── Far (horizon) edge line ──
        {
            float yTop  = screenY(0.0f);
            float left  = laneLeftEdge(0,     0.0f);
            float right = laneLeftEdge(count, 0.0f);
            // Glowing horizon bar
            for (int w = 8; w >= 2; w -= 2) {
                p.setPen(QPen(QColor(255, 107, 53, 30 + w * 10), w));
                p.drawLine(QPointF(left, yTop), QPointF(right, yTop));
            }
            p.setPen(QPen(QColor(255, 140, 60, 240), 2));
            p.drawLine(QPointF(left, yTop), QPointF(right, yTop));
        }

        // ── Dark area above the fretboard (sky) ──
        {
            float yTop = screenY(0.0f);
            QRectF sky(0, FB_TOP_MARGIN, width(), yTop - FB_TOP_MARGIN);
            QLinearGradient skyGrad(0, FB_TOP_MARGIN, 0, yTop);
            skyGrad.setColorAt(0.0, QColor(8, 5, 18, 0));
            skyGrad.setColorAt(1.0, QColor(8, 5, 18, 200));
            p.fillRect(sky, skyGrad);
        }

        // ── Hit zone shelf (near edge) ──
        float hitT   = getHitZoneT();
        float hitY   = screenY(hitT);
        float nearY  = screenY(1.0f);
        float leftN  = laneLeftEdge(0,     1.0f);
        float rightN = laneLeftEdge(count, 1.0f);
        QRectF shelf(leftN, hitY, rightN - leftN, nearY - hitY);
        p.fillRect(shelf, QColor(10, 6, 20, 210));

    } else {
        QRect fb      = getFretboardRect();
        int   count   = qMax(1, settings_.laneCount);
        float hitY    = getHitZoneY();

        for (int i = 0; i < count; ++i) {
            QRect lr = getLaneRect(i);
            QColor bg = (i % 2 == 0) ? QColor(22, 16, 40) : QColor(18, 12, 34);
            p.fillRect(lr, bg);
            QColor tint = laneColors_[i % laneColors_.size()];
            tint.setAlpha(18);
            p.fillRect(lr, tint);
        }

        p.setPen(QPen(QColor(70, 55, 90, 160), 1));
        int numFrets = 10;
        for (int f = 1; f < numFrets; ++f) {
            float t = (float)f / numFrets;
            float fy = fb.top() + t * (hitY - fb.top());
            p.drawLine(QPointF(fb.left(), fy), QPointF(fb.right(), fy));
        }

        for (int i = 0; i <= count; ++i) {
            float lx = fb.x() + i * LANE_WIDTH;
            QColor div = (i == 0 || i == count) ? QColor(255, 107, 53, 200) : QColor(80, 60, 100, 200);
            p.setPen(QPen(div, (i == 0 || i == count) ? 3 : 1));
            p.drawLine(QPointF(lx, fb.top()), QPointF(lx, fb.bottom()));
        }

        p.setPen(QPen(QColor(255, 107, 53), 3));
        p.drawLine(fb.topLeft(), fb.topRight());

        QRect shelf(fb.x(), (int)hitY, fb.width(), fb.bottom() - (int)hitY);
        p.fillRect(shelf, QColor(10, 6, 20, 200));
    }
}

// ─── drawNotes ────────────────────────────────────────────────────────────────
void GameWidget::drawNotes(QPainter &p)
{
    for (const GameNote &note : activeNotes_) {
        if (note.hit) continue;

        if (perspectiveEnabled_) {
            float t = note.isHolding ? getHitZoneT() : note.tProgress;
            float cx = screenX(note.lane, t);
            float cy = screenY(t);
            float scale = getScale(t);
            float radius = NOTE_RADIUS * scale;
            QColor col = note.missed ? QColor(90, 90, 90) : note.color;

            if (note.isHold && note.holdLength > 0.f) {
                float tailTopT    = t - note.holdLength;
                float tailBottomT = t;
                if (tailTopT < 0.0f) tailTopT = 0.0f;
                if (tailBottomT > 1.0f) tailBottomT = 1.0f;
                if (tailTopT < tailBottomT) {
                    float yTop = screenY(tailTopT);
                    float yBot = screenY(tailBottomT);

                    static const float HOLD_TAIL_WIDTH = 22.f;
                    float scaleTop    = getScale(tailTopT);
                    float scaleBottom = getScale(tailBottomT);
                    float halfWTop    = (HOLD_TAIL_WIDTH * 0.5f) * scaleTop;
                    float halfWBottom = (HOLD_TAIL_WIDTH * 0.5f) * scaleBottom;

                    float cxTop    = screenX(note.lane, tailTopT);
                    float cxBottom = screenX(note.lane, tailBottomT);

                    // Build a rounded trapezoid path:
                    // straight sides, rounded cap at the far (top) end.
                    float capR = halfWTop; // semicircle radius at far end
                    QPainterPath tailPath;
                    tailPath.moveTo(cxBottom - halfWBottom, yBot);
                    tailPath.lineTo(cxTop    - halfWTop,    yTop + capR);
                    // rounded far cap
                    tailPath.arcTo(QRectF(cxTop - halfWTop, yTop, halfWTop * 2.f, capR * 2.f),
                                   180, -180);
                    tailPath.lineTo(cxBottom + halfWBottom, yBot);
                    tailPath.closeSubpath();

                    QLinearGradient tg(cxBottom, yTop, cxBottom, yBot);
                    tg.setColorAt(0.0, col.darker(160));
                    tg.setColorAt(1.0, col);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QBrush(tg));
                    p.drawPath(tailPath);
                }
            }

            if (note.isStar && !note.missed) {
                const float outerR = radius + 10.f * scale;
                const float innerR = outerR * 0.42f;
                const float cornerRoundness = 0.32f;

                auto makeRoundedStar = [&](float cx, float cy, float outR, float inR, float roundness) {
                    QPainterPath path;
                    QVector<QPointF> points;
                    for (int k = 0; k < 10; ++k) {
                        float angle = qDegreesToRadians(k * 36.f - 90.f);
                        float r = (k % 2 == 0) ? outR : inR;
                        points.append(QPointF(cx + r * qCos(angle), cy + r * qSin(angle)));
                    }
                    for (int i = 0; i < points.size(); ++i) {
                        QPointF p0 = points[(i - 1 + points.size()) % points.size()];
                        QPointF p1 = points[i];
                        QPointF p2 = points[(i + 1) % points.size()];
                        QPointF v1 = p1 - p0;
                        QPointF v2 = p2 - p1;
                        float len1 = sqrt(QPointF::dotProduct(v1, v1));
                        float len2 = sqrt(QPointF::dotProduct(v2, v2));
                        if (len1 > 0 && len2 > 0) {
                            QPointF dir1 = v1 / len1;
                            QPointF dir2 = v2 / len2;
                            float cornerRadius = qMin(len1, len2) * roundness;
                            QPointF cp1 = p1 - dir1 * cornerRadius;
                            QPointF cp2 = p1 + dir2 * cornerRadius;
                            if (i == 0) path.moveTo(cp1);
                            else path.lineTo(cp1);
                            QPointF ctrl1 = p1 - dir1 * cornerRadius * 0.55f;
                            QPointF ctrl2 = p1 + dir2 * cornerRadius * 0.55f;
                            path.cubicTo(ctrl1, ctrl2, cp2);
                        }
                    }
                    path.closeSubpath();
                    return path;
                };

                QRadialGradient ambientGlow(cx, cy, outerR * 2.4f);
                ambientGlow.setColorAt(0.0f, QColor(255, 220, 50, 70));
                ambientGlow.setColorAt(1.0f, Qt::transparent);
                p.setPen(Qt::NoPen);
                p.setBrush(ambientGlow);
                p.drawEllipse(QPointF(cx, cy), outerR * 2.4f, outerR * 2.4f);

                p.setBrush(QColor(60, 25, 0, 100));
                p.drawPath(makeRoundedStar(cx + 2.f, cy + 4.f, outerR, innerR, cornerRoundness));

                QRadialGradient sideGrad(cx + outerR * 0.3f, cy + outerR * 0.3f, outerR * 1.15f);
                sideGrad.setColorAt(0.0f, QColor(210, 110,  0));
                sideGrad.setColorAt(1.0f, QColor(110,  45,  0));
                p.setBrush(sideGrad);
                p.setPen(Qt::NoPen);
                p.drawPath(makeRoundedStar(cx, cy, outerR, innerR, cornerRoundness));

                const float topScale = 0.88f;
                const float dx = -1.8f, dy = -2.5f;
                QRadialGradient topGrad(cx + dx - outerR * 0.2f, cy + dy - outerR * 0.2f, outerR * topScale);
                topGrad.setColorAt(0.00f, QColor(255, 255, 220));
                topGrad.setColorAt(0.25f, QColor(255, 240,  70));
                topGrad.setColorAt(0.60f, QColor(255, 175,  15));
                topGrad.setColorAt(1.00f, QColor(210, 130,   0));
                p.setBrush(QBrush(topGrad));
                p.setPen(QPen(QColor(160, 85, 0, 140), 0.8f));
                p.drawPath(makeRoundedStar(cx + dx, cy + dy, outerR * topScale, innerR * topScale, cornerRoundness));

                QRadialGradient specGrad(cx + dx - outerR * 0.22f, cy + dy - outerR * 0.32f, outerR * 0.35f);
                specGrad.setColorAt(0.0f, QColor(255, 255, 255, 140));
                specGrad.setColorAt(1.0f, Qt::transparent);
                p.setBrush(specGrad);
                p.setPen(Qt::NoPen);
                p.drawEllipse(QPointF(cx + dx - outerR * 0.22f, cy + dy - outerR * 0.32f),
                              outerR * 0.32f, outerR * 0.24f);
            } else {
                QRadialGradient glow(QPointF(cx, cy), radius * 2.4f);
                QColor gc = col; gc.setAlpha(note.missed ? 40 : 90);
                glow.setColorAt(0.0, gc);
                glow.setColorAt(1.0, Qt::transparent);
                p.setPen(Qt::NoPen);
                p.setBrush(QBrush(glow));
                p.drawEllipse(QPointF(cx, cy), radius * 2.4f, radius * 2.4f);

                QRadialGradient body(QPointF(cx - radius * 0.3f, cy - radius * 0.3f), radius * 1.3f);
                body.setColorAt(0.0, col.lighter(170));
                body.setColorAt(1.0, col.darker(130));
                p.setBrush(QBrush(body));
                p.setPen(QPen(col.darker(160), 2));
                p.drawEllipse(QPointF(cx, cy), radius, radius);

                if (!note.missed) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QBrush(QColor(255, 255, 255, 90)));
                    p.drawEllipse(QPointF(cx - radius * 0.28f, cy - radius * 0.32f),
                                  radius * 0.38f, radius * 0.32f);
                }
            }

            if (note.isHold && !note.missed) {
                QColor ringCol = note.color.lighter(180);
                ringCol.setAlpha(220);
                p.setPen(QPen(ringCol, 2.5f, Qt::SolidLine));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(QPointF(cx, cy), radius + 5.f * scale, radius + 5.f * scale);
                ringCol.setAlpha(100);
                p.setPen(QPen(ringCol, 1.5f, Qt::DotLine));
                p.drawEllipse(QPointF(cx, cy), radius + 9.f * scale, radius + 9.f * scale);
            }
        } else {
            float hitY = getHitZoneY();
            QRect  lr = getLaneRect(note.lane);
            float  cx = lr.center().x();
            float  cy = note.isHolding ? hitY : note.y;
            QColor col = note.missed ? QColor(90, 90, 90) : note.color;

            if (note.isHold && note.holdLength > 0.f) {
                float tailTop    = note.isHolding ? (hitY - note.holdLength) : (cy - note.holdLength);
                float tailBottom = cy;
                if (tailTop < tailBottom) {
                    QRectF tail(cx - 11, tailTop, 22, tailBottom - tailTop);
                    QLinearGradient tg(cx, tailTop, cx, tailBottom);
                    tg.setColorAt(0.0, col.darker(160));
                    tg.setColorAt(1.0, col);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QBrush(tg));
                    p.drawRoundedRect(tail, 9, 9);
                }
            }

            if (note.isStar && !note.missed) {
                const float outerR = NOTE_RADIUS + 10.f;
                const float innerR = outerR * 0.42f;
                const float cornerRoundness = 0.32f;

                auto makeRoundedStar = [&](float cx, float cy, float outR, float inR, float roundness) {
                    QPainterPath path;
                    QVector<QPointF> points;
                    for (int k = 0; k < 10; ++k) {
                        float angle = qDegreesToRadians(k * 36.f - 90.f);
                        float r = (k % 2 == 0) ? outR : inR;
                        points.append(QPointF(cx + r * qCos(angle), cy + r * qSin(angle)));
                    }
                    for (int i = 0; i < points.size(); ++i) {
                        QPointF p0 = points[(i - 1 + points.size()) % points.size()];
                        QPointF p1 = points[i];
                        QPointF p2 = points[(i + 1) % points.size()];
                        QPointF v1 = p1 - p0;
                        QPointF v2 = p2 - p1;
                        float len1 = sqrt(QPointF::dotProduct(v1, v1));
                        float len2 = sqrt(QPointF::dotProduct(v2, v2));
                        if (len1 > 0 && len2 > 0) {
                            QPointF dir1 = v1 / len1;
                            QPointF dir2 = v2 / len2;
                            float cornerRadius = qMin(len1, len2) * roundness;
                            QPointF cp1 = p1 - dir1 * cornerRadius;
                            QPointF cp2 = p1 + dir2 * cornerRadius;
                            if (i == 0) path.moveTo(cp1);
                            else path.lineTo(cp1);
                            QPointF ctrl1 = p1 - dir1 * cornerRadius * 0.55f;
                            QPointF ctrl2 = p1 + dir2 * cornerRadius * 0.55f;
                            path.cubicTo(ctrl1, ctrl2, cp2);
                        }
                    }
                    path.closeSubpath();
                    return path;
                };

                QRadialGradient ambientGlow(cx, cy, outerR * 2.4f);
                ambientGlow.setColorAt(0.0f, QColor(255, 220, 50, 70));
                ambientGlow.setColorAt(1.0f, Qt::transparent);
                p.setPen(Qt::NoPen);
                p.setBrush(ambientGlow);
                p.drawEllipse(QPointF(cx, cy), outerR * 2.4f, outerR * 2.4f);

                p.setBrush(QColor(60, 25, 0, 100));
                p.drawPath(makeRoundedStar(cx + 2.f, cy + 4.f, outerR, innerR, cornerRoundness));

                QRadialGradient sideGrad(cx + outerR * 0.3f, cy + outerR * 0.3f, outerR * 1.15f);
                sideGrad.setColorAt(0.0f, QColor(210, 110,  0));
                sideGrad.setColorAt(1.0f, QColor(110,  45,  0));
                p.setBrush(sideGrad);
                p.setPen(Qt::NoPen);
                p.drawPath(makeRoundedStar(cx, cy, outerR, innerR, cornerRoundness));

                const float topScale = 0.88f;
                const float dx = -1.8f, dy = -2.5f;
                QRadialGradient topGrad(cx + dx - outerR * 0.2f, cy + dy - outerR * 0.2f, outerR * topScale);
                topGrad.setColorAt(0.00f, QColor(255, 255, 220));
                topGrad.setColorAt(0.25f, QColor(255, 240,  70));
                topGrad.setColorAt(0.60f, QColor(255, 175,  15));
                topGrad.setColorAt(1.00f, QColor(210, 130,   0));
                p.setBrush(QBrush(topGrad));
                p.setPen(QPen(QColor(160, 85, 0, 140), 0.8f));
                p.drawPath(makeRoundedStar(cx + dx, cy + dy, outerR * topScale, innerR * topScale, cornerRoundness));

                QRadialGradient specGrad(cx + dx - outerR * 0.22f, cy + dy - outerR * 0.32f, outerR * 0.35f);
                specGrad.setColorAt(0.0f, QColor(255, 255, 255, 140));
                specGrad.setColorAt(1.0f, Qt::transparent);
                p.setBrush(specGrad);
                p.setPen(Qt::NoPen);
                p.drawEllipse(QPointF(cx + dx - outerR * 0.22f, cy + dy - outerR * 0.32f),
                              outerR * 0.32f, outerR * 0.24f);
            } else {
                QRadialGradient glow(QPointF(cx, cy), NOTE_RADIUS * 2.4f);
                QColor gc = col; gc.setAlpha(note.missed ? 40 : 90);
                glow.setColorAt(0.0, gc);
                glow.setColorAt(1.0, Qt::transparent);
                p.setPen(Qt::NoPen);
                p.setBrush(QBrush(glow));
                p.drawEllipse(QPointF(cx, cy), NOTE_RADIUS * 2.4f, NOTE_RADIUS * 2.4f);

                QRadialGradient body(QPointF(cx - NOTE_RADIUS * 0.3f, cy - NOTE_RADIUS * 0.3f),
                                     NOTE_RADIUS * 1.3f);
                body.setColorAt(0.0, col.lighter(170));
                body.setColorAt(1.0, col.darker(130));
                p.setBrush(QBrush(body));
                p.setPen(QPen(col.darker(160), 2));
                p.drawEllipse(QPointF(cx, cy), (float)NOTE_RADIUS, (float)NOTE_RADIUS);

                if (!note.missed) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QBrush(QColor(255, 255, 255, 90)));
                    p.drawEllipse(QPointF(cx - NOTE_RADIUS * 0.28f, cy - NOTE_RADIUS * 0.32f),
                                  NOTE_RADIUS * 0.38f, NOTE_RADIUS * 0.32f);
                }
            }

            if (note.isHold && !note.missed) {
                QColor ringCol = note.color.lighter(180);
                ringCol.setAlpha(220);
                p.setPen(QPen(ringCol, 2.5f, Qt::SolidLine));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(QPointF(cx, cy), NOTE_RADIUS + 5.f, NOTE_RADIUS + 5.f);
                ringCol.setAlpha(100);
                p.setPen(QPen(ringCol, 1.5f, Qt::DotLine));
                p.drawEllipse(QPointF(cx, cy), NOTE_RADIUS + 9.f, NOTE_RADIUS + 9.f);
            }
        }
    }
}

// ─── drawHitZone ──────────────────────────────────────────────────────────────
void GameWidget::drawHitZone(QPainter &p)
{
    if (perspectiveEnabled_) {
        float hitT  = getHitZoneT();
        float hitY  = screenY(hitT);
        float left  = laneLeftEdge(0, hitT);
        float right = laneLeftEdge(settings_.laneCount, hitT);
        int   count = qMax(1, settings_.laneCount);

        for (int t = 10; t >= 2; t -= 2) {
            int a = (12 - t) * 18;
            p.setPen(QPen(QColor(255, 200, 50, a), t));
            p.drawLine(QPointF(left, hitY), QPointF(right, hitY));
        }
        p.setPen(QPen(QColor(255, 215, 0, 220), 2));
        p.drawLine(QPointF(left, hitY), QPointF(right, hitY));

        for (int i = 0; i < count; ++i) {
            float cx      = screenX(i, hitT);
            bool  pressed = lanePressed_.value(i, false);
            float pressOffset = lanePressAnim_.value(i, 0.0f);
            float scale   = getScale(hitT);
            float baseR   = (NOTE_RADIUS + 5.f) * scale;
            float r       = baseR * (1.0f + pressOffset / 30.0f);
            float cy      = hitY + pressOffset;

            QColor col    = laneColors_[i % laneColors_.size()];

            if (pressed || pressOffset > 0.01f) {
                QRadialGradient pg(QPointF(cx, cy), r * 2.5f);
                QColor gc = col; gc.setAlpha(130);
                pg.setColorAt(0.0, gc);
                pg.setColorAt(1.0, Qt::transparent);
                p.setPen(Qt::NoPen);
                p.setBrush(QBrush(pg));
                p.drawEllipse(QPointF(cx, cy), r * 2.5f, r * 2.5f);
            }

            p.setPen(QPen(pressed ? QColor(255, 215, 0) : col.darker(150), 3));
            p.setBrush(pressed ? col.lighter(130) : col.darker(180));
            p.drawEllipse(QPointF(cx, cy), r, r);

            p.setPen(Qt::NoPen);
            p.setBrush(pressed ? col.lighter(200) : col.darker(120));
            p.drawEllipse(QPointF(cx, cy), r * 0.4f, r * 0.4f);
        }
    } else {
        QRect  fb    = getFretboardRect();
        float  hitY  = getHitZoneY();
        int    count = qMax(1, settings_.laneCount);

        for (int t = 10; t >= 2; t -= 2) {
            int a = (12 - t) * 18;
            p.setPen(QPen(QColor(255, 200, 50, a), t));
            p.drawLine(QPointF(fb.left(), hitY), QPointF(fb.right(), hitY));
        }
        p.setPen(QPen(QColor(255, 215, 0, 220), 2));
        p.drawLine(QPointF(fb.left(), hitY), QPointF(fb.right(), hitY));

        for (int i = 0; i < count; ++i) {
            QRect  lr      = getLaneRect(i);
            float  cx      = lr.center().x();
            bool   pressed = lanePressed_.value(i, false);
            QColor col     = laneColors_[i % laneColors_.size()];

            if (pressed) {
                QRadialGradient pg(QPointF(cx, hitY), NOTE_RADIUS * 3.f);
                QColor gc = col; gc.setAlpha(130);
                pg.setColorAt(0.0, gc);
                pg.setColorAt(1.0, Qt::transparent);
                p.setPen(Qt::NoPen);
                p.setBrush(QBrush(pg));
                p.drawEllipse(QPointF(cx, hitY), NOTE_RADIUS * 3.f, NOTE_RADIUS * 3.f);
            }

            float r = NOTE_RADIUS + 5.f;
            p.setPen(QPen(pressed ? QColor(255, 215, 0) : col.darker(150), 3));
            p.setBrush(pressed ? col.lighter(130) : col.darker(180));
            p.drawEllipse(QPointF(cx, hitY), r, r);

            p.setPen(Qt::NoPen);
            p.setBrush(pressed ? col.lighter(200) : col.darker(120));
            p.drawEllipse(QPointF(cx, hitY), r * 0.4f, r * 0.4f);
        }
    }
}

// ─── drawButtons ─────────────────────────────────────────────────────────────
void GameWidget::drawButtons(QPainter &p)
{
    if (perspectiveEnabled_) {
        float hitT = getHitZoneT();
        float hitY = screenY(hitT);
        int   count = qMax(1, settings_.laneCount);

        for (int i = 0; i < count; ++i) {
            float cx     = screenX(i, hitT);
            float scale  = getScale(hitT);
            float radius = (NOTE_RADIUS + 5.f) * scale * (1.0f + lanePressAnim_.value(i)/30.0f);
            float ly     = hitY + lanePressAnim_.value(i, 0.0f) + radius + 22.f;

            int     keyCode = settings_.keyMapping.value(i, 0);
            QString keyName = QKeySequence(keyCode).toString().toUpper();
            bool    pressed = lanePressed_.value(i, false);
            QColor  col     = pressed ? QColor(255, 215, 0) : QColor(180, 170, 200);

            p.setPen(QPen(col));
            p.setFont(QFont("Arial", 13, QFont::Bold));
            p.drawText(QRectF(cx - 22, ly, 44, 26), Qt::AlignCenter, keyName);
        }
    } else {
        float hitY = getHitZoneY();
        int   count = qMax(1, settings_.laneCount);

        for (int i = 0; i < count; ++i) {
            QRect lr = getLaneRect(i);
            float cx = lr.center().x();
            float ly = hitY + NOTE_RADIUS + 22.f;

            int     keyCode = settings_.keyMapping.value(i, 0);
            QString keyName = QKeySequence(keyCode).toString().toUpper();
            bool    pressed = lanePressed_.value(i, false);
            QColor  col     = pressed ? QColor(255, 215, 0) : QColor(180, 170, 200);

            p.setPen(QPen(col));
            p.setFont(QFont("Arial", 13, QFont::Bold));
            p.drawText(QRectF(cx - 22, ly, 44, 26), Qt::AlignCenter, keyName);
        }
    }
}

// ─── drawHitEffects ───────────────────────────────────────────────────────────
void GameWidget::drawHitEffects(QPainter &p)
{
    for (const HitEffect &e : hitEffects_) {
        QColor col = e.color;
        col.setAlpha((int)e.alpha);
        p.setPen(col);
        int sz = (e.text == "PERFECT!") ? 20 : (e.text == "MISS" ? 16 : 17);
        p.setFont(QFont("Arial", sz, QFont::Bold));
        p.drawText(QRectF(e.x - 70, e.y - 16, 140, 34), Qt::AlignCenter, e.text);
    }
}

// ─── drawPauseOverlay ─────────────────────────────────────────────────────────
void GameWidget::drawPauseOverlay(QPainter &p)
{
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(0, 0, 8, 165));

    QRadialGradient vig(width() / 2.0, height() / 2.0, qMax(width(), height()) * 0.65);
    vig.setColorAt(0.30, Qt::transparent);
    vig.setColorAt(1.00, QColor(0, 0, 0, 140));
    p.fillRect(rect(), vig);

    const int   panW = 360;
    const int   panH = 190;
    const float panX = (width()  - panW) / 2.f;
    const float panY = (height() - panH) / 2.f;
    QRectF panel(panX, panY, panW, panH);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRoundedRect(panel.adjusted(5, 8, 5, 8), 22, 22);

    QLinearGradient panGrad(panX, panY, panX, panY + panH);
    panGrad.setColorAt(0.0, QColor(22, 14, 46, 245));
    panGrad.setColorAt(1.0, QColor(12,  7, 28, 245));
    p.setBrush(panGrad);
    p.setPen(QPen(QColor(255, 107, 53, 45), 1));
    p.drawRoundedRect(panel, 22, 22);

    auto goldLine = [&](QLineF line) {
        QLinearGradient g(line.p1(), line.p2());
        g.setColorAt(0.00, Qt::transparent);
        g.setColorAt(0.15, QColor(255, 165, 30, 190));
        g.setColorAt(0.50, QColor(255, 215,  0, 255));
        g.setColorAt(0.85, QColor(255, 165, 30, 190));
        g.setColorAt(1.00, Qt::transparent);
        p.setPen(QPen(QBrush(g), 1.8f));
        p.drawLine(line);
    };
    goldLine(QLineF(panX + 24, panY,        panX + panW - 24, panY));
    goldLine(QLineF(panX + 24, panY + panH, panX + panW - 24, panY + panH));

    const float barW  = 10.f, barH = 34.f, barGap = 12.f;
    const float barX  = panX + panW / 2.f - barGap / 2.f - barW;
    const float barY0 = panY + 26.f;

    for (int r = 16; r >= 4; r -= 4) {
        int a = (18 - r) * 8;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 200, 30, a));
        float rh = r / 2.f;
        p.drawRoundedRect(QRectF(barX - rh, barY0 - rh, barW + r, barH + r), 4, 4);
        p.drawRoundedRect(QRectF(barX + barW + barGap - rh, barY0 - rh, barW + r, barH + r), 4, 4);
    }

    QLinearGradient barGrad(barX, barY0, barX, barY0 + barH);
    barGrad.setColorAt(0.0, QColor(255, 240, 120));
    barGrad.setColorAt(1.0, QColor(200, 140,  10));
    p.setPen(Qt::NoPen);
    p.setBrush(barGrad);
    p.drawRoundedRect(QRectF(barX,                  barY0, barW, barH), 4, 4);
    p.drawRoundedRect(QRectF(barX + barW + barGap,  barY0, barW, barH), 4, 4);

    QFont titleFont;
    titleFont.setFamily("Arial Black");
    titleFont.setPixelSize(46);
    titleFont.setWeight(QFont::Black);

    QFontMetrics fm(titleFont);
    const QString pauseTxt = "PAUSED";
    const float   textW = fm.horizontalAdvance(pauseTxt);
    const float   textX = panX + (panW - textW) / 2.f;
    const float   textY = barY0 + barH + fm.ascent() + 12.f;

    QPainterPath textPath;
    textPath.addText(QPointF(textX, textY), titleFont, pauseTxt);

    for (int r = 14; r >= 2; r -= 4) {
        int a = 8 + (14 - r) * 3;
        p.setPen(QPen(QColor(255, 120, 20, a), r));
        p.setBrush(Qt::NoBrush);
        p.drawPath(textPath);
    }

    QLinearGradient textGrad(textX, textY - fm.ascent(), textX, textY + fm.descent());
    textGrad.setColorAt(0.00, QColor(255, 255, 215));
    textGrad.setColorAt(0.22, QColor(255, 240,  75));
    textGrad.setColorAt(0.60, QColor(255, 160,  10));
    textGrad.setColorAt(1.00, QColor(180,  75,   0));
    p.setPen(QPen(QColor(100, 45, 0, 160), 0.8f));
    p.setBrush(QBrush(textGrad));
    p.drawPath(textPath);

    QLinearGradient spec(textX, textY - fm.ascent(), textX, textY - fm.ascent() * 0.55f);
    spec.setColorAt(0.0, QColor(255, 255, 255, 100));
    spec.setColorAt(1.0, Qt::transparent);
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(spec));
    p.drawPath(textPath);
}

// ─── drawFinishOverlay ───────────────────────────────────────────────────────
void GameWidget::drawFinishOverlay(QPainter &p)
{
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(0, 0, 8, 170));

    QRadialGradient vig(width() / 2.0, height() / 2.0, qMax(width(), height()) * 0.65);
    vig.setColorAt(0.30, Qt::transparent);
    vig.setColorAt(1.00, QColor(0, 0, 0, 150));
    p.fillRect(rect(), vig);

    const int   panW = 540;
    const int   panH = 300;
    const float panX = (width()  - panW) / 2.f;
    const float panY = (height() - panH) / 2.f;
    QRectF panel(panX, panY, panW, panH);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 80));
    p.drawRoundedRect(panel.adjusted(6, 10, 6, 10), 24, 24);

    QLinearGradient panGrad(panX, panY, panX, panY + panH);
    panGrad.setColorAt(0.0, QColor(22, 14, 46, 250));
    panGrad.setColorAt(1.0, QColor(12,  7, 28, 250));
    p.setBrush(panGrad);
    p.setPen(QPen(QColor(255, 107, 53, 50), 1.5));
    p.drawRoundedRect(panel, 24, 24);

    auto goldLine = [&](QLineF line) {
        QLinearGradient g(line.p1(), line.p2());
        g.setColorAt(0.00, Qt::transparent);
        g.setColorAt(0.15, QColor(255, 165, 30, 200));
        g.setColorAt(0.50, QColor(255, 215,  0, 255));
        g.setColorAt(0.85, QColor(255, 165, 30, 200));
        g.setColorAt(1.00, Qt::transparent);
        p.setPen(QPen(QBrush(g), 2));
        p.drawLine(line);
    };
    goldLine(QLineF(panX + 30, panY + 2,        panX + panW - 30, panY + 2));
    goldLine(QLineF(panX + 30, panY + panH - 2, panX + panW - 30, panY + panH - 2));

    QFont titleFont;
    titleFont.setFamily("Arial Black");
    titleFont.setPixelSize(36);
    titleFont.setWeight(QFont::Black);

    QFontMetrics fm(titleFont);
    const QString titleTxt = "LEVEL COMPLETE!";
    const float   textW = fm.horizontalAdvance(titleTxt);
    const float   textX = panX + (panW - textW) / 2.f;
    const float   textY = panY + 42;

    for (int r = 12; r >= 2; r -= 3) {
        int a = 8 + (12 - r) * 3;
        p.setPen(QPen(QColor(255, 180, 20, a), r));
        p.setBrush(Qt::NoBrush);
        p.setFont(titleFont);
        p.drawText(QPointF(textX, textY), titleTxt);
    }

    QLinearGradient textGrad(textX, textY - fm.ascent(), textX, textY + fm.descent());
    textGrad.setColorAt(0.00, QColor(255, 255, 220));
    textGrad.setColorAt(0.25, QColor(255, 240,  80));
    textGrad.setColorAt(0.60, QColor(255, 170,  20));
    textGrad.setColorAt(1.00, QColor(200, 100,   0));
    p.setPen(QPen(QColor(80, 30, 0, 160), 1));
    p.setFont(titleFont);
    p.setBrush(QBrush(textGrad));
    p.drawText(QPointF(textX, textY), titleTxt);

    QLinearGradient spec(textX, textY - fm.ascent(), textX, textY - fm.ascent() * 0.4f);
    spec.setColorAt(0.0, QColor(255, 255, 255, 120));
    spec.setColorAt(1.0, Qt::transparent);
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(spec));
    p.drawText(QPointF(textX, textY), titleTxt);
}

// ─── Countdown & Music ───────────────────────────────────────────────────────
void GameWidget::startCountdown()
{
    countdownValue_ = 3;
    countdownLabel_->setText("3");
    updateLayout();
    countdownLabel_->raise();
    countdownLabel_->show();
    countdownTimer_->start();
}

void GameWidget::onCountdownTick()
{
    countdownValue_--;
    if (countdownValue_ > 0) {
        countdownLabel_->setText(QString::number(countdownValue_));
        countdownLabel_->raise();
    } else if (countdownValue_ == 0) {
        countdownLabel_->setText("GO!");
        countdownLabel_->raise();
        QTimer::singleShot(800, this, [this]() {
            countdownLabel_->hide();
            countdownTimer_->stop();
            startMusicAndGame();
        });
    }
}

void GameWidget::onClockTick()
{
    if (!isRunning_ || isPaused_ || isFinished_) return;

    elapsedSec_++;

    // Если длительность ещё не пришла — пробуем взять из плеера напрямую
    if (songDurationSec_ == 0) {
        qint64 dur = mediaPlayer_->duration();
        if (dur > 0)
            songDurationSec_ = static_cast<int>(dur / 1000);
    }

    int remaining = (songDurationSec_ > 0)
                    ? qMax(0, songDurationSec_ - elapsedSec_)
                    : -1;

    if (remaining >= 0) {
        int m = remaining / 60;
        int s = remaining % 60;

        // Цвет меняется: белый → жёлтый → красный в последние 10 сек
        QString color = "#A0C8FF";
        if (remaining <= 10)  color = "#FF4444";
        else if (remaining <= 30) color = "#FFD700";

        timeLabel_->setStyleSheet(QString(
            "QLabel { color:%1; font-size:16px; font-weight:bold;"
            " background:rgba(0,0,0,150); padding:5px 12px; border-radius:8px; }")
            .arg(color));

        timeLabel_->setText(QString("\u23f1 %1:%2")
            .arg(m)
            .arg(s, 2, 10, QChar('0')));

        if (remaining == 0) {
            clockTimer_->stop();
            showFinishOverlay();
        }
    }
}

void GameWidget::startMusicAndGame()
{
    QString filePath = songFileMap_.value(currentSong_);
    if (!filePath.isEmpty() && QFile::exists(filePath)) {
        mediaPlayer_->setSource(QUrl::fromLocalFile(filePath));
        mediaPlayer_->play();
    }

    // ── Длительность песни — получаем после начала воспроизведения ──
    // QMediaPlayer даёт duration() в мс, но может быть 0 сразу после play().
    // Используем connect на durationChanged чтобы поймать реальное значение.
    connect(mediaPlayer_, &QMediaPlayer::durationChanged, this,
            [this](qint64 durationMs) {
                if (durationMs > 0 && songDurationSec_ == 0) {
                    songDurationSec_ = static_cast<int>(durationMs / 1000);
                }
            }, Qt::SingleShotConnection);

    elapsedSec_ = 0;
    clockTimer_->start(1000);
    timeLabel_->show();

    // ── Интервал спавна из BPM ──────────────────────────────────────────────
    int bpm    = songBpmMap_.value(currentSong_, 120);
    int beatMs = 60000 / bpm;

    int spawnMs = 0;
    switch (difficulty_) {
        case 0: settings_.noteSpeed = 4; spawnMs = beatMs * 2; break;
        case 1: settings_.noteSpeed = 6; spawnMs = beatMs;     break;
        case 2: settings_.noteSpeed = 9; spawnMs = beatMs / 2; break;
        default: settings_.noteSpeed = 6; spawnMs = beatMs;    break;
    }

    spawnTimer_->start(spawnMs);
    gameTimer_->start(16);
}

void GameWidget::onMediaStatusChanged(QMediaPlayer::MediaStatus status)
{
    if (status == QMediaPlayer::EndOfMedia) {
        showFinishOverlay();
    }
}