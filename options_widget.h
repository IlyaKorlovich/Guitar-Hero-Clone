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
#include <QSlider>
#include <QKeySequenceEdit>
#include <QScrollArea>
#include <QPixmap>
#include <QMap>

class MainWindow;

class OptionsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit OptionsWidget(MainWindow *mainWindow, QWidget *parent = nullptr);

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

private:
    void setupUI();
    void loadCurrentSettings();

    MainWindow   *mainWindow_;
    QPixmap       bgPixmap_;          // background.png for the overlay
    QLineEdit    *nameEdit_;
    QSlider      *volumeSlider_;
    QLabel       *volumeLabel_;
    QLabel       *backgroundLabel_;
    QPushButton  *removeBgBtn_;
    QMap<int, QKeySequenceEdit*> keyEdits_;
};

#endif // OPTIONS_WIDGET_H
