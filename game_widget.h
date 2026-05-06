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
#include <QJsonArray>
#include <QFile>
#include <QDir>
#include <QLabel>
#include <QPushButton>
#include <QMap>
#include <QKeySequence>

// ─── Data Structures ──────────────────────────────────────────────────────────

// A note falling down a lane
struct GameNote {
    int   lane;         // 0..laneCount-1
    float y;            // pixel Y of note center
    bool  hit;          // successfully hit → schedule removal
    bool  missed;       // passed hit zone → grey, then remove
    bool  isHold;       // hold note with tail
    float holdLength;   // remaining tail length in pixels
    bool  isHolding;    // player currently holds the key on this note
    bool  isStar;       // gold star note (double points)
    QColor color;
};

// Floating "PERFECT!" / "GOOD!" / "MISS" text above the hit zone
struct HitEffect {
    QString text;
    float   x;
    float   y;
    float   alpha;      // 0-255
    QColor  color;
    int     lifetime;   // frames remaining
};

// Game configuration (saved/loaded from JSON)
struct GameSettings {
    int laneCount;              // 3, 4, or 5
    int noteSpeed;              // pixels per frame (set by difficulty)
    int spawnInterval;          // ms between note spawns
    QMap<int, int> keyMapping;  // lane index → Qt::Key code
};

// ─── Widget ───────────────────────────────────────────────────────────────────

class GameWidget : public QWidget
{
    Q_OBJECT

public:
    explicit GameWidget(QWidget *parent = nullptr);
    ~GameWidget();

    void startGame(const QString &song, int difficulty,
                   const QString &playerName = "Player");
    void stopGame();
    void pauseGame();
    void resumeGame();
    void loadSettings();
    void saveSettings();

    GameSettings  settings_;
    GameSettings& getSettings() { return settings_; }

signals:
    void backToMenu();
    void gameFinished(int score, int maxCombo, int perfectHits,
                      const QString &song, int difficulty);
    void scoreChanged(int score, int combo, int multiplier);

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void spawnNote();
    void updateGame();

private:
    // ── Layout helpers ──
    QRect  getFretboardRect() const;
    QRect  getLaneRect(int lane) const;
    float  getHitZoneY()       const;

    // ── Drawing ──
    void drawFretboard(QPainter &p);
    void drawNotes(QPainter &p);
    void drawHitZone(QPainter &p);
    void drawButtons(QPainter &p);
    void drawHitEffects(QPainter &p);
    void drawPauseOverlay(QPainter &p);

    // ── Gameplay ──
    void pressLane(int lane);
    void releaseLane(int lane);
    void registerHit(bool perfect, int lane, bool isStar);
    void registerMiss(int lane);
    void addHitEffect(const QString &text, int lane, QColor color);
    void updateScore();
    int  getCurrentMultiplier() const;

    // ── Timers ──
    QTimer *gameTimer_;
    QTimer *spawnTimer_;

    // ── State ──
    QVector<GameNote>   activeNotes_;
    QVector<HitEffect>  hitEffects_;
    QVector<QColor>     laneColors_;
    QMap<int, bool>     lanePressed_;   // is lane key currently held?

    int  score_;
    int  combo_;
    int  maxCombo_;
    int  misses_;
    int  perfectHits_;
    bool isPaused_;
    bool isRunning_;

    QString currentSong_;
    QString playerName_;
    int     difficulty_;

    // ── HUD widgets ──
    QLabel      *scoreLabel_;
    QLabel      *comboLabel_;
    QLabel      *multiplierLabel_;
    QLabel      *songLabel_;
    QPushButton *backButton_;
    QPushButton *pauseButton_;
};

#endif // GAME_WIDGET_H
