#include "main_window.h"
#include "menu_widget.h"
#include "game_widget.h"
#include "high_scores_widget.h"
#include "options_widget.h"
#include "song_select_widget.h"
#include "database_manager.h"
#include <QApplication>
#include <QScreen>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QPalette>
#include <QPixmap>
#include <QPainter>
#include <QResizeEvent>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , stackedWidget_(new QStackedWidget(this))
    , currentBackground_("")
    , playerName_("Player")
    , volume_(80)
{
    setWindowTitle("Guitar Hero");
    
    // Инициализируем базу данных при запуске приложения
    if (!DatabaseManager::instance().initialize()) {
        qWarning() << "Failed to initialize database:" << DatabaseManager::instance().getLastError();
    } else {
        qDebug() << "Database initialized successfully";
    }
    
    QScreen *screen = QApplication::primaryScreen();
    if (screen) {
        QRect screenGeometry = screen->geometry();
        resize(screenGeometry.width(), screenGeometry.height());
    }
    
    setAutoFillBackground(true);
    
    loadSettings();
    setupUI();
    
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
        emit backgroundChanged(path);
    });
    connect(optionsWidget_, &OptionsWidget::nameChanged, this, [this](const QString &name) {
        playerName_ = name;
        saveSettings();
    });
    connect(optionsWidget_, &OptionsWidget::volumeChanged, this, [this](int vol) {
        volume_ = vol;
        saveSettings();
        if (gameWidget_)
            gameWidget_->setVolume(vol);
    });
    connect(optionsWidget_, &OptionsWidget::resetScoresClicked, this, [this]() {
        highScoresWidget_->clearAllScores();
    });
    
    // Song select connections
    connect(songSelectWidget_, &SongSelectWidget::backClicked, this, &MainWindow::showMenu);
    connect(songSelectWidget_, &SongSelectWidget::startGame, this, &MainWindow::startGame);
    
    // Game connections
    connect(gameWidget_, &GameWidget::backToMenu, this, [this]() {
        // Не вызываем stopGame, так как игра уже остановлена
        // Просто переключаемся на меню
        showMenu();
    });
    
    connect(gameWidget_, &GameWidget::gameFinished, this, &MainWindow::onGameFinished);
}

void MainWindow::applyBackground()
{
    if (currentBackground_.isEmpty()) {
        rawBgPixmap_ = QPixmap();
        stackedWidget_->setStyleSheet("");
        QPalette pal;
        pal.setColor(QPalette::Window, QColor("#1a1a2e"));
        stackedWidget_->setPalette(pal);
        stackedWidget_->setAutoFillBackground(true);
        menuWidget_->resetDefaultBackground();
        songSelectWidget_->resetDefaultBackground();
        highScoresWidget_->resetDefaultBackground();
        optionsWidget_->resetDefaultBackground();
        gameWidget_->resetDefaultBackground();
        return;
    }

    QPixmap raw(currentBackground_);
    if (raw.isNull()) return;

    rawBgPixmap_ = raw;
    applyScaledBackground();
}

void MainWindow::applyScaledBackground()
{
    if (rawBgPixmap_.isNull()) return;

    // Let each widget draw its own background — just clear the stacked palette
    stackedWidget_->setStyleSheet("");
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(6, 3, 18));
    stackedWidget_->setPalette(pal);
    stackedWidget_->setAutoFillBackground(true);

    menuWidget_->setBackgroundPixmap(rawBgPixmap_);
    songSelectWidget_->setBackgroundPixmap(rawBgPixmap_);
    highScoresWidget_->setBackgroundPixmap(rawBgPixmap_);
    optionsWidget_->setBackgroundPixmap(rawBgPixmap_);
    gameWidget_->setBackgroundPixmap(rawBgPixmap_);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
}

void MainWindow::showMenu()
{
    // Убедимся что игра полностью остановлена
    if (gameWidget_) {
        gameWidget_->stopGame();
    }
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
    // Устанавливаем громкость
    if (gameWidget_)
        gameWidget_->setVolume(volume_);
    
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
    // Сохраняем результат
    highScoresWidget_->addScore(playerName_, score, maxCombo, difficulty, song);
    
    // НЕ переключаемся на меню! 
    // Панель завершения уже показывается в gameWidget_
    // Просто сохраняем счёт и ждём, пока игрок нажмёт кнопку "RETURN TO MENU"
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