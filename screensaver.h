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
#include <QPushButton>
#include "game_widget.h"
#include "settings_dialog.h"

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

    enum AppState {
        STATE_MENU,
        STATE_SCREENSAVER,
        STATE_GAME
    };

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void updateAnimation();
    void onPlayClicked();
    void onSettingsClicked();
    void onBackToMenu();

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
    void drawMenuButtons(QPainter &painter);

    QTimer *animationTimer;
    QPushButton *playButton;
    QPushButton *settingsButton;
    
    GameWidget* gameWidget_;
    AppState currentState_;
    
    QPixmap backgroundPixmap;
    QPixmap guitarPixmap;
    QPixmap titlePixmap;
    QPixmap notePixmap;
    
    qreal currentAngle;
    qreal currentProgress;
    
    QSize widgetSize;
    QPointF centerPoint;
    
    QVector<FloatingNote> notes;
    int frameCount;
};

#endif