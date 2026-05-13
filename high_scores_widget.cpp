#include "high_scores_widget.h"
#include "main_window.h"
#include <QHeaderView>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <QVBoxLayout>
#include <QSet>
#include <QPainter>
#include <QLinearGradient>
#include <QRadialGradient>
#include <algorithm>

HighScoresWidget::HighScoresWidget(MainWindow *mainWindow, QWidget *parent)
    : QWidget(parent)
    , mainWindow_(mainWindow)
{
    songs_ << "gazan 67" << "kai angel - are you happy" << "2hollis - poster boy";
    setupUI();
    loadScores();
}

// ── Background control ────────────────────────────────────────────────────────
void HighScoresWidget::setBackgroundPixmap(const QPixmap &px)
{
    customBgPixmap_   = px;
    customBackground_ = true;
    update();
}

void HighScoresWidget::resetDefaultBackground()
{
    customBgPixmap_   = QPixmap();
    customBackground_ = false;
    update();
}

void HighScoresWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // Dark base
    QLinearGradient base(0, 0, 0, height());
    base.setColorAt(0.0, QColor( 6,  3, 18));
    base.setColorAt(0.5, QColor(10,  6, 26));
    base.setColorAt(1.0, QColor( 4,  2, 12));
    p.fillRect(rect(), base);

    if (customBackground_ && !customBgPixmap_.isNull()) {
        QPixmap sc = customBgPixmap_.scaled(
            size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.setOpacity(0.75);
        p.drawPixmap((width() - sc.width()) / 2,
                     (height() - sc.height()) / 2, sc);
        p.setOpacity(1.0);
    }

    // Dark overlay so table stays readable
    p.fillRect(rect(), QColor(0, 0, 10, customBackground_ ? 160 : 110));

    // Edge vignette
    QRadialGradient vig(width() / 2.0, height() / 2.0, qMax(width(), height()) * 0.72);
    vig.setColorAt(0.50, Qt::transparent);
    vig.setColorAt(1.0,  QColor(0, 0, 0, 200));
    p.fillRect(rect(), vig);
}

void HighScoresWidget::setupUI()
{
    setStyleSheet("background: transparent;");

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(50, 40, 50, 36);
    root->setSpacing(0);

    QLabel *title = new QLabel("HIGH SCORES", this);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet(
        "QLabel{ color:#FFD700; font-size:32px; font-weight:bold;"
        " letter-spacing:5px; background:transparent; }");
    root->addWidget(title);
    root->addSpacing(6);

    QFrame *div = new QFrame(this);
    div->setFixedHeight(1);
    div->setStyleSheet("background:rgba(255,107,53,0.45);");
    root->addWidget(div);
    root->addSpacing(22);

    tabWidget_ = new QTabWidget(this);
    tabWidget_->setStyleSheet(
        "QTabWidget::pane{"
        " background:rgba(18,14,38,220);"
        " border:1px solid rgba(255,107,53,0.40);"
        " border-radius:14px;"
        " margin-top:-1px;"
        "}"
        "QTabBar::tab{"
        " background:rgba(22,17,46,190);"
        " color:#8A86AA;"
        " padding:10px 22px;"
        " margin-right:4px;"
        " border-top-left-radius:10px;"
        " border-top-right-radius:10px;"
        " font-size:13px; font-weight:bold; letter-spacing:1px;"
        " border:1px solid rgba(110,90,170,0.30);"
        " border-bottom:none;"
        "}"
        "QTabBar::tab:selected{"
        " background:rgba(255,107,53,0.22);"
        " color:#FFD700;"
        " border:1px solid rgba(255,107,53,0.50);"
        " border-bottom:none;"
        "}"
        "QTabBar::tab:hover:!selected{"
        " background:rgba(36,28,70,210);"
        " color:white;"
        "}");

    const QString tableStyle =
        "QTableWidget{"
        " background:rgba(14,10,30,0);"
        " color:#D0CCF0;"
        " gridline-color:rgba(80,65,120,0.35);"
        " border:none;"
        " font-size:13px;"
        "}"
        "QTableWidget::item{ padding:7px 10px; }"
        "QTableWidget::item:selected{ background:rgba(255,107,53,0.15); color:white; }"
        "QHeaderView::section{"
        " background:rgba(255,107,53,0.18);"
        " color:#FFD700;"
        " padding:9px 10px;"
        " border:none;"
        " border-bottom:1px solid rgba(255,107,53,0.35);"
        " font-size:12px; font-weight:bold; letter-spacing:1px;"
        "}"
        "QScrollBar:vertical{ background:rgba(14,10,30,120); width:7px; border-radius:3px; }"
        "QScrollBar::handle:vertical{ background:rgba(255,107,53,0.45); border-radius:3px; min-height:16px; }"
        "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{ height:0; }";

    for (const QString &song : songs_) {
        QTableWidget *table = new QTableWidget(this);
        table->setColumnCount(5);
        table->setHorizontalHeaderLabels({"#", "Player", "Difficulty", "Score", "Date"});
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
        table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
        table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
        table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
        table->setColumnWidth(0, 36);
        table->setColumnWidth(2, 130);
        table->setColumnWidth(3, 100);
        table->setColumnWidth(4, 148);
        table->setStyleSheet(tableStyle);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->verticalHeader()->setVisible(false);
        table->setShowGrid(true);
        table->setAlternatingRowColors(false);
        table->setFrameShape(QFrame::NoFrame);
        table->setSortingEnabled(true);

        tabWidget_->addTab(table, song);
    }

    root->addWidget(tabWidget_);
    root->addSpacing(20);

    QHBoxLayout *btnRow = new QHBoxLayout();
    backButton_ = new QPushButton("\u2190  BACK TO MENU", this);
    backButton_->setFixedSize(200, 50);
    backButton_->setCursor(Qt::PointingHandCursor);
    backButton_->setStyleSheet(
        "QPushButton{"
        " background:rgba(22,17,46,190); color:#9090BA;"
        " border:1px solid rgba(110,90,170,0.35); border-radius:14px;"
        " font-size:14px; font-weight:bold;"
        "}"
        "QPushButton:hover{"
        " background:rgba(38,30,75,215); color:white;"
        " border:1px solid rgba(160,130,230,0.50);"
        "}");
    connect(backButton_, &QPushButton::clicked, this, &HighScoresWidget::backClicked);

    btnRow->addStretch();
    btnRow->addWidget(backButton_);
    btnRow->addStretch();
    root->addLayout(btnRow);
}

void HighScoresWidget::loadScores()
{
    allScores_.clear();
    
    // Загружаем рекорды из базы данных
    for (const QString &song : songs_) {
        QList<ScoreEntry> scores = DatabaseManager::instance().getScoresForSong(song, 50);
        for (const ScoreEntry &entry : scores) {
            allScores_[song].append(entry);
        }
    }
    
    for (const QString &song : songs_)
        updateTable(song);
}

void HighScoresWidget::saveScores()
{
    // Сохранение теперь происходит автоматически в базу данных при добавлении рекордов
    // Этот метод оставлен для совместимости
}

void HighScoresWidget::addScore(const QString &playerName, int score, int maxCombo,
                                 int difficulty, const QString &song)
{
    ScoreEntry entry;
    entry.playerName = playerName;
    entry.score      = score;
    entry.maxCombo   = maxCombo;
    entry.difficulty = difficulty;
    entry.song       = song;
    entry.dateTime   = QDateTime::currentDateTime().toString("MM.dd.yyyy HH:mm");

    // Добавляем рекорд в базу данных
    if (DatabaseManager::instance().addScore(entry)) {
        // Обновляем локальный кэш
        allScores_[song].append(entry);
        std::sort(allScores_[song].begin(), allScores_[song].end(),
                 [](const ScoreEntry &a, const ScoreEntry &b){ return a.score > b.score; });
        while (allScores_[song].size() > 50) allScores_[song].removeLast();
        updateTable(song);
    }
}

void HighScoresWidget::clearAllScores()
{
    if (DatabaseManager::instance().clearAllScores()) {
        allScores_.clear();
        for (const QString &song : songs_)
            updateTable(song);
    }
}

void HighScoresWidget::refreshScores()
{
    loadScores();
}

void HighScoresWidget::updateTable(const QString &song)
{
    int idx = songs_.indexOf(song);
    if (idx < 0 || idx >= tabWidget_->count()) return;
    QTableWidget *table = qobject_cast<QTableWidget*>(tabWidget_->widget(idx));
    if (!table) return;

    table->setSortingEnabled(false);

    const QList<ScoreEntry> &scores = allScores_[song];
    table->setRowCount(scores.size());

    for (int i = 0; i < scores.size(); ++i) {
        const ScoreEntry &e = scores[i];

        auto *rankItem = new QTableWidgetItem(QString::number(i + 1));
        rankItem->setTextAlignment(Qt::AlignCenter);
        rankItem->setFlags(rankItem->flags() & ~Qt::ItemIsEditable);
        rankItem->setForeground(i < 3 ? QColor("#FFD700") : QColor("#6A6688"));
        table->setItem(i, 0, rankItem);

        auto *nameItem = new QTableWidgetItem(e.playerName);
        nameItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        nameItem->setForeground(QColor("#E0DCF8"));
        table->setItem(i, 1, nameItem);

        auto *diffItem = new DifficultyItem(difficultyIcon(e.difficulty), e.difficulty);
        diffItem->setTextAlignment(Qt::AlignCenter);
        diffItem->setFlags(diffItem->flags() & ~Qt::ItemIsEditable);
        table->setItem(i, 2, diffItem);

        auto *scoreItem = new NumericItem(QString::number(e.score), e.score);
        scoreItem->setTextAlignment(Qt::AlignCenter);
        scoreItem->setFlags(scoreItem->flags() & ~Qt::ItemIsEditable);
        scoreItem->setForeground(QColor("#50E080"));
        table->setItem(i, 3, scoreItem);

        QDateTime dt = QDateTime::fromString(e.dateTime, "MM.dd.yyyy HH:mm");
        if (!dt.isValid()) dt = QDateTime();
        auto *dateItem = new DateTimeItem(e.dateTime, dt);
        dateItem->setTextAlignment(Qt::AlignCenter);
        dateItem->setFlags(dateItem->flags() & ~Qt::ItemIsEditable);
        dateItem->setForeground(QColor("#6A6688"));
        table->setItem(i, 4, dateItem);

        table->setRowHeight(i, 36);
    }

    table->setSortingEnabled(true);
    table->sortByColumn(3, Qt::DescendingOrder);
}

QString HighScoresWidget::difficultyIcon(int difficulty) const
{
    switch (difficulty) {
        case 0: return "Easy";
        case 1: return "Normal";
        case 2: return "Hard";
        default: return "?";
    }
}