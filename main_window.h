#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <QMainWindow>
#include <QStackedWidget>
#include "database_manager.h"

class MenuWidget;
class GameWidget;
class HighScoresWidget;
class OptionsWidget;
class SongSelectWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void setBackground(const QString &imagePath);
    QString playerName() const { return playerName_; }
    void setPlayerName(const QString &name);
    int volume() const { return volume_; }
    QString currentBackground() const { return currentBackground_; }
    GameWidget* gameWidget() { return gameWidget_; }
    
    void saveSettings();
    void loadSettings();

signals:
    void backgroundChanged(const QString &path);

private slots:
    void showMenu();
    void showHighScores();
    void showOptions();
    void showSongSelect();
    void startGame(const QString &song, int difficulty);
    void exitGame();
    void onGameFinished(int score, int maxCombo, int perfectHits, 
                        const QString &song, int difficulty);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QPixmap rawBgPixmap_;   // original (unscaled) background
    QStackedWidget *stackedWidget_;
    
    MenuWidget *menuWidget_;
    GameWidget *gameWidget_;
    HighScoresWidget *highScoresWidget_;
    OptionsWidget *optionsWidget_;
    SongSelectWidget *songSelectWidget_;
    
    QString currentBackground_;
    QString playerName_;
    int volume_;
    
    void setupUI();
    void applyBackground();
    void applyScaledBackground();  // rescale rawBgPixmap_ to current size
};

#endif