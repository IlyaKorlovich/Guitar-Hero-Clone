#include "menu_widget.h"
#include "main_window.h"
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QtMath>

// ─── Constructor ──────────────────────────────────────────────────────────────
MenuWidget::MenuWidget(MainWindow *mainWindow, QWidget *parent)
    : QWidget(parent)
    , mainWindow_(mainWindow)
    , animationTimer_(new QTimer(this))
    , currentAngle_(0.0)
    , currentProgress_(0.0)
    , frameCount_(0)
{
    loadResources();
    setupUI();
    initNotes();
    connect(animationTimer_, &QTimer::timeout, this, &MenuWidget::updateAnimation);
    animationTimer_->start(33);
}

// ─── Background control ───────────────────────────────────────────────────────
void MenuWidget::setBackgroundPixmap(const QPixmap &px)
{
    backgroundPixmap_  = px;
    customBackground_  = true;
    update();
}

void MenuWidget::resetDefaultBackground()
{
    backgroundPixmap_ = QPixmap(":/images/background.png");
    customBackground_ = false;
    update();
}

// ─── loadResources ────────────────────────────────────────────────────────────
void MenuWidget::loadResources()
{
    backgroundPixmap_ = QPixmap(":/images/background.png");
    guitarPixmap_     = QPixmap(":/images/guitar.png");
    titlePixmap_      = QPixmap();   // not used — title drawn directly

    // Floating note pixmap
    notePixmap_ = QPixmap(36, 54);
    notePixmap_.fill(Qt::transparent);
    {
        QPainter n(&notePixmap_);
        n.setRenderHint(QPainter::Antialiasing);

        // Shadow
        n.setPen(QPen(QColor(0, 0, 0, 80), 2));
        n.setBrush(QColor(0, 0, 0, 40));
        n.drawEllipse(10, 34, 14, 12);

        // Note head gradient
        QLinearGradient hg(9, 32, 9, 46);
        hg.setColorAt(0, QColor(255, 240, 80));
        hg.setColorAt(1, QColor(220, 140,  0));
        n.setPen(QPen(QColor(180, 100, 0), 1.5));
        n.setBrush(hg);
        n.drawEllipse(9, 32, 14, 11);

        // Stem
        n.setPen(QPen(QColor(255, 200, 40), 2.2));
        n.drawLine(22, 37, 22, 8);

        // Flag
        QPainterPath flag;
        flag.moveTo(22,  8);
        flag.cubicTo(26, 12, 34,  4, 32, 16);
        flag.cubicTo(30, 13, 26, 16, 22, 18);
        n.setPen(Qt::NoPen);
        n.setBrush(QColor(255, 200, 40, 210));
        n.drawPath(flag);
    }

    if (!guitarPixmap_.isNull())
        guitarPixmap_ = guitarPixmap_.scaled(190, 290, Qt::KeepAspectRatio,
                                             Qt::SmoothTransformation);
}

// ─── setupUI — buttons ────────────────────────────────────────────────────────
void MenuWidget::setupUI()
{
    setStyleSheet("background: transparent;");

    // Primary (Play) button — orange gradient
    playBtn_ = new QPushButton("PLAY", this);
    playBtn_->setCursor(Qt::PointingHandCursor);
    playBtn_->setStyleSheet(
        "QPushButton{"
        "  background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 #FF8040, stop:1 #B83000);"
        "  color:white;"
        "  border:1px solid rgba(255,210,100,0.40);"
        "  border-radius:14px;"
        "  font-size:19px; font-weight:900; letter-spacing:3px;"
        "}"
        "QPushButton:hover{"
        "  background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 #FF9060, stop:1 #CC4010);"
        "  border:1px solid rgba(255,220,80,0.65);"
        "}"
        "QPushButton:pressed{ background:#993010; }");

    // Secondary buttons — frosted glass look
    auto mkBtn = [this](const QString &label) {
        QPushButton *b = new QPushButton(label, this);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(
            "QPushButton{"
            "  background:rgba(255,255,255,0.06);"
            "  color:rgba(210,200,230,0.85);"
            "  border:1px solid rgba(255,255,255,0.10);"
            "  border-radius:14px;"
            "  font-size:16px; font-weight:700; letter-spacing:1px;"
            "}"
            "QPushButton:hover{"
            "  background:rgba(255,255,255,0.12);"
            "  color:white;"
            "  border:1px solid rgba(255,170,50,0.45);"
            "}"
            "QPushButton:pressed{"
            "  background:rgba(0,0,0,0.25);"
            "}");
        return b;
    };

    highScoresBtn_ = mkBtn("HIGH SCORES");
    optionsBtn_    = mkBtn("OPTIONS");
    exitBtn_       = mkBtn("EXIT");

    connect(playBtn_,       &QPushButton::clicked, this, &MenuWidget::playClicked);
    connect(highScoresBtn_, &QPushButton::clicked, this, &MenuWidget::highScoresClicked);
    connect(optionsBtn_,    &QPushButton::clicked, this, &MenuWidget::optionsClicked);
    connect(exitBtn_,       &QPushButton::clicked, this, &MenuWidget::exitClicked);
}

QPushButton* MenuWidget::createButton(const QString &text)
{
    // Legacy — used nowhere now, but kept for compilation
    QPushButton *b = new QPushButton(text, this);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

// ─── initNotes ────────────────────────────────────────────────────────────────
void MenuWidget::initNotes()
{
    notes_.clear();
    for (int i = 0; i < 14; ++i) {
        FloatingNote note;
        note.active = false;
        note.scale  = 1.0;
        note.alpha  = 1.0;
        note.speed  = 1.2 + QRandomGenerator::global()->generateDouble() * 2.2;
        note.wobble = 0;
        notes_.append(note);
    }
}

// ─── updateAnimation ─────────────────────────────────────────────────────────
void MenuWidget::updateAnimation()
{
    ++frameCount_;

    currentAngle_ += 0.022;
    if (currentAngle_ > 2 * M_PI) currentAngle_ -= 2 * M_PI;

    currentProgress_ += 0.014;
    if (currentProgress_ > 4 * M_PI) currentProgress_ = 0;

    for (auto &note : notes_) {
        if (note.active) {
            note.position.ry() -= note.speed;
            note.position.rx() += note.wobble;
            note.scale  -= 0.0025;
            note.alpha  -= 0.007;
            if (note.position.y() < -80 || note.alpha <= 0)
                note.active = false;
        } else if (QRandomGenerator::global()->bounded(20) == 0) {
            // Spawn from the guitar's current sinusoidal position
            QPointF gp = calculateSinePosition(currentProgress_) + centerPoint_;
            note.position = gp + QPointF(
                QRandomGenerator::global()->bounded(60) - 30,
                QRandomGenerator::global()->bounded(30) - 15);
            note.active = true;
            note.scale  = 0.7 + QRandomGenerator::global()->generateDouble() * 0.8;
            note.alpha  = 0.85;
            note.speed  = 0.9 + QRandomGenerator::global()->generateDouble() * 2.4;
            note.wobble = (QRandomGenerator::global()->generateDouble() - 0.5) * 1.6;
        }
    }
    update();
}

// ─── paintEvent ──────────────────────────────────────────────────────────────
void MenuWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    drawBackground(p);
    drawEffects(p);
    drawTitle(p);
    drawGuitar(p);
    drawNotes(p);
}

// ─── drawBackground ───────────────────────────────────────────────────────────
void MenuWidget::drawBackground(QPainter &p)
{
    // 1. Deep dark base
    QLinearGradient base(0, 0, 0, height());
    base.setColorAt(0.0, QColor( 6,  3, 18));
    base.setColorAt(0.5, QColor(10,  6, 26));
    base.setColorAt(1.0, QColor( 4,  2, 12));
    p.fillRect(rect(), base);

    // 2. Background image — centered on screen
    if (!backgroundPixmap_.isNull()) {
        if (customBackground_) {
            // User's own photo — fill the whole screen
            QPixmap sc = backgroundPixmap_.scaled(
                size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            p.setOpacity(0.80);
            p.drawPixmap((width() - sc.width()) / 2,
                         (height() - sc.height()) / 2, sc);
        } else {
            // Default GH art — scale to screen height, centered
            QPixmap sc = backgroundPixmap_.scaled(
                QSize(99999, height()), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p.setOpacity(0.45);
            p.drawPixmap((width() - sc.width()) / 2,
                         (height() - sc.height()) / 2, sc);
        }
        p.setOpacity(1.0);
    }

    // 3. Dark centre wash — keeps title and buttons readable
    int washAlpha = customBackground_ ? 80 : 150;
    QRadialGradient wash(width() / 2.0, height() * 0.44,
                         qMin(width(), height()) * 0.60);
    wash.setColorAt(0.0, QColor(4, 2, 14, washAlpha + 50));
    wash.setColorAt(0.7, QColor(4, 2, 14, washAlpha));
    wash.setColorAt(1.0, QColor(0, 0,  0, 0));
    p.fillRect(rect(), wash);

    // 4. Edge vignette
    QRadialGradient vig(width() / 2.0, height() / 2.0,
                        qMax(width(), height()) * 0.72);
    vig.setColorAt(0.50, QColor(0, 0, 0,   0));
    vig.setColorAt(1.0,  QColor(0, 0, 0, 200));
    p.fillRect(rect(), vig);

    // 5. Bottom fade
    QLinearGradient bot(0, height() * 0.70, 0, height());
    bot.setColorAt(0.0, Qt::transparent);
    bot.setColorAt(1.0, QColor(0, 0, 0, 150));
    p.fillRect(rect(), bot);
}

// ─── drawEffects ───────────────────────────────────────────────────────────────────────────
void MenuWidget::drawEffects(QPainter &p)
{
    // Warm glow that follows the guitar's current sinusoidal position
    QPointF gpos = calculateSinePosition(currentProgress_) + centerPoint_;
    QRadialGradient glow(gpos, 240);
    glow.setColorAt(0.0, QColor(255, 90, 10, 38));
    glow.setColorAt(0.5, QColor(255, 150, 0, 15));
    glow.setColorAt(1.0, Qt::transparent);
    p.setBrush(glow);
    p.setPen(Qt::NoPen);
    p.drawEllipse(gpos, 240, 240);
}

// ─── drawTitle ────────────────────────────────────────────────────────────────
void MenuWidget::drawTitle(QPainter &p)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    // Title horizontally centred on screen
    const qreal panelCX = width() * 0.50;
    const qreal panelTY = height() * 0.13;

    // ── Pulsing transform ──────────────────────────────────────────────────
    qreal pulse = 1.0 + 0.013 * qSin(frameCount_ * 0.044);

    // ── Build main font ───────────────────────────────────────────────────
    QFont titleFont;
    titleFont.setFamily("Arial Black");
    int pxSize = qBound(40, int(width() * 0.062), 82);
    titleFont.setPixelSize(pxSize);
    titleFont.setWeight(QFont::Black);

    QFontMetrics fm(titleFont);
    const QString mainText = "GUITAR HERO";
    int textW = fm.horizontalAdvance(mainText);
    int textH = fm.ascent();

    qreal tx = panelCX - textW / 2.0;
    qreal ty = panelTY + textH;   // baseline

    // Apply pulse around title center
    QPointF titleCenter(panelCX, panelTY + textH * 0.5);
    p.translate(titleCenter);
    p.scale(pulse, pulse);
    p.translate(-titleCenter);

    // ── Build QPainterPath ────────────────────────────────────────────────
    QPainterPath titlePath;
    titlePath.addText(QPointF(tx, ty), titleFont, mainText);

    // ── Orange/amber outer glow ───────────────────────────────────────────
    for (int r = 18; r >= 3; r -= 3) {
        int alpha = 12 + (18 - r) * 2;
        p.setPen(QPen(QColor(255, 110, 10, alpha), r));
        p.setBrush(Qt::NoBrush);
        p.drawPath(titlePath);
    }

    // ── Gold gradient fill ────────────────────────────────────────────────
    QLinearGradient goldFill(tx, panelTY, tx, ty + fm.descent());
    goldFill.setColorAt(0.00, QColor(255, 255, 210));  // near-white highlight
    goldFill.setColorAt(0.20, QColor(255, 238,  80));  // bright gold
    goldFill.setColorAt(0.55, QColor(255, 165,  10));  // amber
    goldFill.setColorAt(0.85, QColor(200, 100,   0));  // dark orange
    goldFill.setColorAt(1.00, QColor(140,  60,   0));  // deep bronze

    p.setPen(QPen(QColor(60, 20, 0, 160), 1.2));
    p.setBrush(QBrush(goldFill));
    p.drawPath(titlePath);

    // ── Specular (top-of-letter gleam) ────────────────────────────────────
    QLinearGradient spec(tx, panelTY, tx, panelTY + textH * 0.38);
    spec.setColorAt(0.0, QColor(255, 255, 255, 110));
    spec.setColorAt(1.0, QColor(255, 255, 255,   0));
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(spec));
    p.drawPath(titlePath);

    // ── Accent underline ──────────────────────────────────────────────────
    qreal lineY = ty + fm.descent() + 7;
    QLinearGradient lineGrad(tx, 0, tx + textW, 0);
    lineGrad.setColorAt(0.00, Qt::transparent);
    lineGrad.setColorAt(0.15, QColor(255, 170, 30, 210));
    lineGrad.setColorAt(0.50, QColor(255, 220,  0, 255));
    lineGrad.setColorAt(0.85, QColor(255, 170, 30, 210));
    lineGrad.setColorAt(1.00, Qt::transparent);
    p.setPen(QPen(QBrush(lineGrad), 2));
    p.drawLine(QPointF(tx, lineY), QPointF(tx + textW, lineY));

    // ── Subtitle: ROCK THE STAGE ──────────────────────────────────────────
    QFont subFont;
    subFont.setFamily("Arial");
    subFont.setPixelSize(qBound(12, int(pxSize * 0.28), 24));
    subFont.setWeight(QFont::Bold);
    subFont.setLetterSpacing(QFont::AbsoluteSpacing, 5);

    QFontMetrics sfm(subFont);
    const QString subText = "ROCK  THE  STAGE";
    int subW = sfm.horizontalAdvance(subText);
    qreal subX = panelCX - subW / 2.0;
    qreal subBaseY = lineY + sfm.ascent() + 10;

    // Glow pass
    p.setPen(QPen(QColor(255, 140, 20, 55), 5));
    p.setFont(subFont);
    p.drawText(QPointF(subX, subBaseY), subText);

    // Actual text
    p.setPen(QColor(255, 160, 40, 200));
    p.drawText(QPointF(subX, subBaseY), subText);

    p.restore();
}

// ─── drawGuitar ───────────────────────────────────────────────────────────────
void MenuWidget::drawGuitar(QPainter &p)
{
    if (guitarPixmap_.isNull()) return;

    // ─ position from sinusoidal (Lissajous) trajectory ─────────────────────
    QPointF gpos = calculateSinePosition(currentProgress_) + centerPoint_;

    // Rotation: angle of the tangent to the Lissajous curve (direction of travel)
    const qreal dim = qMin((qreal)width(), (qreal)height());
    const qreal Ax  = dim * 0.36;
    const qreal Ay  = dim * 0.13;
    const qreal t   = currentProgress_;
    const qreal dx  = Ax  * qCos(t);                              // dx/dt
    const qreal dy  = Ay  * 1.618 * qCos(t * 1.618 + M_PI * 0.35); // dy/dt
    qreal rot = qRadiansToDegrees(qAtan2(dy, dx));  // face direction of travel

    p.save();

    // Glow halo
    QRadialGradient halo(gpos, 120);
    halo.setColorAt(0.0, QColor(255, 200, 30, 60));
    halo.setColorAt(0.5, QColor(255, 120,  0, 25));
    halo.setColorAt(1.0, Qt::transparent);
    p.setBrush(halo);
    p.setPen(Qt::NoPen);
    p.drawEllipse(gpos, 120, 120);

    // Shadow
    p.setOpacity(0.20);
    p.translate(gpos.x() + 6, gpos.y() + 8);
    p.rotate(rot);
    p.drawPixmap(-guitarPixmap_.width() / 2, -guitarPixmap_.height() / 2, guitarPixmap_);

    // Guitar
    p.setOpacity(1.0);
    p.resetTransform();
    p.translate(gpos);
    p.rotate(rot);
    p.drawPixmap(-guitarPixmap_.width() / 2, -guitarPixmap_.height() / 2, guitarPixmap_);

    p.restore();
}

// ─── drawNotes ────────────────────────────────────────────────────────────────
void MenuWidget::drawNotes(QPainter &p)
{
    for (const auto &note : notes_) {
        if (!note.active || notePixmap_.isNull()) continue;
        p.save();
        p.setOpacity(note.alpha);
        p.translate(note.position);
        p.scale(note.scale, note.scale);
        p.rotate(note.wobble * 12);

        // Glow ring
        QRadialGradient ng(QPointF(0, 0), 26);
        ng.setColorAt(0.0, QColor(255, 210, 30, 55));
        ng.setColorAt(1.0, Qt::transparent);
        p.setBrush(ng);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(0, 0), 26, 26);

        p.drawPixmap(-notePixmap_.width() / 2, -notePixmap_.height() / 2, notePixmap_);
        p.restore();
    }
}

// ─── resizeEvent ─────────────────────────────────────────────────────────────
void MenuWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    widgetSize_   = size();

    // Guitar animation anchor — lower-centre so the sine sweep is fully visible
    // and doesn't overlap the title / buttons (which sit in the top 80%)
    centerPoint_ = QPointF(width() * 0.50, height() * 0.82);

    // ── Buttons ─ CENTRED on screen ───────────────────────────────────
    int btnW    = qBound(240, int(width() * 0.27), 340);
    int btnH    = 56;
    int spacing = 10;
    int btnX    = (width() - btnW) / 2;

    // Start below the title block (title + subtitle + underline ≈ 42% height)
    int startY  = int(height() * 0.47);

    playBtn_->setFixedSize(btnW, btnH + 4);
    highScoresBtn_->setFixedSize(btnW, btnH);
    optionsBtn_->setFixedSize(btnW, btnH);
    exitBtn_->setFixedSize(btnW, btnH);

    playBtn_->setGeometry(btnX, startY,                                   btnW, btnH + 4);
    highScoresBtn_->setGeometry(btnX, startY + (btnH+4) + spacing,        btnW, btnH);
    optionsBtn_->setGeometry(btnX,    startY + (btnH+4) + (btnH+spacing), btnW, btnH);
    exitBtn_->setGeometry(btnX,       startY + (btnH+4) + (btnH+spacing)*2, btnW, btnH);
}

// ─── Position calculators (unchanged) ────────────────────────────────────────
QPointF MenuWidget::calculateCirclePosition(qreal angle)
{
    qreal r = qMin((qreal)width(), (qreal)height()) * 0.24;
    return QPointF(r * qCos(angle), r * qSin(angle));
}

QPointF MenuWidget::calculateSinePosition(qreal t)
{
    // Lissajous figure: two sine waves with different frequencies
    // x: wide horizontal swing (freq 1)
    // y: vertical bob (freq 1.6) — irrational ratio gives non-repeating path
    const qreal dim = qMin((qreal)width(), (qreal)height());
    const qreal Ax  = dim * 0.36;          // horizontal amplitude
    const qreal Ay  = dim * 0.13;          // vertical amplitude
    const qreal x   = Ax * qSin(t);
    const qreal y   = Ay * qSin(t * 1.618 + M_PI * 0.35);  // golden-ratio freq
    return QPointF(x, y);
}

QPointF MenuWidget::calculateEightPosition(qreal angle)
{
    qreal sc = qMin((qreal)width(), (qreal)height()) * 0.26;
    return QPointF(sc * qCos(angle), sc * qSin(2 * angle) / 2.2);
}
