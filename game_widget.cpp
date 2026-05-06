#include "game_widget.h"
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPen>
#include <QDebug>
#include <QtMath>
#include <QJsonArray>
#include <QPainterPath>
#include <QFontMetrics>

// ─── Game Constants ───────────────────────────────────────────────────────────
static const int   LANE_WIDTH           = 90;   // pixels per lane column
static const int   FB_TOP_MARGIN        = 90;   // pixels reserved for HUD
static const int   FB_BOT_MARGIN        = 20;   // bottom padding
static const int   HIT_ZONE_OFFSET      = 90;   // px above fretboard bottom
static const int   NOTE_RADIUS          = 24;   // note circle radius
static const float PERFECT_WIN          = 22.f; // px tolerance for "Perfect"
static const float GOOD_WIN             = 50.f; // px tolerance for "Good"
static const int   EFFECT_LIFETIME      = 55;   // frames the hit text lives

// ─── Constructor / Destructor ─────────────────────────────────────────────────
GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent)
    , gameTimer_(new QTimer(this))
    , spawnTimer_(new QTimer(this))
    , score_(0), combo_(0), maxCombo_(0)
    , misses_(0), perfectHits_(0)
    , isPaused_(false), isRunning_(false)
    , difficulty_(1)
{
    setFocusPolicy(Qt::StrongFocus);
    setStyleSheet("background-color: #080510;");

    laneColors_ = {
        QColor(255,  70,  70),   // Red
        QColor( 60, 220,  60),   // Green
        QColor( 70, 130, 255),   // Blue
        QColor(255, 215,   0),   // Yellow
        QColor(200,  60, 255)    // Purple
    };

    // ── HUD labels ──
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

    connect(backButton_,  &QPushButton::clicked, this, [this]{ stopGame(); emit backToMenu(); });
    connect(pauseButton_, &QPushButton::clicked, this, [this]{
        isPaused_ ? resumeGame() : pauseGame();
    });
    connect(gameTimer_,  &QTimer::timeout, this, &GameWidget::updateGame);
    connect(spawnTimer_, &QTimer::timeout, this, &GameWidget::spawnNote);

    loadSettings();
}

GameWidget::~GameWidget() { saveSettings(); }

// ─── Public control ───────────────────────────────────────────────────────────
void GameWidget::startGame(const QString &song, int difficulty,
                            const QString &playerName)
{
    isRunning_ = true;
    isPaused_  = false;
    score_ = combo_ = maxCombo_ = misses_ = perfectHits_ = 0;
    activeNotes_.clear();
    hitEffects_.clear();
    lanePressed_.clear();

    currentSong_ = song;
    difficulty_  = difficulty;
    playerName_  = playerName;

    songLabel_->setText(song + "  \u2022  " + playerName);
    multiplierLabel_->hide();
    updateScore();

    // Difficulty → speed & spawn rate
    switch (difficulty) {
        case 0: settings_.noteSpeed = 4; spawnTimer_->start(1100); break;
        case 1: settings_.noteSpeed = 6; spawnTimer_->start(750);  break;
        case 2: settings_.noteSpeed = 9; spawnTimer_->start(480);  break;
        default: settings_.noteSpeed = 6; spawnTimer_->start(750); break;
    }

    gameTimer_->start(16);  // ~60 FPS
    setFocus();
}

void GameWidget::stopGame()
{
    if (!isRunning_) return;
    isRunning_ = false;
    gameTimer_->stop();
    spawnTimer_->stop();
    activeNotes_.clear();
    hitEffects_.clear();
    emit gameFinished(score_, maxCombo_, perfectHits_, currentSong_, difficulty_);
}

void GameWidget::pauseGame()
{
    if (!isRunning_) return;
    isPaused_ = true;
    gameTimer_->stop();
    spawnTimer_->stop();
    pauseButton_->setText("\u25b6 Resume");
    update();
}

void GameWidget::resumeGame()
{
    if (!isRunning_) return;
    isPaused_ = false;
    pauseButton_->setText("\u23f8 Pause");
    gameTimer_->start(16);
    switch (difficulty_) {
        case 0: spawnTimer_->start(1100); break;
        case 1: spawnTimer_->start(750);  break;
        case 2: spawnTimer_->start(480);  break;
        default: spawnTimer_->start(750); break;
    }
    setFocus();
    update();
}

// ─── Settings I/O ────────────────────────────────────────────────────────────
void GameWidget::loadSettings()
{
    // Defaults first
    settings_.laneCount     = 5;
    settings_.noteSpeed     = 6;
    settings_.spawnInterval = 800;
    settings_.keyMapping[0] = Qt::Key_A;
    settings_.keyMapping[1] = Qt::Key_S;
    settings_.keyMapping[2] = Qt::Key_D;
    settings_.keyMapping[3] = Qt::Key_F;
    settings_.keyMapping[4] = Qt::Key_G;

    QFile file(QDir::home().filePath(".guitar_hero_game.json"));
    if (!file.open(QIODevice::ReadOnly)) return;

    QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    settings_.laneCount     = obj["laneCount"].toInt(5);
    settings_.spawnInterval = obj["spawnInterval"].toInt(800);

    QJsonObject keysObj = obj["keyMappings"].toObject();
    if (!keysObj.isEmpty()) {
        settings_.keyMapping.clear();
        for (auto it = keysObj.begin(); it != keysObj.end(); ++it) {
            int lane = it.key().toInt();
            // Support both legacy array format and new int format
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

    QJsonObject keysObj;
    for (auto it = settings_.keyMapping.begin(); it != settings_.keyMapping.end(); ++it)
        keysObj[QString::number(it.key())] = it.value();
    obj["keyMappings"] = keysObj;

    QFile file(QDir::home().filePath(".guitar_hero_game.json"));
    if (file.open(QIODevice::WriteOnly))
        file.write(QJsonDocument(obj).toJson());
}

// ─── Layout helpers ───────────────────────────────────────────────────────────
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

// ─── Spawn ───────────────────────────────────────────────────────────────────
void GameWidget::spawnNote()
{
    if (!isRunning_ || isPaused_) return;

    int laneCount = qMax(1, settings_.laneCount);
    QRect fb = getFretboardRect();
    float startY = fb.top() - NOTE_RADIUS - 2;

    auto makeNote = [&](int lane) {
        int roll = QRandomGenerator::global()->bounded(100);
        GameNote note;
        note.lane       = lane;
        note.y          = startY;
        note.hit        = false;
        note.missed     = false;
        // Hold and Star are mutually exclusive so hold notes always keep lane color
        note.isHold     = (roll < 28);    // 28% hold notes
        note.holdLength = note.isHold
            ? (90.f + QRandomGenerator::global()->generateDouble() * 140.f)
            : 0.f;
        note.isHolding  = false;
        note.isStar     = (!note.isHold) && (roll >= 90); // ~8% star, tap-only
        // Hold notes always use lane color; star notes use gold
        note.color      = (note.isStar && !note.isHold)
            ? QColor(255, 215, 0)
            : laneColors_[lane % laneColors_.size()];
        activeNotes_.append(note);
    };

    // Primary note
    int primary = QRandomGenerator::global()->bounded(laneCount);
    makeNote(primary);

    // 20% chance of a simultaneous note in a different lane
    if (QRandomGenerator::global()->bounded(100) < 20 && laneCount > 1) {
        int secondary = QRandomGenerator::global()->bounded(laneCount - 1);
        if (secondary >= primary) secondary++;
        makeNote(secondary);
    }
}

// ─── Game Update Loop ─────────────────────────────────────────────────────────
void GameWidget::updateGame()
{
    if (!isRunning_ || isPaused_) return;

    float speed     = settings_.noteSpeed;
    float hitZoneY  = getHitZoneY();
    QRect fb        = getFretboardRect();
    float missLine  = fb.bottom() + NOTE_RADIUS + 4;

    for (int i = activeNotes_.size() - 1; i >= 0; --i) {
        GameNote &note = activeNotes_[i];

        if (note.hit) {
            activeNotes_.removeAt(i);
            continue;
        }

        // ── Hold note in progress ──
        if (note.isHolding) {
            note.holdLength -= speed;
            if (note.holdLength <= 0.f) {
                note.hit = true;
                registerHit(true, note.lane, note.isStar);
                addHitEffect("HOLD!", note.lane, QColor(0, 255, 180));
            }
            continue;
        }

        // ── Move note downward ──
        note.y += speed;

        // ── Miss detection ──
        if (!note.missed && note.y > hitZoneY + GOOD_WIN) {
            note.missed = true;
            registerMiss(note.lane);
            addHitEffect("MISS", note.lane, QColor(255, 50, 50));
        }

        // ── Remove when far off screen ──
        if (note.y > missLine) {
            activeNotes_.removeAt(i);
        }
    }

    // ── Update hit effects ──
    for (int i = hitEffects_.size() - 1; i >= 0; --i) {
        HitEffect &e = hitEffects_[i];
        e.lifetime--;
        e.y    -= 1.8f;
        e.alpha = (float)e.lifetime / EFFECT_LIFETIME * 255.f;
        if (e.lifetime <= 0) hitEffects_.removeAt(i);
    }

    updateScore();
    update();
}

// ─── Input handling ───────────────────────────────────────────────────────────
void GameWidget::pressLane(int lane)
{
    if (!isRunning_ || isPaused_) return;
    if (lanePressed_.value(lane, false)) return;
    lanePressed_[lane] = true;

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
        QString txt   = perfect ? "PERFECT!" : "GOOD!";
        QColor  col   = perfect ? QColor(255, 215, 0) : QColor(80, 255, 120);
        addHitEffect(txt, lane, col);

        if (note.isHold) {
            note.isHolding = true;   // keep note alive; tail consumed in updateGame
        } else {
            note.hit = true;
        }
    }

    update();
}

void GameWidget::releaseLane(int lane)
{
    lanePressed_[lane] = false;

    // Break held notes early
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

    // Announce multiplier milestones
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
    QRect lr = getLaneRect(lane);
    HitEffect e;
    e.text     = text;
    e.x        = lr.center().x();
    e.y        = getHitZoneY() - 40.f;
    e.alpha    = 255.f;
    e.color    = color;
    e.lifetime = EFFECT_LIFETIME;
    hitEffects_.append(e);
}

void GameWidget::updateScore()
{
    scoreLabel_->setText(QString("Score: %1").arg(score_));
    comboLabel_->setText(QString("Combo: %1  \u00d7%2").arg(combo_).arg(getCurrentMultiplier()));
    emit scoreChanged(score_, combo_, getCurrentMultiplier());
}

// ─── Resize ──────────────────────────────────────────────────────────────────
void GameWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    scoreLabel_->setGeometry(20, 20, 220, 44);
    comboLabel_->setGeometry(20, 68, 220, 38);
    multiplierLabel_->setGeometry(width()/2 - 130, height()/2 - 55, 260, 60);
    int sw = qMin(420, width() - 300);
    songLabel_->setGeometry(width()/2 - sw/2, 20, sw, 42);
    backButton_->setGeometry(width() - 210, 20, 90, 42);
    pauseButton_->setGeometry(width() - 110, 20, 90, 42);
}

// ─── Key Events ──────────────────────────────────────────────────────────────
void GameWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;
    int key = event->key();

    if (key == Qt::Key_Escape)                      { stopGame(); emit backToMenu(); return; }
    if (key == Qt::Key_P || key == Qt::Key_Space)   { isPaused_ ? resumeGame() : pauseGame(); return; }
    if (isPaused_) return;

    for (auto it = settings_.keyMapping.cbegin(); it != settings_.keyMapping.cend(); ++it)
        if (it.value() == key) { pressLane(it.key()); return; }
}

void GameWidget::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;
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

    // Background gradient
    QLinearGradient bgGrad(0, 0, 0, height());
    bgGrad.setColorAt(0.0, QColor(8,  5, 18));
    bgGrad.setColorAt(1.0, QColor(15, 8, 30));
    p.fillRect(rect(), bgGrad);

    drawFretboard(p);
    drawNotes(p);
    drawHitZone(p);
    drawButtons(p);
    drawHitEffects(p);
    if (isPaused_) drawPauseOverlay(p);
}

// ─── drawFretboard ────────────────────────────────────────────────────────────
void GameWidget::drawFretboard(QPainter &p)
{
    QRect fb      = getFretboardRect();
    int   count   = qMax(1, settings_.laneCount);
    float hitY    = getHitZoneY();

    // Lane backgrounds
    for (int i = 0; i < count; ++i) {
        QRect lr = getLaneRect(i);
        QColor bg = (i % 2 == 0) ? QColor(22, 16, 40) : QColor(18, 12, 34);
        p.fillRect(lr, bg);

        // Subtle lane tint from lane color
        QColor tint = laneColors_[i % laneColors_.size()];
        tint.setAlpha(18);
        p.fillRect(lr, tint);
    }

    // Fret lines (horizontal) — decorative depth
    p.setPen(QPen(QColor(70, 55, 90, 160), 1));
    int numFrets = 10;
    for (int f = 1; f < numFrets; ++f) {
        float t = (float)f / numFrets;
        float fy = fb.top() + t * (hitY - fb.top());
        p.drawLine(QPointF(fb.left(), fy), QPointF(fb.right(), fy));
    }

    // Lane dividers
    for (int i = 0; i <= count; ++i) {
        float lx = fb.x() + i * LANE_WIDTH;
        QColor div = (i == 0 || i == count) ? QColor(255, 107, 53, 200) : QColor(80, 60, 100, 200);
        p.setPen(QPen(div, (i == 0 || i == count) ? 3 : 1));
        p.drawLine(QPointF(lx, fb.top()), QPointF(lx, fb.bottom()));
    }

    // Top border
    p.setPen(QPen(QColor(255, 107, 53), 3));
    p.drawLine(fb.topLeft(), fb.topRight());

    // Area below hit zone (button shelf)
    QRect shelf(fb.x(), (int)hitY, fb.width(), fb.bottom() - (int)hitY);
    p.fillRect(shelf, QColor(10, 6, 20, 200));
}

// ─── drawNotes ────────────────────────────────────────────────────────────────
void GameWidget::drawNotes(QPainter &p)
{
    float hitY = getHitZoneY();

    for (const GameNote &note : activeNotes_) {
        if (note.hit) continue;

        QRect  lr = getLaneRect(note.lane);
        float  cx = lr.center().x();
        float  cy = note.isHolding ? hitY : note.y;
        QColor col = note.missed ? QColor(90, 90, 90) : note.color;

        // ── Hold tail ──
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
            // ──────────────────────────────────────────────────────────────────────────
            // 3-D VOLUMETRIC STAR — smooth rounded shape, no white dots on tips
            // ──────────────────────────────────────────────────────────────────────────
            const float outerR = NOTE_RADIUS + 10.f;
            const float innerR = outerR * 0.42f;
            const float cornerRoundness = 0.32f;  // makes star tips rounded
        
            // Helper: build a smooth rounded star path
            auto makeRoundedStar = [&](float cx, float cy, float outR, float inR, float roundness) {
                QPainterPath path;
                QVector<QPointF> points;
                
                // Generate star points (10 points: 5 outer, 5 inner)
                for (int k = 0; k < 10; ++k) {
                    float angle = qDegreesToRadians(k * 36.f - 90.f);
                    float r = (k % 2 == 0) ? outR : inR;
                    points.append(QPointF(cx + r * qCos(angle), cy + r * qSin(angle)));
                }
                
                // Convert sharp corners to rounded using cubic bezier interpolation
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
                        
                        // Cubic bezier for rounded corner
                        QPointF ctrl1 = p1 - dir1 * cornerRadius * 0.55f;
                        QPointF ctrl2 = p1 + dir2 * cornerRadius * 0.55f;
                        path.cubicTo(ctrl1, ctrl2, cp2);
                    }
                }
                path.closeSubpath();
                return path;
            };
        
            // ① Ambient golden glow
            QRadialGradient ambientGlow(cx, cy, outerR * 2.4f);
            ambientGlow.setColorAt(0.0f, QColor(255, 220, 50, 70));
            ambientGlow.setColorAt(1.0f, Qt::transparent);
            p.setPen(Qt::NoPen);
            p.setBrush(ambientGlow);
            p.drawEllipse(QPointF(cx, cy), outerR * 2.4f, outerR * 2.4f);
        
            // ② Drop shadow (offset 2px right, 4px down)
            p.setBrush(QColor(60, 25, 0, 100));
            p.drawPath(makeRoundedStar(cx + 2.f, cy + 4.f, outerR, innerR, cornerRoundness));
        
            // ③ Side / base face (gives 3-D thickness)
            QRadialGradient sideGrad(cx + outerR * 0.3f, cy + outerR * 0.3f, outerR * 1.15f);
            sideGrad.setColorAt(0.0f, QColor(210, 110,  0));
            sideGrad.setColorAt(1.0f, QColor(110,  45,  0));
            p.setBrush(sideGrad);
            p.setPen(Qt::NoPen);
            p.drawPath(makeRoundedStar(cx, cy, outerR, innerR, cornerRoundness));
        
            // ④ Top face (raised slightly, bright lit surface)
            const float topScale = 0.88f;
            const float dx = -1.8f, dy = -2.5f;
            
            QRadialGradient topGrad(cx + dx - outerR * 0.2f,
                                     cy + dy - outerR * 0.2f,
                                     outerR * topScale);
            topGrad.setColorAt(0.00f, QColor(255, 255, 220));  // near-white
            topGrad.setColorAt(0.25f, QColor(255, 240,  70));  // bright gold
            topGrad.setColorAt(0.60f, QColor(255, 175,  15));  // warm gold
            topGrad.setColorAt(1.00f, QColor(210, 130,   0));  // amber edge
            
            p.setBrush(QBrush(topGrad));
            p.setPen(QPen(QColor(160, 85, 0, 140), 0.8f));
            p.drawPath(makeRoundedStar(cx + dx, cy + dy, 
                                        outerR * topScale, innerR * topScale, 
                                        cornerRoundness));
        
            // ⑤ Specular highlight (soft gleam in upper-left area)
            QRadialGradient specGrad(cx + dx - outerR * 0.22f,
                                     cy + dy - outerR * 0.32f,
                                     outerR * 0.35f);
            specGrad.setColorAt(0.0f, QColor(255, 255, 255, 140));
            specGrad.setColorAt(1.0f, Qt::transparent);
            p.setBrush(specGrad);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(cx + dx - outerR * 0.22f, cy + dy - outerR * 0.32f),
                          outerR * 0.32f, outerR * 0.24f);
                          
        } else {
            // ── Normal note (circle) ───────────────────────────────────────────

            // Glow
            QRadialGradient glow(QPointF(cx, cy), NOTE_RADIUS * 2.4f);
            QColor gc = col; gc.setAlpha(note.missed ? 40 : 90);
            glow.setColorAt(0.0, gc);
            glow.setColorAt(1.0, Qt::transparent);
            p.setPen(Qt::NoPen);
            p.setBrush(QBrush(glow));
            p.drawEllipse(QPointF(cx, cy), NOTE_RADIUS * 2.4f, NOTE_RADIUS * 2.4f);

            // Body
            QRadialGradient body(QPointF(cx - NOTE_RADIUS * 0.3f, cy - NOTE_RADIUS * 0.3f),
                                 NOTE_RADIUS * 1.3f);
            body.setColorAt(0.0, col.lighter(170));
            body.setColorAt(1.0, col.darker(130));
            p.setBrush(QBrush(body));
            p.setPen(QPen(col.darker(160), 2));
            p.drawEllipse(QPointF(cx, cy), (float)NOTE_RADIUS, (float)NOTE_RADIUS);

            // Specular
            if (!note.missed) {
                p.setPen(Qt::NoPen);
                p.setBrush(QBrush(QColor(255, 255, 255, 90)));
                p.drawEllipse(QPointF(cx - NOTE_RADIUS * 0.28f, cy - NOTE_RADIUS * 0.32f),
                              NOTE_RADIUS * 0.38f, NOTE_RADIUS * 0.32f);
            }
        }

        // ── Hold ring indicator (same color as lane, brighter) ──
        if (note.isHold && !note.missed) {
            QColor ringCol = note.color.lighter(180);
            ringCol.setAlpha(220);
            p.setPen(QPen(ringCol, 2.5f, Qt::SolidLine));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(cx, cy), NOTE_RADIUS + 5.f, NOTE_RADIUS + 5.f);
            // Second inner ring for emphasis
            ringCol.setAlpha(100);
            p.setPen(QPen(ringCol, 1.5f, Qt::DotLine));
            p.drawEllipse(QPointF(cx, cy), NOTE_RADIUS + 9.f, NOTE_RADIUS + 9.f);
        }
    }
}

// ─── drawHitZone ──────────────────────────────────────────────────────────────
void GameWidget::drawHitZone(QPainter &p)
{
    QRect  fb    = getFretboardRect();
    float  hitY  = getHitZoneY();
    int    count = qMax(1, settings_.laneCount);

    // Glowing horizontal bar
    for (int t = 10; t >= 2; t -= 2) {
        int a = (12 - t) * 18;
        p.setPen(QPen(QColor(255, 200, 50, a), t));
        p.drawLine(QPointF(fb.left(), hitY), QPointF(fb.right(), hitY));
    }
    p.setPen(QPen(QColor(255, 215, 0, 220), 2));
    p.drawLine(QPointF(fb.left(), hitY), QPointF(fb.right(), hitY));

    // Per-lane hit circles
    for (int i = 0; i < count; ++i) {
        QRect  lr      = getLaneRect(i);
        float  cx      = lr.center().x();
        bool   pressed = lanePressed_.value(i, false);
        QColor col     = laneColors_[i % laneColors_.size()];

        // Press glow
        if (pressed) {
            QRadialGradient pg(QPointF(cx, hitY), NOTE_RADIUS * 3.f);
            QColor gc = col; gc.setAlpha(130);
            pg.setColorAt(0.0, gc);
            pg.setColorAt(1.0, Qt::transparent);
            p.setPen(Qt::NoPen);
            p.setBrush(QBrush(pg));
            p.drawEllipse(QPointF(cx, hitY), NOTE_RADIUS * 3.f, NOTE_RADIUS * 3.f);
        }

        // Circle button
        float r = NOTE_RADIUS + 5.f;
        p.setPen(QPen(pressed ? QColor(255, 215, 0) : col.darker(150), 3));
        p.setBrush(pressed ? col.lighter(130) : col.darker(180));
        p.drawEllipse(QPointF(cx, hitY), r, r);

        // Inner dot
        p.setPen(Qt::NoPen);
        p.setBrush(pressed ? col.lighter(200) : col.darker(120));
        p.drawEllipse(QPointF(cx, hitY), r * 0.4f, r * 0.4f);
    }
}

// ─── drawButtons (key labels) ─────────────────────────────────────────────────
void GameWidget::drawButtons(QPainter &p)
{
    float hitY = getHitZoneY();
    int   count = qMax(1, settings_.laneCount);

    for (int i = 0; i < count; ++i) {
        QRect lr = getLaneRect(i);
        float cx = lr.center().x();
        float ly = hitY + NOTE_RADIUS + 22.f;

        int     keyCode = settings_.keyMapping.value(i, 0);
        QString keyName = QKeySequence(keyCode).toString().toUpper();

        bool   pressed = lanePressed_.value(i, false);
        QColor col     = pressed ? QColor(255, 215, 0) : QColor(180, 170, 200);

        p.setPen(QPen(col));
        p.setFont(QFont("Arial", 13, QFont::Bold));
        p.drawText(QRectF(cx - 22, ly, 44, 26), Qt::AlignCenter, keyName);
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

    // ─ 1. Full-screen dark translucent veil ──────────────────────────────
    p.fillRect(rect(), QColor(0, 0, 8, 165));

    // Soft vignette at edges
    QRadialGradient vig(width() / 2.0, height() / 2.0,
                        qMax(width(), height()) * 0.65);
    vig.setColorAt(0.30, Qt::transparent);
    vig.setColorAt(1.00, QColor(0, 0, 0, 140));
    p.fillRect(rect(), vig);

    // ─ 2. Centre panel ────────────────────────────────────────────────
    const int   panW = 360;
    const int   panH = 190;
    const float panX = (width()  - panW) / 2.f;
    const float panY = (height() - panH) / 2.f;
    QRectF panel(panX, panY, panW, panH);

    // Drop shadow
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRoundedRect(panel.adjusted(5, 8, 5, 8), 22, 22);

    // Panel background gradient
    QLinearGradient panGrad(panX, panY, panX, panY + panH);
    panGrad.setColorAt(0.0, QColor(22, 14, 46, 245));
    panGrad.setColorAt(1.0, QColor(12,  7, 28, 245));
    p.setBrush(panGrad);
    p.setPen(QPen(QColor(255, 107, 53, 45), 1));
    p.drawRoundedRect(panel, 22, 22);

    // Gold top edge line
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

    // ─ 3. Pause bars  ❚❚  (golden rounded rectangles) ───────────────────
    const float barW  = 10.f, barH = 34.f, barGap = 12.f;
    const float barX  = panX + panW / 2.f - barGap / 2.f - barW;
    const float barY0 = panY + 26.f;

    // Bar glow
    for (int r = 16; r >= 4; r -= 4) {
        int a = (18 - r) * 8;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 200, 30, a));
        float rh = r / 2.f;
        p.drawRoundedRect(QRectF(barX - rh, barY0 - rh,
                                  barW + r, barH + r), 4, 4);
        p.drawRoundedRect(QRectF(barX + barW + barGap - rh, barY0 - rh,
                                  barW + r, barH + r), 4, 4);
    }

    // Bar bodies
    QLinearGradient barGrad(barX, barY0, barX, barY0 + barH);
    barGrad.setColorAt(0.0, QColor(255, 240, 120));
    barGrad.setColorAt(1.0, QColor(200, 140,  10));
    p.setPen(Qt::NoPen);
    p.setBrush(barGrad);
    p.drawRoundedRect(QRectF(barX,                  barY0, barW, barH), 4, 4);
    p.drawRoundedRect(QRectF(barX + barW + barGap,  barY0, barW, barH), 4, 4);

    // ─ 4. "PAUSED" text with gold gradient via QPainterPath ─────────────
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

    // Glow passes
    for (int r = 14; r >= 2; r -= 4) {
        int a = 8 + (14 - r) * 3;
        p.setPen(QPen(QColor(255, 120, 20, a), r));
        p.setBrush(Qt::NoBrush);
        p.drawPath(textPath);
    }

    // Gold gradient fill
    QLinearGradient textGrad(textX, textY - fm.ascent(),
                              textX, textY + fm.descent());
    textGrad.setColorAt(0.00, QColor(255, 255, 215));
    textGrad.setColorAt(0.22, QColor(255, 240,  75));
    textGrad.setColorAt(0.60, QColor(255, 160,  10));
    textGrad.setColorAt(1.00, QColor(180,  75,   0));
    p.setPen(QPen(QColor(100, 45, 0, 160), 0.8f));
    p.setBrush(QBrush(textGrad));
    p.drawPath(textPath);

    // Specular (top strip of letters)
    QLinearGradient spec(textX, textY - fm.ascent(),
                          textX, textY - fm.ascent() * 0.55f);
    spec.setColorAt(0.0, QColor(255, 255, 255, 100));
    spec.setColorAt(1.0, Qt::transparent);
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(spec));
    p.drawPath(textPath);
}
