#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QList>
#include <QMap>
#include <QString>
#include <QDateTime>

// ─── Структуры данных ─────────────────────────────────────────────────────────

// Таблица users
struct UserEntry {
    int     id   = -1;
    QString name;
};

// Таблица tags
struct TagEntry {
    int     id   = -1;
    QString name;
};

// Таблица songs
struct SongEntry {
    int          id         = -1;
    QString      author;
    QString      name;
    int          durationMs = 0;
    QList<TagEntry> tags;   // заполняется при JOIN с song_tags
};

// Таблица scores (+ поля для JOIN-отображения)
struct ScoreEntry {
    int     id         = 0;
    int     userId     = 0;
    int     songId     = 0;
    int     score      = 0;
    int     maxCombo   = 0;
    int     createdAt  = 0;   // Unix timestamp
    int     difficulty = 1;
    QString playerName;       // из JOIN users
    QString songName;         // из JOIN songs
    QString dateTime;         // форматированная дата
    QString song;             // псевдоним songName (совместимость)
};

// Настройки игрока
struct SettingsEntry {
    QString        playerName        = "Player";
    QString        backgroundPath;
    int            volume            = 80;
    bool           perspectiveEnabled = true;
    int            laneCount         = 5;
    int            spawnInterval     = 800;
    QMap<int, int> keyMappings;      // lane → Qt::Key
};

// ─── DatabaseManager ──────────────────────────────────────────────────────────

class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    static DatabaseManager &instance();

    bool initialize();
    void close();

    // ── Users ────────────────────────────────────────────────────────────────
    int       addUser(const QString &name);
    UserEntry getUser(int id);
    UserEntry getUserByName(const QString &name);
    bool      userExists(const QString &name);

    // ── Tags (M:M через song_tags) ───────────────────────────────────────────
    int           addTag(const QString &name);
    TagEntry      getTag(int id);
    TagEntry      getTagByName(const QString &name);
    QList<TagEntry> getAllTags();
    bool          tagExists(const QString &name);
    int           getOrCreateTag(const QString &name);

    // song_tags — промежуточная таблица
    bool            addTagToSong(int songId, int tagId);
    bool            removeTagFromSong(int songId, int tagId);
    bool            removeAllTagsFromSong(int songId);
    QList<TagEntry> getTagsForSong(int songId);
    QList<SongEntry> getSongsForTag(int tagId);
    QList<SongEntry> getSongsForTag(const QString &tagName);

    // ── Songs ────────────────────────────────────────────────────────────────
    int              addSong(const SongEntry &song);
    SongEntry        getSong(int id);
    SongEntry        getSongByName(const QString &name);
    QList<SongEntry> getAllSongs();
    bool             songExists(const QString &name);
    int              getOrCreateSong(const QString &name,
                                     const QString &author   = "",
                                     int            durationMs = 0);
    bool             updateSongDuration(const QString &name, int durationMs);

    // ── Scores ───────────────────────────────────────────────────────────────
    bool              addScore(const ScoreEntry &entry);
    QList<ScoreEntry> getScoresForSong(const QString &songName, int limit = 50);
    QList<ScoreEntry> getAllScores(int limit = 100);
    QList<ScoreEntry> getTopScores(int limit = 10);
    bool              clearAllScores();
    bool              clearScoresForSong(const QString &songName);
    int               getBestScoreForSong(const QString &songName);

    QString getLastError() const { return lastError_; }
    bool    isOpen()       const { return db_.isOpen(); }

    // ── Settings ─────────────────────────────────────────────────────────────
    bool          saveSettings(const SettingsEntry &s);
    SettingsEntry loadSettings();

private:
    DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager();
    DatabaseManager(const DatabaseManager &) = delete;
    DatabaseManager &operator=(const DatabaseManager &) = delete;

    bool    createTables();
    void    seedSongs();
    void    readAndStoreDuration(const QString &songName, const QString &filePath);
    QString getDatabasePath() const;

    QSqlDatabase db_;
    QString      lastError_;
};

#endif // DATABASE_MANAGER_H