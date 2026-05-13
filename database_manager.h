#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QList>
#include <QString>
#include <QDateTime>

struct ScoreEntry {
    QString playerName;
    int score;
    int maxCombo;
    int difficulty;
    QString song;
    QString dateTime;
    int id;
};

class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    static DatabaseManager& instance();
    
    bool initialize();
    void close();
    
    bool addScore(const ScoreEntry &entry);
    QList<ScoreEntry> getScoresForSong(const QString &song, int limit = 50);
    QList<ScoreEntry> getAllScores(int limit = 100);
    bool clearAllScores();
    bool clearScoresForSong(const QString &song);
    int getBestScoreForSong(const QString &song);
    QList<ScoreEntry> getTopScores(int limit = 10);
    
    QString getLastError() const { return lastError_; }

private:
    DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager();
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;
    
    bool createTables();
    QString getDatabasePath() const;
    
    QSqlDatabase db_;
    QString lastError_;
};

#endif // DATABASE_MANAGER_H