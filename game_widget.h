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
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QCoreApplication>

// ─── Data Structures ──────────────────────────────────────────────────────────

struct GameNote {
    int   lane;
    float tProgress;
    float y;
    bool  hit;
    bool  missed;
    bool  isHold;
    float holdLength;
    bool  isHolding;
    bool  isStar;
    QColor color;
};

struct HitEffect {
    QString text;
    float   x;
    float   y;
    float   alpha;
    QColor  color;
    int     lifetime;
};

struct GameSettings {
    int  laneCount;
    int  noteSpeed;
    int  spawnInterval;
    QMap<int, int> keyMapping;
    bool perspectiveEnabled;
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
    void hideFinishOverlay();

    GameSettings  settings_;
    GameSettings& getSettings() { return settings_; }
    
    void setVolume(int volume);
    void setBackgroundPixmap(const QPixmap &px);
    void resetDefaultBackground();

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
    void showEvent(QShowEvent *event) override;

private slots:
    void spawnNote();
    void updateGame();
    void onCountdownTick();
    void onClockTick();
    void onMediaStatusChanged(QMediaPlayer::MediaStatus status);

private:
    // ── Flat layout helpers ──
    QRect  getFretboardRect() const;
    QRect  getLaneRect(int lane) const;
    float  getHitZoneY()       const;

    // ── Perspective helpers ──
    static constexpr float FAR_WIDTH_RATIO  = 0.18f;
    static constexpr float NEAR_WIDTH_RATIO = 0.82f;
    static constexpr float VP_Y_RATIO       = 0.62f;
    float getFretboardHeight() const;
    float getHitZoneT() const;
    float screenY(float t) const;
    float screenX(int lane, float t) const;
    float laneLeftEdge(int lane, float t) const;
    float getLaneTotalWidth(float t) const;
    float getScale(float t) const;

    // ── Drawing ──
    void drawFretboard(QPainter &p);
    void drawNotes(QPainter &p);
    void drawHitZone(QPainter &p);
    void drawButtons(QPainter &p);
    void drawHitEffects(QPainter &p);
    void drawPauseOverlay(QPainter &p);
    void drawFinishOverlay(QPainter &p);

    // ── Gameplay ──
    void pressLane(int lane);
    void releaseLane(int lane);
    void registerHit(bool perfect, int lane, bool isStar);
    void registerMiss(int lane);
    void addHitEffect(const QString &text, int lane, QColor color);
    void updateScore();
    int  getCurrentMultiplier() const;
    void updatePressAnimations();
    void updateLayout();

    // ── Audio & Countdown ──
    void startCountdown();
    void startMusicAndGame();
    void showFinishOverlay();

    // ── Timers ──
    QTimer *gameTimer_;
    QTimer *spawnTimer_;
    QTimer *countdownTimer_;

    // ── State ──
    QVector<GameNote>   activeNotes_;
    QVector<HitEffect>  hitEffects_;
    QVector<QColor>     laneColors_;
    QMap<int, bool>     lanePressed_;
    QMap<int, float>    lanePressAnim_;

    int  score_;
    int  combo_;
    int  maxCombo_;
    int  misses_;
    int  perfectHits_;
    bool isPaused_;
    bool isRunning_;
    bool isFinished_;
    bool perspectiveEnabled_;

    QString currentSong_;
    QString playerName_;
    int     difficulty_;
    float   fbHeight_;

    QPixmap customBgPixmap_;
    bool    customBackground_ = false;

    // ── HUD widgets ──
    QLabel      *scoreLabel_;
    QLabel      *comboLabel_;
    QLabel      *multiplierLabel_;
    QLabel      *songLabel_;
    QLabel      *timeLabel_;        // обратный отсчёт времени
    QPushButton *backButton_;
    QPushButton *pauseButton_;

    // ── Countdown ──
    int     countdownValue_;
    QLabel *countdownLabel_;

    // ── Song duration / time remaining ──
    QTimer *clockTimer_;       // тикает каждую секунду во время игры
    int     songDurationSec_;  // полная длина песни в секундах
    int     elapsedSec_;       // сколько секунд прошло

    // ── Finish overlay widgets ──
    QLabel      *finishScoreLabel_;
    QLabel      *finishComboLabel_;
    QPushButton *finishMenuButton_;

    // ── Audio ──
    QMediaPlayer *mediaPlayer_;
    QAudioOutput *audioOutput_;
    QMap<QString, QString> songFileMap_;
    QMap<QString, int>     songBpmMap_;   // BPM для каждой песни
};

#endif // GAME_WIDGET_H