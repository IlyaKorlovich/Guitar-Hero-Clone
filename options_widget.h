#ifndef OPTIONS_WIDGET_H
#define OPTIONS_WIDGET_H

#include <QWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QSlider>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QKeySequenceEdit>
#include <QScrollArea>
#include <QCheckBox>
#include <QPixmap>
#include <QMap>
#include <QMediaPlayer>
#include <QAudioOutput>

class MainWindow;

class OptionsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit OptionsWidget(MainWindow *mainWindow, QWidget *parent = nullptr);

    void setBackgroundPixmap(const QPixmap &px);
    void resetDefaultBackground();

signals:
    void backClicked();
    void backgroundChanged(const QString &path);   // empty = revert to default
    void nameChanged(const QString &name);
    void volumeChanged(int volume);
    void resetScoresClicked();

protected:
    void paintEvent(QPaintEvent *event) override;

private slots:
    void onResetScores();
    void onChangeBackground();
    void onRemoveBackground();
    void onVolumeChanged(int value);
    void onNameChanged(const QString &text);
    void onKeyMappingChanged();
    void onVolumePreview();

private:
    void setupUI();
    void loadCurrentSettings();

    MainWindow   *mainWindow_;
    QPixmap       bgPixmap_;          // background.png for the overlay
    QPixmap       customBgPixmap_;    // user-chosen image
    bool          customBackground_ = false;
    QLineEdit    *nameEdit_;
    QSlider      *volumeSlider_;
    QLabel       *volumeLabel_;
    QLabel       *backgroundLabel_;
    QPushButton  *removeBgBtn_;
    QCheckBox    *perspectiveCheck_;
    QMap<int, QKeySequenceEdit*> keyEdits_;

    QMediaPlayer *previewPlayer_;
    QAudioOutput *previewOutput_;
};

#endif // OPTIONS_WIDGET_H