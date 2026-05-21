#include "database_manager.h"
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QDateTime>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QEventLoop>
#include <QTimer>
#include <QUrl>

// ─── Singleton ────────────────────────────────────────────────────────────────

DatabaseManager::DatabaseManager(QObject *parent) : QObject(parent) {}

DatabaseManager::~DatabaseManager() { close(); }

DatabaseManager &DatabaseManager::instance()
{
    static DatabaseManager inst;
    return inst;
}

// ─── Path ─────────────────────────────────────────────────────────────────────

QString DatabaseManager::getDatabasePath() const
{
    QString dataDir = QDir::home().filePath(".guitar_hero");
    QDir dir(dataDir);
    if (!dir.exists())
        dir.mkpath(".");
    return dir.filePath("scores.db");
}

// ─── Initialize ───────────────────────────────────────────────────────────────

bool DatabaseManager::initialize()
{
    db_ = QSqlDatabase::addDatabase("QSQLITE", "guitar_hero_scores");
    db_.setDatabaseName(getDatabasePath());

    if (!db_.open()) {
        lastError_ = db_.lastError().text();
        qWarning() << "DB open failed:" << lastError_;
        return false;
    }

    // Включаем поддержку внешних ключей в SQLite
    QSqlQuery pragma(db_);
    pragma.exec("PRAGMA foreign_keys = ON");

    if (!createTables()) return false;

    seedSongs();
    return true;
}

void DatabaseManager::close()
{
    if (db_.isOpen()) db_.close();
}

// ─── Create Tables ────────────────────────────────────────────────────────────

bool DatabaseManager::createTables()
{
    QSqlQuery q(db_);

    // ── users ──────────────────────────────────────────────────────────────
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS users (
            id   INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT    NOT NULL UNIQUE
        )
    )")) {
        lastError_ = q.lastError().text();
        qWarning() << "Failed to create users:" << lastError_;
        return false;
    }

    // ── songs ──────────────────────────────────────────────────────────────
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS songs (
            id          INTEGER PRIMARY KEY AUTOINCREMENT,
            author      TEXT    NOT NULL DEFAULT '',
            name        TEXT    NOT NULL UNIQUE,
            duration_ms INTEGER NOT NULL DEFAULT 0
        )
    )")) {
        lastError_ = q.lastError().text();
        qWarning() << "Failed to create songs:" << lastError_;
        return false;
    }

    // ── scores ─────────────────────────────────────────────────────────────
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS scores (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id    INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
            song_id    INTEGER NOT NULL REFERENCES songs(id) ON DELETE CASCADE,
            score      INTEGER NOT NULL DEFAULT 0,
            max_combo  INTEGER NOT NULL DEFAULT 0,
            difficulty INTEGER NOT NULL DEFAULT 1,
            created_at TEXT    NOT NULL DEFAULT ''
        )
    )")) {
        lastError_ = q.lastError().text();
        qWarning() << "Failed to create scores:" << lastError_;
        return false;
    }

    // ── tags ───────────────────────────────────────────────────────────────
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS tags (
            id   INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT    NOT NULL UNIQUE
        )
    )")) {
        lastError_ = q.lastError().text();
        qWarning() << "Failed to create tags:" << lastError_;
        return false;
    }

    // ── song_tags (M:M: songs ↔ tags) ──────────────────────────────────────
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS song_tags (
            song_id INTEGER NOT NULL REFERENCES songs(id) ON DELETE CASCADE,
            tag_id  INTEGER NOT NULL REFERENCES tags(id)  ON DELETE CASCADE,
            PRIMARY KEY (song_id, tag_id)
        )
    )")) {
        lastError_ = q.lastError().text();
        qWarning() << "Failed to create song_tags:" << lastError_;
        return false;
    }

    q.exec("CREATE INDEX IF NOT EXISTS idx_song_tags_song ON song_tags(song_id)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_song_tags_tag  ON song_tags(tag_id)");

    // ── Индексы ────────────────────────────────────────────────────────────
    q.exec("CREATE INDEX IF NOT EXISTS idx_scores_song   ON scores(song_id)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_scores_user   ON scores(user_id)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_scores_score  ON scores(score DESC)");

    // ── settings ───────────────────────────────────────────────────────────
    if (!q.exec(R"(
        CREATE TABLE IF NOT EXISTS settings (
            id                INTEGER PRIMARY KEY DEFAULT 1,
            player_name       TEXT    NOT NULL DEFAULT 'Player',
            background_path   TEXT    NOT NULL DEFAULT '',
            volume            INTEGER NOT NULL DEFAULT 80,
            perspective       INTEGER NOT NULL DEFAULT 1,
            lane_count        INTEGER NOT NULL DEFAULT 5,
            spawn_interval    INTEGER NOT NULL DEFAULT 800,
            key0              INTEGER NOT NULL DEFAULT 65,
            key1              INTEGER NOT NULL DEFAULT 83,
            key2              INTEGER NOT NULL DEFAULT 68,
            key3              INTEGER NOT NULL DEFAULT 70,
            key4              INTEGER NOT NULL DEFAULT 71
        )
    )")) {
        lastError_ = q.lastError().text();
        qWarning() << "Failed to create settings:" << lastError_;
        return false;
    }
    // Вставляем строку по умолчанию если её нет
    q.exec("INSERT OR IGNORE INTO settings (id) VALUES (1)");

    return true;
}

// ─── Seed Songs ───────────────────────────────────────────────────────────────

void DatabaseManager::seedSongs()
{
    struct SeedData { QString author; QString name; QString file; QStringList tags; };
    QString musicDir = QDir::currentPath() + "/music/";

    const QList<SeedData> seeds = {
        { "gazan",   "gazan 67",            musicDir + "song1.mp3", {"Hip-Hop", "Russian Rap"} },
        { "A4",      "A4 - KIDS",            musicDir + "song2.mp3", {"Pop", "Russian Pop"}     },
        { "2hollis", "2hollis - poster boy", musicDir + "song3.mp3", {"Hip-Hop", "Trap"}        },
    };

    for (const auto &s : seeds) {
        if (!songExists(s.name)) {
            SongEntry e;
            e.author     = s.author;
            e.name       = s.name;
            e.durationMs = 0;
            int songId = addSong(e);

            // Привязываем теги
            for (const QString &tagName : s.tags) {
                int tagId = getOrCreateTag(tagName);
                addTagToSong(songId, tagId);
            }
        }

        SongEntry existing = getSongByName(s.name);
        if (existing.durationMs == 0 && QFile::exists(s.file))
            readAndStoreDuration(s.name, s.file);
    }
}

// ─── Song duration helpers ────────────────────────────────────────────────────

bool DatabaseManager::updateSongDuration(const QString &name, int durationMs)
{
    QSqlQuery q(db_);
    q.prepare("UPDATE songs SET duration_ms = :dur WHERE name = :name");
    q.bindValue(":dur",  durationMs);
    q.bindValue(":name", name);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    return true;
}

void DatabaseManager::readAndStoreDuration(const QString &songName,
                                            const QString &filePath)
{
    // Читаем длительность MP3 синхронно через QMediaPlayer + QEventLoop
    QMediaPlayer  player;
    QAudioOutput  audio;
    player.setAudioOutput(&audio);
    audio.setVolume(0.0f);   // без звука

    QEventLoop loop;
    int durationMs = 0;

    // durationChanged срабатывает когда плеер прочитал метаданные
    QObject::connect(&player, &QMediaPlayer::durationChanged,
                     [&](qint64 dur) {
                         if (dur > 0) {
                             durationMs = static_cast<int>(dur);
                             loop.quit();
                         }
                     });

    // Таймаут 3 секунды — если файл не читается, не зависаем
    QTimer::singleShot(3000, &loop, &QEventLoop::quit);

    player.setSource(QUrl::fromLocalFile(filePath));
    player.play();
    loop.exec();
    player.stop();

    if (durationMs > 0) {
        updateSongDuration(songName, durationMs);
        qDebug() << "Duration for" << songName << ":" << durationMs << "ms";
    }
}

int DatabaseManager::addUser(const QString &name)
{
    QSqlQuery q(db_);
    q.prepare("INSERT OR IGNORE INTO users (name) VALUES (:name)");
    q.bindValue(":name", name);
    q.exec();

    // Возвращаем id (существующего или только что созданного)
    return getUserByName(name).id;
}

UserEntry DatabaseManager::getUser(int id)
{
    UserEntry e{ -1, "" };
    QSqlQuery q(db_);
    q.prepare("SELECT id, name FROM users WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        e.id   = q.value(0).toInt();
        e.name = q.value(1).toString();
    }
    return e;
}

UserEntry DatabaseManager::getUserByName(const QString &name)
{
    UserEntry e{ -1, "" };
    QSqlQuery q(db_);
    q.prepare("SELECT id, name FROM users WHERE name = :name");
    q.bindValue(":name", name);
    if (q.exec() && q.next()) {
        e.id   = q.value(0).toInt();
        e.name = q.value(1).toString();
    }
    return e;
}

bool DatabaseManager::userExists(const QString &name)
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM users WHERE name = :name");
    q.bindValue(":name", name);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

// ─── Songs ────────────────────────────────────────────────────────────────────

int DatabaseManager::addSong(const SongEntry &song)
{
    QSqlQuery q(db_);
    q.prepare(R"(
        INSERT OR IGNORE INTO songs (author, name, duration_ms)
        VALUES (:author, :name, :duration_ms)
    )");
    q.bindValue(":author",      song.author);
    q.bindValue(":name",        song.name);
    q.bindValue(":duration_ms", song.durationMs);
    q.exec();

    return getSongByName(song.name).id;
}

SongEntry DatabaseManager::getSong(int id)
{
    SongEntry e{ -1, "", "", 0 };
    QSqlQuery q(db_);
    q.prepare("SELECT id, author, name, duration_ms FROM songs WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        e.id         = q.value(0).toInt();
        e.author     = q.value(1).toString();
        e.name       = q.value(2).toString();
        e.durationMs = q.value(3).toInt();
    }
    return e;
}

SongEntry DatabaseManager::getSongByName(const QString &name)
{
    SongEntry e{ -1, "", "", 0 };
    QSqlQuery q(db_);
    q.prepare("SELECT id, author, name, duration_ms FROM songs WHERE name = :name");
    q.bindValue(":name", name);
    if (q.exec() && q.next()) {
        e.id         = q.value(0).toInt();
        e.author     = q.value(1).toString();
        e.name       = q.value(2).toString();
        e.durationMs = q.value(3).toInt();
    }
    return e;
}

QList<SongEntry> DatabaseManager::getAllSongs()
{
    QList<SongEntry> list;
    QSqlQuery q(db_);
    if (q.exec("SELECT id, author, name, duration_ms FROM songs ORDER BY id")) {
        while (q.next()) {
            SongEntry e;
            e.id         = q.value(0).toInt();
            e.author     = q.value(1).toString();
            e.name       = q.value(2).toString();
            e.durationMs = q.value(3).toInt();
            list.append(e);
        }
    }
    return list;
}

bool DatabaseManager::songExists(const QString &name)
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM songs WHERE name = :name");
    q.bindValue(":name", name);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

int DatabaseManager::getOrCreateSong(const QString &name, const QString &author,
                                      int durationMs)
{
    if (songExists(name))
        return getSongByName(name).id;

    SongEntry e;
    e.author     = author;
    e.name       = name;
    e.durationMs = durationMs;
    return addSong(e);
}

// ─── Scores ───────────────────────────────────────────────────────────────────

bool DatabaseManager::addScore(const ScoreEntry &entry)
{
    int userId = addUser(entry.playerName);
    int songId = getOrCreateSong(entry.song, "", 0);

    if (userId < 0 || songId < 0) {
        lastError_ = "Failed to resolve user or song";
        return false;
    }

    QSqlQuery q(db_);
    q.prepare(R"(
        INSERT INTO scores (user_id, song_id, score, max_combo, difficulty, created_at)
        VALUES (:user_id, :song_id, :score, :max_combo, :difficulty, :created_at)
    )");
    q.bindValue(":user_id",    userId);
    q.bindValue(":song_id",    songId);
    q.bindValue(":score",      entry.score);
    q.bindValue(":max_combo",  entry.maxCombo);
    q.bindValue(":difficulty", entry.difficulty);
    q.bindValue(":created_at", QDateTime::currentDateTime().toString("dd.MM.yyyy HH:mm"));

    if (!q.exec()) {
        lastError_ = q.lastError().text();
        qWarning() << "addScore failed:" << lastError_;
        return false;
    }
    return true;
}

// Вспомогательный метод — читает строку результата JOIN-запроса в ScoreEntry
static ScoreEntry rowToScore(QSqlQuery &q)
{
    ScoreEntry e;
    e.id         = q.value(0).toInt();
    e.userId     = q.value(1).toInt();
    e.songId     = q.value(2).toInt();
    e.score      = q.value(3).toInt();
    e.maxCombo   = q.value(4).toInt();
    e.difficulty = q.value(5).toInt();
    e.dateTime   = q.value(6).toString();   // уже строка "dd.MM.yyyy HH:mm"
    e.playerName = q.value(7).toString();
    e.songName   = q.value(8).toString();
    e.song       = e.songName;
    return e;
}

QList<ScoreEntry> DatabaseManager::getScoresForSong(const QString &songName, int limit)
{
    QList<ScoreEntry> list;
    QSqlQuery q(db_);
    q.prepare(R"(
        SELECT s.id, s.user_id, s.song_id, s.score, s.max_combo,
               s.difficulty, s.created_at,
               u.name  AS player_name,
               sg.name AS song_name
        FROM   scores s
        JOIN   users u  ON u.id  = s.user_id
        JOIN   songs sg ON sg.id = s.song_id
        WHERE  sg.name = :song_name
        ORDER  BY s.score DESC
        LIMIT  :limit
    )");
    q.bindValue(":song_name", songName);
    q.bindValue(":limit",     limit);
    if (q.exec())
        while (q.next()) list.append(rowToScore(q));
    else
        qWarning() << "getScoresForSong failed:" << q.lastError().text();
    return list;
}

QList<ScoreEntry> DatabaseManager::getAllScores(int limit)
{
    QList<ScoreEntry> list;
    QSqlQuery q(db_);
    q.prepare(R"(
        SELECT s.id, s.user_id, s.song_id, s.score, s.max_combo,
               s.difficulty, s.created_at,
               u.name  AS player_name,
               sg.name AS song_name
        FROM   scores s
        JOIN   users u  ON u.id  = s.user_id
        JOIN   songs sg ON sg.id = s.song_id
        ORDER  BY s.score DESC
        LIMIT  :limit
    )");
    q.bindValue(":limit", limit);
    if (q.exec())
        while (q.next()) list.append(rowToScore(q));
    else
        qWarning() << "getAllScores failed:" << q.lastError().text();
    return list;
}

QList<ScoreEntry> DatabaseManager::getTopScores(int limit)
{
    return getAllScores(limit);
}

bool DatabaseManager::clearAllScores()
{
    QSqlQuery q(db_);
    if (!q.exec("DELETE FROM scores")) {
        lastError_ = q.lastError().text();
        return false;
    }
    q.exec("DELETE FROM sqlite_sequence WHERE name='scores'");
    return true;
}

int DatabaseManager::getBestScoreForSong(const QString &songName)
{
    QSqlQuery q(db_);
    q.prepare(R"(
        SELECT MAX(s.score)
        FROM   scores s
        JOIN   songs sg ON sg.id = s.song_id
        WHERE  sg.name = :song_name
    )");
    q.bindValue(":song_name", songName);
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}
// ─── Tags ─────────────────────────────────────────────────────────────────────

int DatabaseManager::addTag(const QString &name)
{
    QSqlQuery q(db_);
    q.prepare("INSERT OR IGNORE INTO tags (name) VALUES (:name)");
    q.bindValue(":name", name);
    q.exec();
    return getTagByName(name).id;
}

TagEntry DatabaseManager::getTag(int id)
{
    TagEntry e{ -1, "" };
    QSqlQuery q(db_);
    q.prepare("SELECT id, name FROM tags WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        e.id   = q.value(0).toInt();
        e.name = q.value(1).toString();
    }
    return e;
}

TagEntry DatabaseManager::getTagByName(const QString &name)
{
    TagEntry e{ -1, "" };
    QSqlQuery q(db_);
    q.prepare("SELECT id, name FROM tags WHERE name = :name");
    q.bindValue(":name", name);
    if (q.exec() && q.next()) {
        e.id   = q.value(0).toInt();
        e.name = q.value(1).toString();
    }
    return e;
}

QList<TagEntry> DatabaseManager::getAllTags()
{
    QList<TagEntry> list;
    QSqlQuery q(db_);
    if (q.exec("SELECT id, name FROM tags ORDER BY name")) {
        while (q.next())
            list.append({ q.value(0).toInt(), q.value(1).toString() });
    }
    return list;
}

bool DatabaseManager::tagExists(const QString &name)
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM tags WHERE name = :name");
    q.bindValue(":name", name);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

int DatabaseManager::getOrCreateTag(const QString &name)
{
    if (tagExists(name))
        return getTagByName(name).id;
    return addTag(name);
}

// ─── song_tags (M:M) ──────────────────────────────────────────────────────────

bool DatabaseManager::addTagToSong(int songId, int tagId)
{
    QSqlQuery q(db_);
    q.prepare("INSERT OR IGNORE INTO song_tags (song_id, tag_id) "
              "VALUES (:song_id, :tag_id)");
    q.bindValue(":song_id", songId);
    q.bindValue(":tag_id",  tagId);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        qWarning() << "addTagToSong failed:" << lastError_;
        return false;
    }
    return true;
}

bool DatabaseManager::removeTagFromSong(int songId, int tagId)
{
    QSqlQuery q(db_);
    q.prepare("DELETE FROM song_tags WHERE song_id = :song_id AND tag_id = :tag_id");
    q.bindValue(":song_id", songId);
    q.bindValue(":tag_id",  tagId);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::removeAllTagsFromSong(int songId)
{
    QSqlQuery q(db_);
    q.prepare("DELETE FROM song_tags WHERE song_id = :song_id");
    q.bindValue(":song_id", songId);
    if (!q.exec()) {
        lastError_ = q.lastError().text();
        return false;
    }
    return true;
}

// Все теги конкретной песни
QList<TagEntry> DatabaseManager::getTagsForSong(int songId)
{
    QList<TagEntry> list;
    QSqlQuery q(db_);
    q.prepare(R"(
        SELECT t.id, t.name
        FROM   tags t
        JOIN   song_tags st ON st.tag_id = t.id
        WHERE  st.song_id = :song_id
        ORDER  BY t.name
    )");
    q.bindValue(":song_id", songId);
    if (q.exec())
        while (q.next())
            list.append({ q.value(0).toInt(), q.value(1).toString() });
    else
        qWarning() << "getTagsForSong failed:" << q.lastError().text();
    return list;
}

// Все песни с конкретным тегом (по id)
QList<SongEntry> DatabaseManager::getSongsForTag(int tagId)
{
    QList<SongEntry> list;
    QSqlQuery q(db_);
    q.prepare(R"(
        SELECT s.id, s.author, s.name, s.duration_ms
        FROM   songs s
        JOIN   song_tags st ON st.song_id = s.id
        WHERE  st.tag_id = :tag_id
        ORDER  BY s.name
    )");
    q.bindValue(":tag_id", tagId);
    if (q.exec()) {
        while (q.next()) {
            SongEntry e;
            e.id         = q.value(0).toInt();
            e.author     = q.value(1).toString();
            e.name       = q.value(2).toString();
            e.durationMs = q.value(3).toInt();
            list.append(e);
        }
    } else {
        qWarning() << "getSongsForTag failed:" << q.lastError().text();
    }
    return list;
}

// Все песни с конкретным тегом (по имени)
QList<SongEntry> DatabaseManager::getSongsForTag(const QString &tagName)
{
    TagEntry tag = getTagByName(tagName);
    if (tag.id < 0) return {};
    return getSongsForTag(tag.id);
}

// ─── Settings ─────────────────────────────────────────────────────────────────

bool DatabaseManager::saveSettings(const SettingsEntry &s)
{
    QSqlQuery q(db_);
    q.prepare(R"(
        INSERT OR REPLACE INTO settings
            (id, player_name, background_path, volume, perspective,
             lane_count, spawn_interval,
             key0, key1, key2, key3, key4)
        VALUES
            (1, :player_name, :background_path, :volume, :perspective,
             :lane_count, :spawn_interval,
             :key0, :key1, :key2, :key3, :key4)
    )");

    q.bindValue(":player_name",     s.playerName);
    q.bindValue(":background_path", s.backgroundPath);
    q.bindValue(":volume",          s.volume);
    q.bindValue(":perspective",     s.perspectiveEnabled ? 1 : 0);
    q.bindValue(":lane_count",      s.laneCount);
    q.bindValue(":spawn_interval",  s.spawnInterval);
    q.bindValue(":key0",            s.keyMappings.value(0, 65));
    q.bindValue(":key1",            s.keyMappings.value(1, 83));
    q.bindValue(":key2",            s.keyMappings.value(2, 68));
    q.bindValue(":key3",            s.keyMappings.value(3, 70));
    q.bindValue(":key4",            s.keyMappings.value(4, 71));

    if (!q.exec()) {
        lastError_ = q.lastError().text();
        qWarning() << "saveSettings failed:" << lastError_;
        return false;
    }
    return true;
}

SettingsEntry DatabaseManager::loadSettings()
{
    SettingsEntry s;
    s.playerName       = "Player";
    s.backgroundPath   = "";
    s.volume           = 80;
    s.perspectiveEnabled = true;
    s.laneCount        = 5;
    s.spawnInterval    = 800;
    s.keyMappings[0]   = 65;  // A
    s.keyMappings[1]   = 83;  // S
    s.keyMappings[2]   = 68;  // D
    s.keyMappings[3]   = 70;  // F
    s.keyMappings[4]   = 71;  // G

    QSqlQuery q(db_);
    if (!q.exec("SELECT player_name, background_path, volume, perspective, "
                "lane_count, spawn_interval, key0, key1, key2, key3, key4 "
                "FROM settings WHERE id = 1"))
        return s;

    if (!q.next()) return s;

    s.playerName         = q.value(0).toString();
    s.backgroundPath     = q.value(1).toString();
    s.volume             = q.value(2).toInt();
    s.perspectiveEnabled = q.value(3).toInt() != 0;
    s.laneCount          = q.value(4).toInt();
    s.spawnInterval      = q.value(5).toInt();
    s.keyMappings[0]     = q.value(6).toInt();
    s.keyMappings[1]     = q.value(7).toInt();
    s.keyMappings[2]     = q.value(8).toInt();
    s.keyMappings[3]     = q.value(9).toInt();
    s.keyMappings[4]     = q.value(10).toInt();

    return s;
}
