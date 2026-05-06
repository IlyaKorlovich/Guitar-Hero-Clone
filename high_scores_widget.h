#ifndef HIGH_SCORES_WIDGET_H
#define HIGH_SCORES_WIDGET_H

#include <QWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QJsonArray>
#include <QJsonObject>
#include <QScrollArea>

class MainWindow;

struct ScoreEntry {
    QString playerName;
    int score;
    int maxCombo;
    int difficulty;
    QString song;
    QString dateTime;
    
    QJsonObject toJson() const {
        QJsonObject obj;
        obj["playerName"] = playerName;
        obj["score"] = score;
        obj["maxCombo"] = maxCombo;
        obj["difficulty"] = difficulty;
        obj["song"] = song;
        obj["dateTime"] = dateTime;
        return obj;
    }
    
    static ScoreEntry fromJson(const QJsonObject &obj) {
        ScoreEntry entry;
        entry.playerName = obj["playerName"].toString();
        entry.score = obj["score"].toInt();
        entry.maxCombo = obj["maxCombo"].toInt();
        entry.difficulty = obj["difficulty"].toInt();
        entry.song = obj["song"].toString();
        entry.dateTime = obj["dateTime"].toString();
        return entry;
    }
};

class HighScoresWidget : public QWidget
{
    Q_OBJECT

public:
    explicit HighScoresWidget(MainWindow *mainWindow, QWidget *parent = nullptr);
    
    void loadScores();
    void saveScores();
    void addScore(const QString &playerName, int score, int maxCombo, 
                  int difficulty, const QString &song);
    void clearAllScores();
    void refreshScores();

signals:
    void backClicked();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void setupUI();
    void updateTable(const QString &song);
    QString difficultyIcon(int difficulty) const;
    
    MainWindow *mainWindow_;
    QTabWidget *tabWidget_;
    QPushButton *backButton_;
    
    QStringList songs_;
    QMap<QString, QList<ScoreEntry>> allScores_;
};

#endif