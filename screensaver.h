#ifndef SCREENSAVER_H
#define SCREENSAVER_H

#include <QWidget>
#include <QTimer>
#include <QComboBox>
#include <QPainter>
#include <QPixmap>
#include <QtMath>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QVector>
#include <QPointF>
#include <QDebug>

struct FloatingNote {
    QPointF position;
    qreal scale;
    qreal alpha;
    bool active;
    qreal speed;
    qreal wobble;
};

class ScreenSaver : public QWidget
{
    Q_OBJECT

public:
    explicit ScreenSaver(QWidget *parent = nullptr);
    ~ScreenSaver();

signals:
    void keyPressed();
    void mousePressed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void updateAnimation();
    void onTrajectoryChanged(int index);

private:
    void setupUI();
    void setupTimer();
    void loadResources();
    void initNotes();
    
    QPointF calculateCirclePosition(qreal angle);
    QPointF calculateSinePosition(qreal progress);
    QPointF calculateEightPosition(qreal angle);
    
    void drawBackground(QPainter &painter);
    void drawTitle(QPainter &painter);
    void drawGuitar(QPainter &painter);
    void drawNotes(QPainter &painter);
    void drawEffects(QPainter &painter);

    QComboBox *trajectoryCombo;
    QTimer *animationTimer;
    
    // Ресурсы
    QPixmap backgroundPixmap;
    QPixmap guitarPixmap;
    QPixmap titlePixmap;
    QPixmap notePixmap;
    
    // Параметры анимации
    qreal currentAngle;
    qreal currentProgress;
    int trajectoryType; // 0-circle, 1-sine, 2-eight
    
    // Геометрия
    QSize widgetSize;
    QPointF centerPoint;
    
    // Плавающие ноты
    QVector<FloatingNote> notes;
    int frameCount;
};

#endif 