#ifndef MENU_WIDGET_H
#define MENU_WIDGET_H

#include <QWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QTimer>
#include <QVector>
#include <QPointF>
#include <QRandomGenerator>
#include <QRadialGradient>
#include <QtMath>

struct FloatingNote {
    QPointF position;
    qreal scale;
    qreal alpha;
    bool active;
    qreal speed;
    qreal wobble;
};

class MainWindow;

class MenuWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MenuWidget(MainWindow *mainWindow, QWidget *parent = nullptr);

    // Called by MainWindow when user picks a custom background
    void setBackgroundPixmap(const QPixmap &px);
    void resetDefaultBackground();

signals:
    void playClicked();
    void highScoresClicked();
    void optionsClicked();
    void exitClicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void updateAnimation();

private:
    void setupUI();
    void loadResources();
    void initNotes();
    QPushButton* createButton(const QString &text);
    
    QPointF calculateCirclePosition(qreal angle);
    QPointF calculateSinePosition(qreal progress);
    QPointF calculateEightPosition(qreal angle);
    
    void drawBackground(QPainter &painter);
    void drawTitle(QPainter &painter);
    void drawGuitar(QPainter &painter);
    void drawNotes(QPainter &painter);
    void drawEffects(QPainter &painter);
    
    MainWindow *mainWindow_;
    QLabel *titleLabel_;
    
    // Анимация
    QTimer  *animationTimer_;
    QPixmap  backgroundPixmap_;
    QPixmap  guitarPixmap_;
    QPixmap  titlePixmap_;   // unused, kept for ABI
    QPixmap  notePixmap_;
    bool     customBackground_ = false;  // true when user set their own image
    
    qreal currentAngle_;
    qreal currentProgress_;
    QSize widgetSize_;
    QPointF centerPoint_;
    QVector<FloatingNote> notes_;
    int frameCount_;
    
    QPushButton *playBtn_;
    QPushButton *highScoresBtn_;
    QPushButton *optionsBtn_;
    QPushButton *exitBtn_;
};

#endif