#ifndef SETTINGS_DIALOG_H
#define SETTINGS_DIALOG_H

#include <QDialog>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include "game_widget.h"

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(GameSettings& settings, QWidget *parent = nullptr);

private slots:
    void onAccept();
    void onCancel();

private:
    QComboBox* orientationCombo_;
    QComboBox* stringsCombo_;
    QSpinBox* fretsSpin_;
    QSpinBox* speedSpin_;
    QSpinBox* intervalSpin_;
    QComboBox* trajectoryCombo_;
    
    GameSettings& settings_;
};

#endif