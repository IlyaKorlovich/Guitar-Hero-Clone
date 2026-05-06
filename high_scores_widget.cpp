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

HighScoresWidget::HighScoresWidget(MainWindow *mainWindow, QWidget *parent)
    : QWidget(parent)
    , mainWindow_(mainWindow)
{
    songs_ << "Rock Anthem" << "Metal Fury" << "Blues Night";
    setupUI();
    loadScores();
}

// ── Dark overlay so content stays readable over any background ────────────────
void HighScoresWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    QLinearGradient g(0, 0, 0, height());
    g.setColorAt(0.0, QColor(0, 0, 0, 110));
    g.setColorAt(1.0, QColor(0, 0, 0, 60));
    p.fillRect(rect(), g);
}

// ── setupUI ───────────────────────────────────────────────────────────────────
void HighScoresWidget::setupUI()
{
    setStyleSheet("background: transparent;");

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(50, 40, 50, 36);
    root->setSpacing(0);

    // ── Title ─────────────────────────────────────────────────────────────────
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

    // ── Tab widget ────────────────────────────────────────────────────────────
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
        " background:rgba(14,10,30,0);"  // transparent — pane shows through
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
        tabWidget_->addTab(table, song);
    }

    root->addWidget(tabWidget_);
    root->addSpacing(20);

    // ── Back button ───────────────────────────────────────────────────────────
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

// ── Score logic (unchanged) ───────────────────────────────────────────────────
void HighScoresWidget::loadScores()
{
    QFile file(QDir::home().filePath(".guitar_hero_scores.json"));
    if (file.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        QJsonArray arr = doc.array();
        allScores_.clear();
        QSet<QString> uniqueKeys;
        for (const QJsonValue &val : arr) {
            ScoreEntry entry = ScoreEntry::fromJson(val.toObject());
            QString key = entry.playerName + "|" + entry.song + "|" +
                         QString::number(entry.difficulty) + "|" + entry.dateTime;
            if (!uniqueKeys.contains(key)) {
                uniqueKeys.insert(key);
                allScores_[entry.song].append(entry);
            }
        }
        for (auto &songScores : allScores_) {
            std::sort(songScores.begin(), songScores.end(),
                     [](const ScoreEntry &a, const ScoreEntry &b){ return a.score > b.score; });
            while (songScores.size() > 50) songScores.removeLast();
        }
        saveScores();
    }
    for (const QString &song : songs_) updateTable(song);
}

void HighScoresWidget::saveScores()
{
    QJsonArray arr;
    QSet<QString> savedKeys;
    for (const auto &songScores : allScores_) {
        for (const ScoreEntry &entry : songScores) {
            QString key = entry.playerName + "|" + entry.song + "|" +
                         QString::number(entry.difficulty) + "|" + entry.dateTime;
            if (!savedKeys.contains(key)) {
                savedKeys.insert(key);
                arr.append(entry.toJson());
            }
        }
    }
    QFile file(QDir::home().filePath(".guitar_hero_scores.json"));
    if (file.open(QIODevice::WriteOnly))
        file.write(QJsonDocument(arr).toJson());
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

    QString key = entry.playerName + "|" + entry.song + "|" +
                 QString::number(entry.difficulty) + "|" + entry.dateTime;
    for (const ScoreEntry &ex : allScores_[song]) {
        QString ek = ex.playerName + "|" + ex.song + "|" +
                     QString::number(ex.difficulty) + "|" + ex.dateTime;
        if (ek == key) return;
    }
    allScores_[song].append(entry);
    std::sort(allScores_[song].begin(), allScores_[song].end(),
             [](const ScoreEntry &a, const ScoreEntry &b){ return a.score > b.score; });
    while (allScores_[song].size() > 50) allScores_[song].removeLast();
    saveScores();
    updateTable(song);
}

void HighScoresWidget::clearAllScores()
{
    allScores_.clear();
    QFile file(QDir::home().filePath(".guitar_hero_scores.json"));
    if (file.exists()) file.remove();
    for (const QString &song : songs_) updateTable(song);
}

void HighScoresWidget::refreshScores() { loadScores(); }

void HighScoresWidget::updateTable(const QString &song)
{
    int idx = songs_.indexOf(song);
    if (idx < 0 || idx >= tabWidget_->count()) return;
    QTableWidget *table = qobject_cast<QTableWidget*>(tabWidget_->widget(idx));
    if (!table) return;

    QList<ScoreEntry> &scores = allScores_[song];
    table->setRowCount(scores.size());

    for (int i = 0; i < scores.size(); ++i) {
        const ScoreEntry &e = scores[i];

        auto makeItem = [](const QString &txt, Qt::Alignment align = Qt::AlignCenter) {
            QTableWidgetItem *it = new QTableWidgetItem(txt);
            it->setTextAlignment(align);
            it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            return it;
        };

        // Rank
        QTableWidgetItem *rank = makeItem(QString::number(i + 1));
        rank->setForeground(i < 3 ? QColor("#FFD700") : QColor("#6A6688"));
        table->setItem(i, 0, rank);

        // Player
        QTableWidgetItem *name = makeItem(e.playerName, Qt::AlignLeft | Qt::AlignVCenter);
        name->setForeground(QColor("#E0DCF8"));
        table->setItem(i, 1, name);

        // Difficulty
        table->setItem(i, 2, makeItem(difficultyIcon(e.difficulty)));

        // Score
        QTableWidgetItem *sc = makeItem(QString::number(e.score));
        sc->setForeground(QColor("#50E080"));
        table->setItem(i, 3, sc);

        // Date
        QTableWidgetItem *dt = makeItem(e.dateTime);
        dt->setForeground(QColor("#6A6688"));
        table->setItem(i, 4, dt);

        table->setRowHeight(i, 36);
    }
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
