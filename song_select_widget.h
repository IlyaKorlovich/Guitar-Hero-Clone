#ifndef SONG_SELECT_WIDGET_H
#define SONG_SELECT_WIDGET_H

#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QButtonGroup>
#include <QPixmap>

class MainWindow;

class SongSelectWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SongSelectWidget(MainWindow *mainWindow, QWidget *parent = nullptr);

    void setBackgroundPixmap(const QPixmap &px);
    void resetDefaultBackground();

signals:
    void backClicked();
    void startGame(const QString &song, int difficulty);

protected:
    void paintEvent(QPaintEvent *event) override;

private slots:
    void onSongClicked(int songIndex);
    void onDifficultyClicked(int difficulty);
    void onStartClicked();

private:
    void setupUI();
    QPushButton* createSongButton(const QString &name, const QString &icon, int index);
    
    MainWindow *mainWindow_;
    QPixmap     bgPixmap_;        // background.png from resources
    QPixmap     customBgPixmap_;  // user-chosen image
    bool        customBackground_ = false;
    int selectedSong_;
    int selectedDifficulty_;
    QButtonGroup *difficultyGroup_;
    QVector<QPushButton*> songButtons_;
    
    QStringList songs_;
    QStringList songIcons_;
};

#endif