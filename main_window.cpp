#include "main_window.h"
#include "menu_widget.h"
#include "game_widget.h"
#include "high_scores_widget.h"
#include "options_widget.h"
#include "song_select_widget.h"
#include <QApplication>
#include <QScreen>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QPalette>
#include <QPixmap>
#include <QPainter>
#include <QResizeEvent>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , stackedWidget_(new QStackedWidget(this))
    , currentBackground_("")
    , playerName_("Player")
    , volume_(80)
{
    setWindowTitle("Guitar Hero");
    
    // Устанавливаем размер как у screensaver
    QScreen *screen = QApplication::primaryScreen();
    if (screen) {
        QRect screenGeometry = screen->geometry();
        resize(screenGeometry.width(), screenGeometry.height());
    }
    
    // No global stylesheet — we use palette + per-widget styles
    setAutoFillBackground(true);
    
    loadSettings();
    setupUI();
    
    // Применяем фон если есть
    if (!currentBackground_.isEmpty()) {
        applyBackground();
    }
}

MainWindow::~MainWindow()
{
    saveSettings();
}

void MainWindow::setupUI()
{
    setCentralWidget(stackedWidget_);
    
    menuWidget_ = new MenuWidget(this);
    gameWidget_ = new GameWidget(this);
    highScoresWidget_ = new HighScoresWidget(this);
    optionsWidget_ = new OptionsWidget(this);
    songSelectWidget_ = new SongSelectWidget(this);
    
    stackedWidget_->addWidget(menuWidget_);      // 0
    stackedWidget_->addWidget(gameWidget_);       // 1
    stackedWidget_->addWidget(highScoresWidget_); // 2
    stackedWidget_->addWidget(optionsWidget_);    // 3
    stackedWidget_->addWidget(songSelectWidget_); // 4
    
    stackedWidget_->setCurrentIndex(0);
    
    // Menu connections
    connect(menuWidget_, &MenuWidget::playClicked, this, &MainWindow::showSongSelect);
    connect(menuWidget_, &MenuWidget::highScoresClicked, this, &MainWindow::showHighScores);
    connect(menuWidget_, &MenuWidget::optionsClicked, this, &MainWindow::showOptions);
    connect(menuWidget_, &MenuWidget::exitClicked, this, &MainWindow::exitGame);
    
    // High scores connections
    connect(highScoresWidget_, &HighScoresWidget::backClicked, this, &MainWindow::showMenu);
    
    // Options connections
    connect(optionsWidget_, &OptionsWidget::backClicked, this, &MainWindow::showMenu);
    connect(optionsWidget_, &OptionsWidget::backgroundChanged, this, [this](const QString &path) {
        currentBackground_ = path;
        applyBackground();
        saveSettings();
        emit backgroundChanged(path);   // notify any listener (e.g. MenuWidget)
    });
    connect(optionsWidget_, &OptionsWidget::nameChanged, this, [this](const QString &name) {
        playerName_ = name;
        saveSettings();
    });
    connect(optionsWidget_, &OptionsWidget::volumeChanged, this, [this](int vol) {
        volume_ = vol;
        saveSettings();
    });
    connect(optionsWidget_, &OptionsWidget::resetScoresClicked, this, [this]() {
        highScoresWidget_->clearAllScores();
    });
    
    // Song select connections
    connect(songSelectWidget_, &SongSelectWidget::backClicked, this, &MainWindow::showMenu);
    connect(songSelectWidget_, &SongSelectWidget::startGame, this, &MainWindow::startGame);
    
    // Game connections
    connect(gameWidget_, &GameWidget::backToMenu, this, [this]() {
        gameWidget_->stopGame();
        showMenu();
    });
    connect(gameWidget_, &GameWidget::gameFinished, this, &MainWindow::onGameFinished);
}

void MainWindow::applyBackground()
{
    if (currentBackground_.isEmpty()) {
        rawBgPixmap_ = QPixmap();
        // Restore dark default for stackedWidget
        stackedWidget_->setStyleSheet("");
        QPalette pal;
        pal.setColor(QPalette::Window, QColor("#1a1a2e"));
        stackedWidget_->setPalette(pal);
        stackedWidget_->setAutoFillBackground(true);
        menuWidget_->resetDefaultBackground();
        return;
    }

    QPixmap raw(currentBackground_);
    if (raw.isNull()) return;  // file not found / invalid

    rawBgPixmap_ = raw;
    applyScaledBackground();
}

void MainWindow::applyScaledBackground()
{
    if (rawBgPixmap_.isNull()) return;

    QPixmap scaled = rawBgPixmap_.scaled(
        stackedWidget_->size(),
        Qt::KeepAspectRatioByExpanding,
        Qt::SmoothTransformation);

    // Apply to stackedWidget so transparent child pages see it
    stackedWidget_->setStyleSheet("");  // clear any stylesheet that would override palette
    QPalette pal;
    pal.setBrush(QPalette::Window, QBrush(scaled));
    stackedWidget_->setPalette(pal);
    stackedWidget_->setAutoFillBackground(true);

    // MenuWidget draws its own background — update it directly
    menuWidget_->setBackgroundPixmap(rawBgPixmap_);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (!rawBgPixmap_.isNull())
        applyScaledBackground();
}

void MainWindow::showMenu()
{
    stackedWidget_->setCurrentIndex(0);
}

void MainWindow::showHighScores()
{
    highScoresWidget_->refreshScores();
    stackedWidget_->setCurrentIndex(2);
}

void MainWindow::showOptions()
{
    stackedWidget_->setCurrentIndex(3);
}

void MainWindow::showSongSelect()
{
    stackedWidget_->setCurrentIndex(4);
}

void MainWindow::startGame(const QString &song, int difficulty)
{
    gameWidget_->startGame(song, difficulty, playerName_);
    stackedWidget_->setCurrentIndex(1);
}

void MainWindow::exitGame()
{
    close();
}

void MainWindow::onGameFinished(int score, int maxCombo, int perfectHits,
                                 const QString &song, int difficulty)
{
    highScoresWidget_->addScore(playerName_, score, maxCombo, difficulty, song);
    showMenu();
}

void MainWindow::setPlayerName(const QString &name)
{
    playerName_ = name;
    saveSettings();
}

void MainWindow::saveSettings()
{
    QJsonObject obj;
    obj["playerName"] = playerName_;
    obj["background"] = currentBackground_;
    obj["volume"] = volume_;
    
    QFile file(QDir::home().filePath(".guitar_hero_settings.json"));
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(obj).toJson());
    }
}

void MainWindow::loadSettings()
{
    QFile file(QDir::home().filePath(".guitar_hero_settings.json"));
    if (file.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        QJsonObject obj = doc.object();
        
        playerName_ = obj["playerName"].toString("Player");
        currentBackground_ = obj["background"].toString("");
        volume_ = obj["volume"].toInt(80);
    }
}