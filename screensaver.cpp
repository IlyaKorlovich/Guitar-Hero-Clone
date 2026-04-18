#include "screensaver.h"
#include <QApplication>
#include <QScreen>
#include <QLinearGradient>
#include <QPainterPath>

ScreenSaver::ScreenSaver(QWidget *parent)
    : QWidget(parent)
    , animationTimer(nullptr)
    , playButton(nullptr)
    , settingsButton(nullptr)
    , gameWidget_(nullptr)
    , currentState_(STATE_MENU)
    , currentAngle(0.0)
    , currentProgress(0.0)
    , frameCount(0)
{
    setStyleSheet("background-color: black;");
    setAutoFillBackground(true);
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    
    loadResources();
    
    gameWidget_ = new GameWidget(this);
    gameWidget_->hide();
    
    connect(gameWidget_, &GameWidget::backToMenu, this, &ScreenSaver::onBackToMenu);
    
    QScreen *screen = QApplication::primaryScreen();
    if (screen) {
        QRect screenGeometry = screen->geometry();
        resize(screenGeometry.width(), screenGeometry.height());
    }
    
    setupUI();
    setupTimer();
    initNotes();
}

ScreenSaver::~ScreenSaver()
{
    if (animationTimer) {
        animationTimer->stop();
    }
}

void ScreenSaver::loadResources()
{
    backgroundPixmap = QPixmap(":/images/background.png");
    guitarPixmap = QPixmap(":/images/guitar.png");
    
    titlePixmap = QPixmap(600, 200);
    titlePixmap.fill(Qt::transparent);
    QPainter p(&titlePixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
        
    QFont titleFont("Arial Black", 52, QFont::Bold);
    p.setFont(titleFont);
    p.setPen(QPen(QColor(0, 0, 0, 150), 4));
    p.drawText(titlePixmap.rect().adjusted(4, 4, 4, 4), Qt::AlignHCenter | Qt::AlignVCenter, "GUITAR HERO");
        
    QLinearGradient textGrad(0, 0, 600, 0);
    textGrad.setColorAt(0, QColor(255, 215, 0));
    textGrad.setColorAt(0.3, QColor(255, 180, 0));
    textGrad.setColorAt(0.5, QColor(255, 230, 100));
    textGrad.setColorAt(0.7, QColor(255, 180, 0));
    textGrad.setColorAt(1, QColor(255, 215, 0));
        
    QPen textPen(QBrush(textGrad), 3);
    p.setPen(textPen);
    p.drawText(titlePixmap.rect().adjusted(0, -30, 0, -30), Qt::AlignHCenter | Qt::AlignVCenter, "GUITAR HERO");
        
    QFont subtitleFont("Arial", 22, QFont::Bold);
    p.setFont(subtitleFont);
    p.setPen(QPen(QColor(255, 140, 0, 180), 2));
    p.drawText(titlePixmap.rect().adjusted(0, 40, 0, 40), Qt::AlignHCenter | Qt::AlignVCenter, "★ ROCK THE STAGE ★");
        
    p.end();
    
    notePixmap = QPixmap(40, 60);
    notePixmap.fill(Qt::transparent);
    QPainter q(&notePixmap);
    q.setRenderHint(QPainter::Antialiasing);
        
    q.setPen(QPen(QColor(0, 0, 0, 100), 3));
    q.setBrush(QBrush(QColor(0, 0, 0, 50)));
    q.drawEllipse(QRectF(12, 37, 16, 14));
    q.drawLine(QPointF(25, 42), QPointF(25, 12));
        
    QLinearGradient noteGrad(0, 35, 0, 50);
    noteGrad.setColorAt(0, QColor(255, 230, 50));
    noteGrad.setColorAt(1, QColor(255, 180, 0));
    q.setPen(QPen(QColor(255, 215, 0), 2));
    q.setBrush(QBrush(noteGrad));
    q.drawEllipse(QRectF(10, 35, 16, 14));
        
    q.setPen(QPen(QColor(255, 215, 0), 2.5));
    q.drawLine(QPointF(25, 40), QPointF(25, 10));
        
    QPainterPath flag;
    flag.moveTo(25, 10);
    flag.cubicTo(30, 15, 40, 5, 38, 18);
    flag.cubicTo(35, 15, 30, 18, 25, 20);
    q.setBrush(QBrush(QColor(255, 215, 0, 200)));
    q.drawPath(flag);
        
    q.end();
    
    if (!guitarPixmap.isNull() && guitarPixmap.width() > 200) {
        guitarPixmap = guitarPixmap.scaled(200, 300, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
}

void ScreenSaver::setupUI()
{
    playButton = new QPushButton("🎮 PLAY GAME", this);
    playButton->setStyleSheet(
        "QPushButton {"
        "   background-color: rgba(255, 69, 0, 200);"
        "   color: white;"
        "   border: 2px solid #FFD700;"
        "   border-radius: 20px;"
        "   padding: 15px 30px;"
        "   font-size: 24px;"
        "   font-weight: bold;"
        "   min-width: 250px;"
        "}"
        "QPushButton:hover { background-color: rgba(255, 107, 53, 200); }"
    );
    
    settingsButton = new QPushButton("⚙ SETTINGS", this);
    settingsButton->setStyleSheet(
        "QPushButton {"
        "   background-color: rgba(100, 100, 150, 200);"
        "   color: white;"
        "   border: 2px solid #FFD700;"
        "   border-radius: 20px;"
        "   padding: 12px 25px;"
        "   font-size: 18px;"
        "   font-weight: bold;"
        "   min-width: 200px;"
        "}"
        "QPushButton:hover { background-color: rgba(150, 150, 200, 200); }"
    );
    
    connect(playButton, &QPushButton::clicked, this, &ScreenSaver::onPlayClicked);
    connect(settingsButton, &QPushButton::clicked, this, &ScreenSaver::onSettingsClicked);
}

void ScreenSaver::setupTimer()
{
    animationTimer = new QTimer(this);
    connect(animationTimer, &QTimer::timeout, this, &ScreenSaver::updateAnimation);
    animationTimer->start(33);
}

void ScreenSaver::initNotes()
{
    notes.clear();
    for(int i = 0; i < 12; ++i) {
        FloatingNote note;
        note.active = false;
        note.scale = 1.0;
        note.alpha = 1.0;
        note.speed = 1.5 + (QRandomGenerator::global()->generateDouble() * 2.0);
        note.wobble = 0;
        notes.append(note);
    }
}

void ScreenSaver::updateAnimation()
{
    frameCount++;
    
    int trajectoryType = gameWidget_->settings_.trajectoryType;
    
    switch(trajectoryType) {
        case 0:
            currentAngle += 0.025;
            if(currentAngle > 2 * M_PI) currentAngle -= 2 * M_PI;
            break;
        case 1:
            currentProgress += 0.015;
            if(currentProgress > 4 * M_PI) currentProgress = 0;
            break;
        case 2:
            currentAngle += 0.02;
            if(currentAngle > 2 * M_PI) currentAngle -= 2 * M_PI;
            break;
    }
    
    // Обновляем плавающие ноты (только в режиме screensaver)
    if (currentState_ == STATE_MENU) {
        for(int i = 0; i < notes.size(); ++i) {
            if(notes[i].active) {
                notes[i].position.ry() -= notes[i].speed;
                notes[i].position.rx() += notes[i].wobble;
                notes[i].scale -= 0.003;
                notes[i].alpha -= 0.008;
                
                if(notes[i].position.y() < -100 || notes[i].alpha <= 0) {
                    notes[i].active = false;
                }
            } else if(QRandomGenerator::global()->bounded(25) == 0) {
                // Получаем позицию гитары
                QPointF guitarPos;
                switch(trajectoryType) {
                    case 0:
                        guitarPos = calculateCirclePosition(currentAngle) + centerPoint;
                        break;
                    case 1:
                        guitarPos = calculateSinePosition(currentProgress) + centerPoint;
                        break;
                    case 2:
                        guitarPos = calculateEightPosition(currentAngle) + centerPoint;
                        break;
                }
                
                notes[i].position = guitarPos + QPointF(
                    QRandomGenerator::global()->bounded(50) - 25,
                    QRandomGenerator::global()->bounded(30) - 15
                );
                notes[i].active = true;
                notes[i].scale = 0.8 + QRandomGenerator::global()->generateDouble() * 0.7;
                notes[i].alpha = 0.9;
                notes[i].speed = 1.0 + (QRandomGenerator::global()->generateDouble() * 2.5);
                notes[i].wobble = (QRandomGenerator::global()->generateDouble() - 0.5) * 1.5;
            }
        }
    }
    
    update();
}

void ScreenSaver::onPlayClicked()
{
    currentState_ = STATE_GAME;
    playButton->hide();
    settingsButton->hide();
    
    if (animationTimer) {
        animationTimer->stop();
    }
    
    gameWidget_->setGeometry(0, 0, width(), height());
    gameWidget_->show();
    gameWidget_->raise();
    gameWidget_->startGame();
}

void ScreenSaver::onSettingsClicked()
{
    GameSettings tempSettings = gameWidget_->settings_;
    
    SettingsDialog dialog(tempSettings, this);
    if (dialog.exec() == QDialog::Accepted) {
        gameWidget_->settings_ = tempSettings;
        gameWidget_->saveSettings();
        gameWidget_->loadSettings();
    }
}

void ScreenSaver::onBackToMenu()
{
    currentState_ = STATE_MENU;
    gameWidget_->stopGame();
    gameWidget_->hide();
    
    playButton->show();
    settingsButton->show();
    
    if (animationTimer) {
        animationTimer->start(33);
    }
    
    update();
}

void ScreenSaver::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    
    if (currentState_ == STATE_GAME) return;
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    drawBackground(painter);
    drawEffects(painter);
    drawTitle(painter);
    drawGuitar(painter);
    drawNotes(painter);
    drawMenuButtons(painter);
}

void ScreenSaver::drawBackground(QPainter &painter)
{
    painter.save();
    painter.setOpacity(0.35);
    QPixmap scaledBg = backgroundPixmap.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    painter.drawPixmap(rect(), scaledBg);
    painter.restore();
}

void ScreenSaver::drawEffects(QPainter &painter)
{
    QRadialGradient glowGradient(centerPoint, 300);
    glowGradient.setColorAt(0, QColor(255, 69, 0, 40));
    glowGradient.setColorAt(0.4, QColor(255, 140, 0, 20));
    glowGradient.setColorAt(1, QColor(0, 0, 0, 0));
    painter.setBrush(glowGradient);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(centerPoint, 300, 300);
    
    QRadialGradient glowGradient2(centerPoint, 200);
    glowGradient2.setColorAt(0, QColor(255, 215, 0, 30));
    glowGradient2.setColorAt(1, QColor(0, 0, 0, 0));
    painter.setBrush(glowGradient2);
    painter.drawEllipse(centerPoint, 200, 200);
    
    painter.setPen(Qt::NoPen);
    for(int i = 0; i < 30; ++i) {
        qreal angle = (frameCount * 0.015) + (i * 2 * M_PI / 30);
        qreal radius = 220 + 40 * qSin(frameCount * 0.04 + i * 0.5);
        QPointF particlePos(
            centerPoint.x() + radius * qCos(angle),
            centerPoint.y() + radius * qSin(angle)
        );
        
        int alpha = 80 + 70 * qSin(frameCount * 0.08 + i);
        qreal size = 2.0 + qAbs(qSin(frameCount * 0.1 + i)) * 3.0;
        painter.setBrush(QColor(255, 215, 0, alpha));
        painter.drawEllipse(particlePos, size, size);
    }
}

void ScreenSaver::drawTitle(QPainter &painter)
{
    int titleX = (width() - titlePixmap.width()) / 2;
    int titleY = 30;
    
    qreal pulse = 1.0 + 0.03 * qSin(frameCount * 0.05);
    
    painter.save();
    painter.translate(width() / 2, titleY + titlePixmap.height() / 2);
    painter.scale(pulse, pulse);
    painter.translate(-titlePixmap.width() / 2, -titlePixmap.height() / 2);
    
    painter.setOpacity(0.5);
    painter.drawPixmap(3, 3, titlePixmap);
    
    painter.setOpacity(1.0);
    painter.drawPixmap(0, 0, titlePixmap);
    
    painter.restore();
}

void ScreenSaver::drawGuitar(QPainter &painter)
{
    QPointF guitarPos;
    int trajectoryType = gameWidget_->settings_.trajectoryType;
    
    switch(trajectoryType) {
        case 0:
            guitarPos = calculateCirclePosition(currentAngle) + centerPoint;
            break;
        case 1:
            guitarPos = calculateSinePosition(currentProgress) + centerPoint;
            break;
        case 2:
            guitarPos = calculateEightPosition(currentAngle) + centerPoint;
            break;
    }
    
    painter.save();
    
    QRadialGradient guitarGlow(guitarPos, 150);
    guitarGlow.setColorAt(0, QColor(255, 215, 0, 60));
    guitarGlow.setColorAt(0.5, QColor(255, 140, 0, 30));
    guitarGlow.setColorAt(1, QColor(255, 215, 0, 0));
    painter.setBrush(guitarGlow);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(guitarPos, 150, 150);
    
    qreal rotation = currentAngle * 20;
    
    painter.setOpacity(0.3);
    painter.translate(guitarPos.x() + 8, guitarPos.y() + 8);
    painter.rotate(rotation);
    painter.drawPixmap(-guitarPixmap.width()/2, -guitarPixmap.height()/2, guitarPixmap);
    
    painter.setOpacity(1.0);
    painter.resetTransform();
    painter.translate(guitarPos);
    painter.rotate(rotation);
    painter.drawPixmap(-guitarPixmap.width()/2, -guitarPixmap.height()/2, guitarPixmap);
    
    painter.restore();
}

void ScreenSaver::drawNotes(QPainter &painter)
{
    for(const auto &note : notes) {
        if(note.active && !notePixmap.isNull()) {
            painter.save();
            painter.setOpacity(note.alpha);
            painter.translate(note.position);
            painter.scale(note.scale, note.scale);
            painter.rotate(note.wobble * 15);
            
            QRadialGradient noteGlow(QPointF(0, 0), 30);
            noteGlow.setColorAt(0, QColor(255, 215, 0, 50));
            noteGlow.setColorAt(1, QColor(255, 215, 0, 0));
            painter.setBrush(noteGlow);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(QPointF(0, 0), 30, 30);
            
            painter.drawPixmap(-notePixmap.width()/2, -notePixmap.height()/2, notePixmap);
            painter.restore();
        }
    }
}

void ScreenSaver::drawMenuButtons(QPainter &painter)
{
    int buttonY = height() / 2 + 80;
    int playButtonX = (width() - 250) / 2;
    int settingsButtonX = (width() - 200) / 2;
    
    playButton->setGeometry(playButtonX, buttonY, 250, 60);
    settingsButton->setGeometry(settingsButtonX, buttonY + 80, 200, 50);
}

QPointF ScreenSaver::calculateCirclePosition(qreal angle)
{
    qreal radius = fmin(width(), height()) * 0.28;
    return QPointF(radius * qCos(angle), radius * qSin(angle));
}

QPointF ScreenSaver::calculateSinePosition(qreal progress)
{
    qreal amplitude = fmin(width(), height()) * 0.22;
    qreal width_range = width() * 0.55;
    qreal x = (progress / (4 * M_PI)) * width_range - width_range/2;
    qreal y = amplitude * qSin(progress * 2.5);
    return QPointF(x, y);
}

QPointF ScreenSaver::calculateEightPosition(qreal angle)
{
    qreal scale = fmin(width(), height()) * 0.28;
    qreal x = scale * qCos(angle);
    qreal y = scale * qSin(2 * angle) / 2.2;
    return QPointF(x, y);
}

void ScreenSaver::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    widgetSize = size();
    centerPoint = QPointF(widgetSize.width() / 2, widgetSize.height() / 2);
    
    if (gameWidget_) {
        gameWidget_->setGeometry(0, 0, width(), height());
    }
}

void ScreenSaver::keyPressEvent(QKeyEvent *event)
{
    if (currentState_ == STATE_GAME) {
        QApplication::sendEvent(gameWidget_, event);
    } else {
        if(event->key() == Qt::Key_Escape) {
            close();
        }
    }
}

void ScreenSaver::mousePressEvent(QMouseEvent *event)
{
    Q_UNUSED(event);
}