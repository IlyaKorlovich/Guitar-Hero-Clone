#include "screensaver.h"
#include <QApplication>
#include <QScreen>
#include <QLinearGradient>
#include <QPainterPath>

ScreenSaver::ScreenSaver(QWidget *parent)
    : QWidget(parent)
    , animationTimer(nullptr)
    , currentAngle(0.0)
    , currentProgress(0.0)
    , trajectoryType(0)
    , frameCount(0)
{
    // Устанавливаем черный фон
    setStyleSheet("background-color: black;");
    setAutoFillBackground(true);
    
    // Настройка окна
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    // Убираем нативную строку меню macOS
    
    loadResources();
    setupUI();
    setupTimer();
    initNotes();
    
    // Устанавливаем размер окна по размеру экрана
    QScreen *screen = QApplication::primaryScreen();
    if (screen) {
        QRect screenGeometry = screen->geometry();
        resize(screenGeometry.width(), screenGeometry.height());
    }
}

ScreenSaver::~ScreenSaver()
{
    if (animationTimer) {
        animationTimer->stop();
    }
}

void ScreenSaver::loadResources()
{
    // Загружаем изображения из ресурсов
    backgroundPixmap = QPixmap(":/images/background.png");
    guitarPixmap = QPixmap(":/images/guitar.png");
    
    // Отрисовываем назавние игры и ноты
    titlePixmap = QPixmap(600, 200);
    titlePixmap.fill(Qt::transparent);
    QPainter p(&titlePixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
        
    // Тень текста
    QFont titleFont("Arial Black", 52, QFont::Bold);
    p.setFont(titleFont);
    p.setPen(QPen(QColor(0, 0, 0, 150), 4));
        p.drawText(titlePixmap.rect().adjusted(4, 4, 4, 4),Qt::AlignHCenter | Qt::AlignVCenter, "GUITAR HERO");
        
    // Основной текст с градиентом
    QLinearGradient textGrad(0, 0, 600, 0);
    textGrad.setColorAt(0, QColor(255, 215, 0));
    textGrad.setColorAt(0.3, QColor(255, 180, 0));
    textGrad.setColorAt(0.5, QColor(255, 230, 100));
    textGrad.setColorAt(0.7, QColor(255, 180, 0));
    textGrad.setColorAt(1, QColor(255, 215, 0));
        
    QPen textPen(QBrush(textGrad), 3);
    p.setPen(textPen);
    p.drawText(titlePixmap.rect().adjusted(0, -30, 0, -30),Qt::AlignHCenter | Qt::AlignVCenter, "GUITAR HERO");
        
    // Подзаголовок
    QFont subtitleFont("Arial", 22, QFont::Bold);
    p.setFont(subtitleFont);
    p.setPen(QPen(QColor(255, 140, 0, 180), 2));
    p.drawText(titlePixmap.rect().adjusted(0, 40, 0, 40),Qt::AlignHCenter | Qt::AlignVCenter, "★ ROCK THE STAGE ★");
        
    p.end();
    
    // Создаем музыкальные ноты
    notePixmap = QPixmap(40, 60);
    notePixmap.fill(Qt::transparent);
    QPainter q(&notePixmap);
    q.setRenderHint(QPainter::Antialiasing);
        
    // Тень ноты
    q.setPen(QPen(QColor(0, 0, 0, 100), 3));
    q.setBrush(QBrush(QColor(0, 0, 0, 50)));
    q.drawEllipse(12, 37, 16, 14);
    q.drawLine(25, 42, 25, 12);
        
    // Основная нота
    QLinearGradient noteGrad(0, 35, 0, 50);
    noteGrad.setColorAt(0, QColor(255, 230, 50));
    noteGrad.setColorAt(1, QColor(255, 180, 0));
    q.setPen(QPen(QColor(255, 215, 0), 2));
    q.setBrush(QBrush(noteGrad));
    q.drawEllipse(10, 35, 16, 14);
        
    // Палочка ноты
    q.setPen(QPen(QColor(255, 215, 0), 2.5));
    q.drawLine(25, 40, 25, 10);
        
    // Флажок ноты
    QPainterPath flag;
    flag.moveTo(25, 10);
    flag.cubicTo(30, 15, 40, 5, 38, 18);
    flag.cubicTo(35, 15, 30, 18, 25, 20);
    q.setBrush(QBrush(QColor(255, 215, 0, 200)));
    q.drawPath(flag);
        
    q.end();
    
    // Масштабируем изображения если нужно
    if (!guitarPixmap.isNull() && guitarPixmap.width() > 200) {
        guitarPixmap = guitarPixmap.scaled(200, 300, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (!titlePixmap.isNull() && titlePixmap.width() > 600) {
        titlePixmap = titlePixmap.scaled(600, 200, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (!notePixmap.isNull() && notePixmap.width() > 40) {
        notePixmap = notePixmap.scaled(40, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
}

void ScreenSaver::setupUI()
{
    trajectoryCombo = new QComboBox(this);
    trajectoryCombo->addItem("🎸 Круговая траектория");
    trajectoryCombo->addItem("🎵 Синусоидальная траектория");
    trajectoryCombo->addItem("🎼 Траектория восьмёрка");
    
    trajectoryCombo->setStyleSheet(
        "QComboBox {"
        "   background-color: rgba(20, 0, 30, 200);"
        "   color: #FFD700;"
        "   border: 2px solid #FF4500;"
        "   border-radius: 15px;"
        "   padding: 12px 20px;"
        "   font-size: 18px;"
        "   font-weight: bold;"
        "   min-width: 350px;"
        "   font-family: 'Arial';"
        "}"
        "QComboBox:hover {"
        "   background-color: rgba(40, 0, 60, 200);"
        "   border: 2px solid #FFD700;"
        "}"
        "QComboBox::drop-down {"
        "   border: none;"
        "   width: 30px;"
        "}"
        "QComboBox::down-arrow {"
        "   image: none;"
        "   border-left: 5px solid transparent;"
        "   border-right: 5px solid transparent;"
        "   border-top: 8px solid #FFD700;"
        "   margin-right: 10px;"
        "}"
        "QComboBox QAbstractItemView {"
        "   background-color: rgba(20, 0, 30, 230);"
        "   color: #FFD700;"
        "   selection-background-color: #FF4500;"
        "   border: 1px solid #FF4500;"
        "   font-size: 16px;"
        "   padding: 5px;"
        "}"
    );
    trajectoryCombo->move(0, 40);
    
    connect(trajectoryCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ScreenSaver::onTrajectoryChanged);
}

void ScreenSaver::setupTimer()
{
    animationTimer = new QTimer(this);
    connect(animationTimer, &QTimer::timeout, this, &ScreenSaver::updateAnimation);
    animationTimer->start(33); // ~30 fps для плавной анимации
}

void ScreenSaver::initNotes()
{
    notes.clear();
    for(int i = 0; i < 8; ++i) {
        FloatingNote note;
        note.active = false;
        note.scale = 1.0;
        note.alpha = 1.0;
        note.speed = 2.0 + (QRandomGenerator::global()->generateDouble() * 2.0);
        note.wobble = 0;
        notes.append(note);
    }
}

void ScreenSaver::updateAnimation()
{
    frameCount++;
    
    // Обновляем анимацию в зависимости от траектории
    switch(trajectoryType) {
        case 0: // Круговая
            currentAngle += 0.03;
            if(currentAngle > 2 * M_PI) currentAngle -= 2 * M_PI;
            break;
        case 1: // Синусоида
            currentProgress += 0.02;
            if(currentProgress > 4 * M_PI) currentProgress = 0;
            break;
        case 2: // Восьмерка
            currentAngle += 0.025;
            if(currentAngle > 2 * M_PI) currentAngle -= 2 * M_PI;
            break;
    }
    
    // Обновляем плавающие ноты
    for(int i = 0; i < notes.size(); ++i) {
        if(notes[i].active) {
            notes[i].position.ry() -= notes[i].speed;
            notes[i].position.rx() += notes[i].wobble;
            notes[i].scale -= 0.005;
            notes[i].alpha -= 0.01;
            
            if(notes[i].position.y() < -100 || notes[i].alpha <= 0) {
                notes[i].active = false;
            }
        } else if(QRandomGenerator::global()->bounded(20) == 0) {
            // Активируем новую ноту от позиции гитары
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
                QRandomGenerator::global()->bounded(40) - 20,
                QRandomGenerator::global()->bounded(20) - 10
            );
            notes[i].active = true;
            notes[i].scale = 1.0;
            notes[i].alpha = 1.0;
            notes[i].speed = 2.0 + (QRandomGenerator::global()->generateDouble() * 2.0);
            notes[i].wobble = (QRandomGenerator::global()->generateDouble() - 0.5) * 2.0;
        }
    }
    
    update(); // Перерисовываем виджет
}

void ScreenSaver::onTrajectoryChanged(int index)
{
    trajectoryType = index;
    currentAngle = 0;
    currentProgress = 0;
}

void ScreenSaver::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    
    drawBackground(painter);
    drawEffects(painter);
    drawTitle(painter);
    drawGuitar(painter);
    drawNotes(painter);
}

void ScreenSaver::drawBackground(QPainter &painter)
{
    painter.save();
    painter.setOpacity(0.4);
    // Масштабируем фоновое изображение под размер окна
    QPixmap scaledBg = backgroundPixmap.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    painter.drawPixmap(rect(), scaledBg);
    painter.restore();
}

void ScreenSaver::drawEffects(QPainter &painter)
{
    // Основное свечение в центре экрана
    QRadialGradient glowGradient(centerPoint, 300);
    glowGradient.setColorAt(0, QColor(255, 69, 0, 40));
    glowGradient.setColorAt(0.4, QColor(255, 140, 0, 20));
    glowGradient.setColorAt(1, QColor(0, 0, 0, 0));
    painter.setBrush(glowGradient);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(centerPoint, 300, 300);
    
    // Второе свечение поменьше
    QRadialGradient glowGradient2(centerPoint, 200);
    glowGradient2.setColorAt(0, QColor(255, 215, 0, 30));
    glowGradient2.setColorAt(1, QColor(0, 0, 0, 0));
    painter.setBrush(glowGradient2);
    painter.drawEllipse(centerPoint, 200, 200);
    
    // Анимированные частицы вокруг центра
    painter.setPen(Qt::NoPen);
    for(int i = 0; i < 30; ++i) {
        qreal angle = (frameCount * 0.015) + (i * 2 * M_PI / 30);
        qreal radius = 220 + 40 * qSin(frameCount * 0.04 + i * 0.5);
        QPointF particlePos(
            centerPoint.x() + radius * qCos(angle),
            centerPoint.y() + radius * qSin(angle)
        );
        
        int alpha = 80 + 70 * qSin(frameCount * 0.08 + i);
        int size = 2 + qAbs(qSin(frameCount * 0.1 + i)) * 3;
        painter.setBrush(QColor(255, 215, 0, alpha));
        painter.drawEllipse(particlePos, size, size);
    }
}

void ScreenSaver::drawTitle(QPainter &painter)
{

        int titleX = (width() - titlePixmap.width()) / 2;
        int titleY = 30;
        
        // Пульсирующий эффект для заголовка
        qreal pulse = 1.0 + 0.03 * qSin(frameCount * 0.05);
        
        painter.save();
        painter.translate(width() / 2, titleY + titlePixmap.height() / 2);
        painter.scale(pulse, pulse);
        painter.translate(-titlePixmap.width() / 2, -titlePixmap.height() / 2);
        
        // Тень заголовка
        painter.setOpacity(0.5);
        painter.drawPixmap(3, 3, titlePixmap);
        
        // Основной заголовок
        painter.setOpacity(1.0);
        painter.drawPixmap(0, 0, titlePixmap);
        
        painter.restore();
}


void ScreenSaver::drawGuitar(QPainter &painter)
{

        QPointF guitarPos;
        
        // Вычисляем позицию в зависимости от траектории
        switch(trajectoryType) {
            case 0: // Круговая
                guitarPos = calculateCirclePosition(currentAngle) + centerPoint;
                break;
            case 1: // Синусоида
                guitarPos = calculateSinePosition(currentProgress) + centerPoint;
                break;
            case 2: // Восьмерка
                guitarPos = calculateEightPosition(currentAngle) + centerPoint;
                break;
        }
        
        painter.save();
        
        // Внешнее свечение вокруг гитары
        QRadialGradient guitarGlow(guitarPos, 150);
        guitarGlow.setColorAt(0, QColor(255, 215, 0, 60));
        guitarGlow.setColorAt(0.5, QColor(255, 140, 0, 30));
        guitarGlow.setColorAt(1, QColor(255, 215, 0, 0));
        painter.setBrush(guitarGlow);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(guitarPos, 150, 150);
        
        // Вращение гитары
        qreal rotation = currentAngle * 25; // Небольшое покачивание
        
        // Тень гитары
        painter.setOpacity(0.3);
        painter.translate(guitarPos.x() + 8, guitarPos.y() + 8);
        painter.rotate(rotation);
        painter.drawPixmap(-guitarPixmap.width()/2, -guitarPixmap.height()/2, guitarPixmap);
        
        // Основное изображение гитары
        painter.setOpacity(1.0);
        painter.resetTransform();
        painter.translate(guitarPos);
        painter.rotate(rotation);
        
        // Рисуем гитару без прямоугольной рамки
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
            
            // Свечение ноты
            QRadialGradient noteGlow(QPointF(0, 0), 30);
            noteGlow.setColorAt(0, QColor(255, 215, 0, 50));
            noteGlow.setColorAt(1, QColor(255, 215, 0, 0));
            painter.setBrush(noteGlow);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(QPointF(0, 0), 30, 30);
            
            // Рисуем ноту
            painter.drawPixmap(-notePixmap.width()/2, -notePixmap.height()/2, notePixmap);
            
            painter.restore();
        }
    }
}

QPointF ScreenSaver::calculateCirclePosition(qreal angle)
{
    qreal radius = fmin(width(), height()) * 0.3; // Адаптивный радиус
    return QPointF(radius * qCos(angle), radius * qSin(angle));
}

QPointF ScreenSaver::calculateSinePosition(qreal progress)
{
    qreal amplitude = fmin(width(), height()) * 0.25;
    qreal width_range = width() * 0.6;
    qreal x = (progress / (4 * M_PI)) * width_range - width_range/2;
    qreal y = amplitude * qSin(progress * 3.0);
    return QPointF(x, y);
}

QPointF ScreenSaver::calculateEightPosition(qreal angle)
{
    qreal scale = fmin(width(), height()) * 0.3;
    qreal x = scale * qCos(angle);
    qreal y = scale * qSin(2 * angle) / 2;
    return QPointF(x, y);
}

void ScreenSaver::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    widgetSize = size();
    centerPoint = QPointF(widgetSize.width() / 2, widgetSize.height() / 2);
}

void ScreenSaver::keyPressEvent(QKeyEvent *event)
{
    emit keyPressed();
    if(event->key() == Qt::Key_Escape) {
        close();
    }
    QWidget::keyPressEvent(event);
}

void ScreenSaver::mousePressEvent(QMouseEvent *event)
{
    emit mousePressed();
    QWidget::mousePressEvent(event);
}