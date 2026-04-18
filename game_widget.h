#ifndef GAME_WIDGET_H
#define GAME_WIDGET_H

#include <QWidget>
#include <QTimer>
#include <QVector>
#include <QPainter>
#include <QKeyEvent>
#include <QRandomGenerator>
#include <QJsonObject>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QLabel>
#include <QPushButton>

struct GameNote {
    int stringIndex;
    qreal progress;  // 0 = дальний край (верх), 1 = ближний край (низ/зона попадания)
    bool active;
    bool hit;
    QColor color;
};

struct GameSettings {
    bool isVerticalFretboard;
    int stringCount;
    int fretCount;
    int noteSpeed;
    int spawnInterval;
    int trajectoryType;  // Тип траектории для screensaver
};

class GameWidget : public QWidget
{
    Q_OBJECT

public:
    explicit GameWidget(QWidget *parent = nullptr);
    ~GameWidget();

    void startGame();
    void stopGame();
    void loadSettings();
    void saveSettings();
    
    GameSettings settings_;

signals:
    void backToMenu();

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void spawnNote();
    void updateGame();

private:
    void initFretboard();
    void drawFretboard(QPainter &painter);
    void drawNotes(QPainter &painter);
    void drawHitZone(QPainter &painter);
    void checkHit(int stringIndex);
    void updateScore();
    QPoint getPointOnLine(const QLine& line, qreal progress);

    QTimer* gameTimer_;
    QTimer* spawnTimer_;
    QVector<GameNote> activeNotes_;
    
    QMap<int, int> keyMapping_;
    QVector<QColor> stringColors_;
    
    int score_;
    int combo_;
    int misses_;
    
    // Параметры грифа
    QRect fretboardRect_;
    QVector<QLine> strings_;
    
    QLabel* scoreLabel_;
    QLabel* comboLabel_;
    QLabel* missesLabel_;
    QPushButton* backButton_;
    
    bool isRunning_;
};

#endif