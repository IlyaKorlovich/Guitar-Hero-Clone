#ifndef HIGH_SCORES_WIDGET_H
#define HIGH_SCORES_WIDGET_H

#include <QWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QJsonArray>
#include <QJsonObject>
#include <QScrollArea>
#include <QHeaderView>
#include <QMap>
#include <QSet>
#include <QDateTime>
#include "database_manager.h"

class MainWindow;

// Вспомогательные классы для корректной сортировки в QTableWidget
class NumericItem : public QTableWidgetItem {
public:
    NumericItem(const QString &text, int number) : QTableWidgetItem(text), m_number(number) {}
    bool operator<(const QTableWidgetItem &other) const override {
        const NumericItem *o = dynamic_cast<const NumericItem*>(&other);
        if (o) return m_number < o->m_number;
        return QTableWidgetItem::operator<(other);
    }
private:
    int m_number;
};

class DateTimeItem : public QTableWidgetItem {
public:
    DateTimeItem(const QString &text, const QDateTime &dt) : QTableWidgetItem(text), m_dt(dt) {}
    bool operator<(const QTableWidgetItem &other) const override {
        const DateTimeItem *o = dynamic_cast<const DateTimeItem*>(&other);
        if (o) return m_dt < o->m_dt;
        return QTableWidgetItem::operator<(other);
    }
private:
    QDateTime m_dt;
};

class DifficultyItem : public QTableWidgetItem {
public:
    DifficultyItem(const QString &text, int diff) : QTableWidgetItem(text), m_diff(diff) {}
    bool operator<(const QTableWidgetItem &other) const override {
        const DifficultyItem *o = dynamic_cast<const DifficultyItem*>(&other);
        if (o) return m_diff < o->m_diff;
        return QTableWidgetItem::operator<(other);
    }
private:
    int m_diff;
};

class HighScoresWidget : public QWidget
{
    Q_OBJECT

public:
    explicit HighScoresWidget(MainWindow *mainWindow, QWidget *parent = nullptr);
    
    void setBackgroundPixmap(const QPixmap &px);
    void resetDefaultBackground();
    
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
    
    QPixmap     bgPixmap_;
    QPixmap     customBgPixmap_;
    bool        customBackground_ = false;
    
    QStringList songs_;
    QMap<QString, QList<ScoreEntry>> allScores_;
};

#endif // HIGH_SCORES_WIDGET_H