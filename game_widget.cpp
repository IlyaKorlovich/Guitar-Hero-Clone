#include "game_widget.h"
#include <QLinearGradient>
#include <QPen>
#include <QDebug>

GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent)
    , gameTimer_(new QTimer(this))
    , spawnTimer_(new QTimer(this))
    , score_(0)
    , combo_(0)
    , misses_(0)
    , isRunning_(false)
{
    setFocusPolicy(Qt::StrongFocus);
    setStyleSheet("background-color: #1a1a2e;");
    
    stringColors_ = {
        QColor(255, 80, 80),   // Красная
        QColor(80, 255, 80),   // Зелёная
        QColor(80, 80, 255),   // Синяя
        QColor(255, 215, 0),   // Жёлтая
        QColor(255, 80, 255)   // Фиолетовая
    };
    
    scoreLabel_ = new QLabel("Score: 0", this);
    scoreLabel_->setStyleSheet("QLabel { color: #FFD700; font-size: 18px; font-weight: bold; background-color: rgba(0,0,0,150); padding: 5px 12px; border-radius: 8px; }");
    
    comboLabel_ = new QLabel("Combo: x0", this);
    comboLabel_->setStyleSheet("QLabel { color: #FF6B35; font-size: 18px; font-weight: bold; background-color: rgba(0,0,0,150); padding: 5px 12px; border-radius: 8px; }");
    
    missesLabel_ = new QLabel("Misses: 0", this);
    missesLabel_->setStyleSheet("QLabel { color: #FF4444; font-size: 18px; font-weight: bold; background-color: rgba(0,0,0,150); padding: 5px 12px; border-radius: 8px; }");
    
    backButton_ = new QPushButton("Menu", this);
    backButton_->setStyleSheet("QPushButton { background-color: #FF6B35; color: white; border: none; border-radius: 8px; padding: 5px 15px; font-size: 14px; font-weight: bold; } QPushButton:hover { background-color: #FF8C5A; }");
    
    connect(backButton_, &QPushButton::clicked, this, &GameWidget::backToMenu);
    connect(gameTimer_, &QTimer::timeout, this, &GameWidget::updateGame);
    connect(spawnTimer_, &QTimer::timeout, this, &GameWidget::spawnNote);
    
    loadSettings();
}

GameWidget::~GameWidget()
{
    saveSettings();
}

void GameWidget::startGame()
{
    isRunning_ = true;
    score_ = 0;
    combo_ = 0;
    misses_ = 0;
    activeNotes_.clear();
    updateScore();
    
    gameTimer_->start(16);
    spawnTimer_->start(settings_.spawnInterval);
    setFocus();
}

void GameWidget::stopGame()
{
    isRunning_ = false;
    gameTimer_->stop();
    spawnTimer_->stop();
    activeNotes_.clear();
}

void GameWidget::loadSettings()
{
    QFile file(QDir::home().filePath(".guitar_hero_game.json"));
    if (file.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        QJsonObject obj = doc.object();
        
        settings_.isVerticalFretboard = obj["isVerticalFretboard"].toBool(true);
        settings_.stringCount = obj["stringCount"].toInt(5);
        settings_.fretCount = obj["fretCount"].toInt(5);
        settings_.noteSpeed = obj["noteSpeed"].toInt(3);
        settings_.spawnInterval = obj["spawnInterval"].toInt(800);
        settings_.trajectoryType = obj["trajectoryType"].toInt(0);
    } else {
        settings_.isVerticalFretboard = true;
        settings_.stringCount = 5;
        settings_.fretCount = 5;
        settings_.noteSpeed = 3;
        settings_.spawnInterval = 800;
        settings_.trajectoryType = 0;
    }
    
    keyMapping_.clear();
    if (settings_.stringCount == 3) {
        keyMapping_[Qt::Key_A] = 0;
        keyMapping_[Qt::Key_S] = 1;
        keyMapping_[Qt::Key_D] = 2;
    } else if (settings_.stringCount == 4) {
        keyMapping_[Qt::Key_A] = 0;
        keyMapping_[Qt::Key_S] = 1;
        keyMapping_[Qt::Key_D] = 2;
        keyMapping_[Qt::Key_F] = 3;
    } else {
        keyMapping_[Qt::Key_A] = 0;
        keyMapping_[Qt::Key_S] = 1;
        keyMapping_[Qt::Key_D] = 2;
        keyMapping_[Qt::Key_F] = 3;
        keyMapping_[Qt::Key_G] = 4;
    }
}

void GameWidget::saveSettings()
{
    QJsonObject obj;
    obj["isVerticalFretboard"] = settings_.isVerticalFretboard;
    obj["stringCount"] = settings_.stringCount;
    obj["fretCount"] = settings_.fretCount;
    obj["noteSpeed"] = settings_.noteSpeed;
    obj["spawnInterval"] = settings_.spawnInterval;
    obj["trajectoryType"] = settings_.trajectoryType;
    
    QFile file(QDir::home().filePath(".guitar_hero_game.json"));
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(obj).toJson());
    }
}

void GameWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    
    scoreLabel_->setGeometry(20, 20, 100, 35);
    comboLabel_->setGeometry(130, 20, 100, 35);
    missesLabel_->setGeometry(240, 20, 100, 35);
    backButton_->setGeometry(width() - 90, 20, 70, 35);
    
    initFretboard();
}

void GameWidget::initFretboard()
{
    int w = 350;
    int h = 400;
    int x = (width() - w) / 2;
    int y = (height() - h) / 2;
    
    fretboardRect_ = QRect(x, y, w, h);
    strings_.clear();
    
    for (int i = 0; i < settings_.stringCount; i++) {
        qreal tx = (qreal)i / (settings_.stringCount - 1);
        qreal startX = x + tx * w;
        
        if (settings_.isVerticalFretboard) {
            // Вертикальный гриф - струны сверху вниз
            strings_.append(QLine(startX, y, startX, y + h));
        } else {
            // Наклонный гриф - струны от дальнего верхнего края к ближнему нижнему
            qreal perspectiveFactor = 0.6;
            qreal topWidth = w * perspectiveFactor;
            qreal topX = x + (w - topWidth) / 2;
            
            qreal startXTop = topX + tx * topWidth;
            qreal startXBottom = x + tx * w;
            
            // Струны идут от верхнего края (дальняя точка) к нижнему (ближняя к игроку)
            strings_.append(QLine(startXTop, y, startXBottom, y + h));
        }
    }
}

void GameWidget::spawnNote()
{
    if (!isRunning_) return;
    
    int stringIndex = QRandomGenerator::global()->bounded(settings_.stringCount);
    
    GameNote note;
    note.stringIndex = stringIndex;
    note.progress = 0.0;  // Начинаем с 0 (дальний край)
    note.active = true;
    note.hit = false;
    note.color = stringColors_[stringIndex % stringColors_.size()];
    
    activeNotes_.append(note);
}

QPoint GameWidget::getPointOnLine(const QLine& line, qreal progress)
{
    return QPoint(
        line.x1() + (line.x2() - line.x1()) * progress,
        line.y1() + (line.y2() - line.y1()) * progress
    );
}

void GameWidget::updateGame()
{
    if (!isRunning_) return;
    
    initFretboard();
    
    for (int i = activeNotes_.size() - 1; i >= 0; i--) {
        GameNote& note = activeNotes_[i];
        
        if (note.hit) {
            activeNotes_.removeAt(i);
            continue;
        }
        
        // Увеличиваем прогресс (ноты движутся от 0 к 1)
        note.progress += 0.008 * settings_.noteSpeed;
        
        // Проверка на пропуск (достигли зоны попадания)
        if (note.progress >= 1.0) {
            combo_ = 0;
            misses_++;
            updateScore();
            activeNotes_.removeAt(i);
        }
    }
    
    update();
}

void GameWidget::checkHit(int stringIndex)
{
    if (!isRunning_) return;
    
    initFretboard();
    
    for (int i = 0; i < activeNotes_.size(); i++) {
        GameNote& note = activeNotes_[i];
        if (note.hit) continue;
        if (note.stringIndex != stringIndex) continue;
        
        // Проверяем, близко ли нота к зоне попадания (progress > 0.85)
        if (note.progress > 0.85 && note.progress < 1.05) {
            note.hit = true;
            combo_++;
            score_ += 100 * combo_;
            updateScore();
            break;
        }
    }
}

void GameWidget::updateScore()
{
    scoreLabel_->setText(QString("%1").arg(score_));
    comboLabel_->setText(QString("x%1").arg(combo_));
    missesLabel_->setText(QString("%1").arg(misses_));
}

void GameWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    painter.fillRect(rect(), QColor(15, 10, 25));
    
    drawFretboard(painter);
    drawNotes(painter);
    drawHitZone(painter);   
}

void GameWidget::drawFretboard(QPainter &painter)
{
    initFretboard();
    
    painter.fillRect(fretboardRect_, QColor(50, 35, 20));
    painter.setPen(QPen(QColor(255, 107, 53), 3));
    painter.drawRect(fretboardRect_);
    
    if (settings_.isVerticalFretboard) {
        // Лады для вертикального грифа (горизонтальные линии)
        painter.setPen(QPen(QColor(180, 160, 120), 2));
        for (int f = 1; f <= settings_.fretCount; f++) {
            qreal t = (qreal)f / (settings_.fretCount + 0.5);
            qreal y = fretboardRect_.y() + t * fretboardRect_.height();
            
            painter.drawLine(QPointF(fretboardRect_.x(), y), 
                            QPointF(fretboardRect_.x() + fretboardRect_.width(), y));
            
            painter.setPen(QPen(QColor(255, 215, 0), 1));
            painter.drawText(QPointF(fretboardRect_.x() - 22, y - 3), QString::number(f));
            painter.setPen(QPen(QColor(180, 160, 120), 2));
        }
    } else {
        // Лады для наклонного грифа (с перспективой)
        painter.setPen(QPen(QColor(180, 160, 120), 2));
        qreal perspectiveFactor = 0.6;
        qreal topWidth = fretboardRect_.width() * perspectiveFactor;
        qreal topX = fretboardRect_.x() + (fretboardRect_.width() - topWidth) / 2;
        
        for (int f = 1; f <= settings_.fretCount; f++) {
            qreal t = (qreal)f / (settings_.fretCount + 0.5);
            qreal y = fretboardRect_.y() + t * fretboardRect_.height();
            
            // Ширина на текущей высоте (линейная интерполяция)
            qreal currentWidth = topWidth + (fretboardRect_.width() - topWidth) * t;
            qreal currentX = topX + (fretboardRect_.x() - topX) * t;
            
            painter.drawLine(QPointF(currentX, y), QPointF(currentX + currentWidth, y));
            
            painter.setPen(QPen(QColor(255, 215, 0), 1));
            painter.drawText(QPointF(currentX - 22, y - 3), QString::number(f));
            painter.setPen(QPen(QColor(180, 160, 120), 2));
        }
    }
    
    // Струны
    for (int i = 0; i < strings_.size(); i++) {
        painter.setPen(QPen(stringColors_[i], 2.5));
        painter.drawLine(strings_[i]);
        
        painter.setPen(QPen(stringColors_[i], 1));
        QString keyChar;
        if (i == 0) keyChar = "A";
        else if (i == 1) keyChar = "S";
        else if (i == 2) keyChar = "D";
        else if (i == 3) keyChar = "F";
        else keyChar = "G";
        
        QPoint endPoint = strings_[i].p2();
        painter.drawText(QPointF(endPoint.x() - 8, endPoint.y() + 18), keyChar);
    }
}

void GameWidget::drawNotes(QPainter &painter)
{
    for (const GameNote& note : activeNotes_) {
        if (note.hit) continue;
        
        QLine string = strings_[note.stringIndex];
        QPoint pos = getPointOnLine(string, note.progress);
        QPointF posF = QPointF(pos);
        
        painter.save();
        
        // Размер ноты зависит от прогресса (для эффекта перспективы)
        qreal baseSize = settings_.isVerticalFretboard ? 12.0 : 8.0;
        qreal sizeMultiplier = settings_.isVerticalFretboard ? 1.0 : (0.5 + note.progress * 1.5);
        qreal noteSize = baseSize * sizeMultiplier;
        qreal glowSize = noteSize * 1.8;
        qreal innerSize = noteSize * 0.4;
        
        // Свечение
        QRadialGradient glow(posF, glowSize);
        glow.setColorAt(0, note.color.lighter(150));
        glow.setColorAt(1, Qt::transparent);
        painter.setBrush(glow);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(posF, glowSize, glowSize);
        
        // Основной кружок
        painter.setBrush(QBrush(note.color));
        painter.setPen(QPen(note.color.darker(), 2));
        painter.drawEllipse(posF, noteSize, noteSize);
        
        // Внутренний кружок
        painter.setBrush(QBrush(note.color.lighter(140)));
        painter.drawEllipse(posF, innerSize, innerSize);
        
        painter.restore();
    }
}

void GameWidget::drawHitZone(QPainter &painter)
{
    initFretboard();
    
    if (settings_.isVerticalFretboard) {
        // Вертикальный гриф - полоса внизу
        painter.setBrush(QBrush(QColor(255, 107, 53, 80)));
        painter.setPen(QPen(QColor(255, 215, 0), 2));
        painter.drawRect(QRectF(fretboardRect_.x(), 
                                fretboardRect_.y() + fretboardRect_.height() - 35,
                                fretboardRect_.width(), 30));
    } else {
        // Наклонный гриф - кружки в конце каждой струны (ближний край)
        for (int i = 0; i < strings_.size(); i++) {
            QPoint endPoint = strings_[i].p2();
            QPointF endPointF = QPointF(endPoint);
            
            painter.setBrush(QBrush(QColor(255, 107, 53, 100)));
            painter.setPen(QPen(QColor(255, 215, 0), 2));
            painter.drawEllipse(endPointF, 22, 22);
            
            painter.setBrush(QBrush(QColor(255, 215, 0, 150)));
            painter.drawEllipse(endPointF, 10, 10);
            
            // Добавляем свечение для зоны попадания
            QRadialGradient hitGlow(endPointF, 25);
            hitGlow.setColorAt(0, QColor(255, 215, 0, 80));
            hitGlow.setColorAt(1, QColor(255, 215, 0, 0));
            painter.setBrush(hitGlow);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(endPointF, 25, 25);
        }
    }
}

void GameWidget::keyPressEvent(QKeyEvent *event)
{
    int key = event->key();
    
    if (key == Qt::Key_Escape) {
        emit backToMenu();
        return;
    }
    
    if (keyMapping_.contains(key)) {
        checkHit(keyMapping_[key]);
    }
}