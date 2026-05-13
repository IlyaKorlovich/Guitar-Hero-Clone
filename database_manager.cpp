#include "database_manager.h"
#include <QDir>
#include <QStandardPaths>
#include <QDebug>

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent)
{
}

DatabaseManager::~DatabaseManager()
{
    close();
}

DatabaseManager& DatabaseManager::instance()
{
    static DatabaseManager instance;
    return instance;
}

QString DatabaseManager::getDatabasePath() const
{
    // Всегда используем простой путь в домашней директории для надежности
    QString dataDir = QDir::home().filePath(".guitar_hero");
    
    QDir dir(dataDir);
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            qWarning() << "Failed to create directory:" << dataDir;
            // Fallback: используем текущую директорию
            return QDir::current().filePath("scores.db");
        }
        qDebug() << "Created database directory:" << dataDir;
    }
    
    QString dbPath = dir.filePath("scores.db");
    qDebug() << "Database path:" << dbPath;
    return dbPath;
}

bool DatabaseManager::initialize()
{
    QString dbPath = getDatabasePath();
    qDebug() << "Initializing database at:" << dbPath;
    
    db_ = QSqlDatabase::addDatabase("QSQLITE", "guitar_hero_scores");
    db_.setDatabaseName(dbPath);
    
    if (!db_.open()) {
        lastError_ = db_.lastError().text();
        qWarning() << "Failed to open database:" << lastError_;
        qWarning() << "Database path:" << dbPath;
        qWarning() << "File exists:" << QFile::exists(dbPath);
        return false;
    }
    
    qDebug() << "Database opened successfully";
    
    if (!createTables()) {
        lastError_ = "Failed to create tables";
        return false;
    }
    
    qDebug() << "Database tables created successfully";
    return true;
}

void DatabaseManager::close()
{
    if (db_.isOpen()) {
        db_.close();
    }
}

bool DatabaseManager::createTables()
{
    QSqlQuery query(db_);
    
    // Таблица для хранения рекордов
    QString createTable = R"(
        CREATE TABLE IF NOT EXISTS scores (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            player_name TEXT NOT NULL,
            score INTEGER NOT NULL,
            max_combo INTEGER NOT NULL,
            difficulty INTEGER NOT NULL,
            song TEXT NOT NULL,
            date_time TEXT NOT NULL,
            created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        )
    )";
    
    if (!query.exec(createTable)) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to create scores table:" << lastError_;
        return false;
    }
    
    // Создаем индексы для быстрого поиска
    QString createIndex1 = "CREATE INDEX IF NOT EXISTS idx_scores_song ON scores(song)";
    QString createIndex2 = "CREATE INDEX IF NOT EXISTS idx_scores_score ON scores(score DESC)";
    QString createIndex3 = "CREATE INDEX IF NOT EXISTS idx_scores_song_score ON scores(song, score DESC)";
    
    if (!query.exec(createIndex1)) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to create index 1:" << lastError_;
    }
    
    if (!query.exec(createIndex2)) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to create index 2:" << lastError_;
    }
    
    if (!query.exec(createIndex3)) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to create index 3:" << lastError_;
    }
    
    return true;
}

bool DatabaseManager::addScore(const ScoreEntry &entry)
{
    QSqlQuery query(db_);
    query.prepare(R"(
        INSERT INTO scores (player_name, score, max_combo, difficulty, song, date_time)
        VALUES (:player_name, :score, :max_combo, :difficulty, :song, :date_time)
    )");
    
    query.bindValue(":player_name", entry.playerName);
    query.bindValue(":score", entry.score);
    query.bindValue(":max_combo", entry.maxCombo);
    query.bindValue(":difficulty", entry.difficulty);
    query.bindValue(":song", entry.song);
    query.bindValue(":date_time", entry.dateTime);
    
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to add score:" << lastError_;
        return false;
    }
    
    return true;
}

QList<ScoreEntry> DatabaseManager::getScoresForSong(const QString &song, int limit)
{
    QList<ScoreEntry> scores;
    
    QSqlQuery query(db_);
    query.prepare(R"(
        SELECT id, player_name, score, max_combo, difficulty, song, date_time
        FROM scores
        WHERE song = :song
        ORDER BY score DESC
        LIMIT :limit
    )");
    
    query.bindValue(":song", song);
    query.bindValue(":limit", limit);
    
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to get scores for song:" << lastError_;
        return scores;
    }
    
    while (query.next()) {
        ScoreEntry entry;
        entry.id = query.value(0).toInt();
        entry.playerName = query.value(1).toString();
        entry.score = query.value(2).toInt();
        entry.maxCombo = query.value(3).toInt();
        entry.difficulty = query.value(4).toInt();
        entry.song = query.value(5).toString();
        entry.dateTime = query.value(6).toString();
        scores.append(entry);
    }
    
    return scores;
}

QList<ScoreEntry> DatabaseManager::getAllScores(int limit)
{
    QList<ScoreEntry> scores;
    
    QSqlQuery query(db_);
    query.prepare(R"(
        SELECT id, player_name, score, max_combo, difficulty, song, date_time
        FROM scores
        ORDER BY score DESC
        LIMIT :limit
    )");
    
    query.bindValue(":limit", limit);
    
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to get all scores:" << lastError_;
        return scores;
    }
    
    while (query.next()) {
        ScoreEntry entry;
        entry.id = query.value(0).toInt();
        entry.playerName = query.value(1).toString();
        entry.score = query.value(2).toInt();
        entry.maxCombo = query.value(3).toInt();
        entry.difficulty = query.value(4).toInt();
        entry.song = query.value(5).toString();
        entry.dateTime = query.value(6).toString();
        scores.append(entry);
    }
    
    return scores;
}

bool DatabaseManager::clearAllScores()
{
    QSqlQuery query(db_);
    
    if (!query.exec("DELETE FROM scores")) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to clear all scores:" << lastError_;
        return false;
    }
    
    // Сбрасываем автоинкремент
    query.exec("DELETE FROM sqlite_sequence WHERE name='scores'");
    
    return true;
}

bool DatabaseManager::clearScoresForSong(const QString &song)
{
    QSqlQuery query(db_);
    query.prepare("DELETE FROM scores WHERE song = :song");
    query.bindValue(":song", song);
    
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to clear scores for song:" << lastError_;
        return false;
    }
    
    return true;
}

int DatabaseManager::getBestScoreForSong(const QString &song)
{
    QSqlQuery query(db_);
    query.prepare(R"(
        SELECT MAX(score)
        FROM scores
        WHERE song = :song
    )");
    
    query.bindValue(":song", song);
    
    if (!query.exec() || !query.next()) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to get best score:" << lastError_;
        return 0;
    }
    
    return query.value(0).toInt();
}

QList<ScoreEntry> DatabaseManager::getTopScores(int limit)
{
    QList<ScoreEntry> scores;
    
    QSqlQuery query(db_);
    query.prepare(R"(
        SELECT id, player_name, score, max_combo, difficulty, song, date_time
        FROM scores
        ORDER BY score DESC
        LIMIT :limit
    )");
    
    query.bindValue(":limit", limit);
    
    if (!query.exec()) {
        lastError_ = query.lastError().text();
        qWarning() << "Failed to get top scores:" << lastError_;
        return scores;
    }
    
    while (query.next()) {
        ScoreEntry entry;
        entry.id = query.value(0).toInt();
        entry.playerName = query.value(1).toString();
        entry.score = query.value(2).toInt();
        entry.maxCombo = query.value(3).toInt();
        entry.difficulty = query.value(4).toInt();
        entry.song = query.value(5).toString();
        entry.dateTime = query.value(6).toString();
        scores.append(entry);
    }
    
    return scores;
}