#include "settings_dialog.h"

SettingsDialog::SettingsDialog(GameSettings& settings, QWidget *parent)
    : QDialog(parent)
    , settings_(settings)
{
    setWindowTitle("Game Settings");
    setModal(true);
    setFixedSize(400, 550);
    setStyleSheet("QDialog { background-color: #2c2c3e; } QLabel { color: white; font-size: 12pt; }");
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    
    // Ориентация грифа
    QGroupBox* orientationGroup = new QGroupBox("Fretboard Orientation");
    orientationGroup->setStyleSheet("QGroupBox { color: #FF6B35; font-weight: bold; border: 2px solid #FF6B35; border-radius: 5px; margin-top: 10px; }");
    QHBoxLayout* orientationLayout = new QHBoxLayout(orientationGroup);
    orientationCombo_ = new QComboBox();
    orientationCombo_->addItem("Vertical");
    orientationCombo_->addItem("Slanted (3D Perspective)");
    orientationCombo_->setCurrentIndex(settings_.isVerticalFretboard ? 0 : 1);
    orientationLayout->addWidget(orientationCombo_);
    mainLayout->addWidget(orientationGroup);
    
    // Количество струн
    QGroupBox* stringsGroup = new QGroupBox("Number of Strings (3-5)");
    stringsGroup->setStyleSheet("QGroupBox { color: #FF6B35; font-weight: bold; border: 2px solid #FF6B35; border-radius: 5px; margin-top: 10px; }");
    QHBoxLayout* stringsLayout = new QHBoxLayout(stringsGroup);
    stringsCombo_ = new QComboBox();
    stringsCombo_->addItem("3 strings (A, S, D)");
    stringsCombo_->addItem("4 strings (A, S, D, F)");
    stringsCombo_->addItem("5 strings (A, S, D, F, G)");
    stringsCombo_->setCurrentIndex(settings_.stringCount - 3);
    stringsLayout->addWidget(stringsCombo_);
    mainLayout->addWidget(stringsGroup);
    
    // Количество ладов
    QGroupBox* fretsGroup = new QGroupBox("Number of Frets (5-8)");
    fretsGroup->setStyleSheet("QGroupBox { color: #FF6B35; font-weight: bold; border: 2px solid #FF6B35; border-radius: 5px; margin-top: 10px; }");
    QHBoxLayout* fretsLayout = new QHBoxLayout(fretsGroup);
    fretsSpin_ = new QSpinBox();
    fretsSpin_->setRange(5, 8);
    fretsSpin_->setValue(settings_.fretCount);
    fretsLayout->addWidget(fretsSpin_);
    mainLayout->addWidget(fretsGroup);
    
    // Скорость нот
    QGroupBox* speedGroup = new QGroupBox("Note Speed (1-15)");
    speedGroup->setStyleSheet("QGroupBox { color: #FF6B35; font-weight: bold; border: 2px solid #FF6B35; border-radius: 5px; margin-top: 10px; }");
    QHBoxLayout* speedLayout = new QHBoxLayout(speedGroup);
    speedSpin_ = new QSpinBox();
    speedSpin_->setRange(1, 15);
    speedSpin_->setValue(settings_.noteSpeed);
    speedLayout->addWidget(speedSpin_);
    mainLayout->addWidget(speedGroup);
    
    // Интервал появления нот
    QGroupBox* intervalGroup = new QGroupBox("Note Spawn Interval (ms)");
    intervalGroup->setStyleSheet("QGroupBox { color: #FF6B35; font-weight: bold; border: 2px solid #FF6B35; border-radius: 5px; margin-top: 10px; }");
    QHBoxLayout* intervalLayout = new QHBoxLayout(intervalGroup);
    intervalSpin_ = new QSpinBox();
    intervalSpin_->setRange(400, 2000);
    intervalSpin_->setValue(settings_.spawnInterval);
    intervalLayout->addWidget(intervalSpin_);
    mainLayout->addWidget(intervalGroup);
    
    // Траектория движения гитары на скринсейвере
    QGroupBox* trajectoryGroup = new QGroupBox("Screensaver Guitar Trajectory");
    trajectoryGroup->setStyleSheet("QGroupBox { color: #FF6B35; font-weight: bold; border: 2px solid #FF6B35; border-radius: 5px; margin-top: 10px; }");
    QHBoxLayout* trajectoryLayout = new QHBoxLayout(trajectoryGroup);
    trajectoryCombo_ = new QComboBox();
    trajectoryCombo_->addItem("🎸 Circular");
    trajectoryCombo_->addItem("🎵 Sine Wave");
    trajectoryCombo_->addItem("🎼 Figure Eight");
    trajectoryCombo_->setCurrentIndex(settings_.trajectoryType);
    trajectoryLayout->addWidget(trajectoryCombo_);
    mainLayout->addWidget(trajectoryGroup);
    
    // Кнопки
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    QPushButton* okBtn = new QPushButton("Save");
    QPushButton* cancelBtn = new QPushButton("Cancel");
    
    okBtn->setStyleSheet("QPushButton { background-color: #FF6B35; color: white; border: none; padding: 8px; border-radius: 5px; font-weight: bold; }");
    cancelBtn->setStyleSheet("QPushButton { background-color: #444; color: white; border: none; padding: 8px; border-radius: 5px; font-weight: bold; }");
    
    buttonLayout->addStretch();
    buttonLayout->addWidget(okBtn);
    buttonLayout->addWidget(cancelBtn);
    buttonLayout->addStretch();
    
    mainLayout->addLayout(buttonLayout);
    
    connect(okBtn, &QPushButton::clicked, this, &SettingsDialog::onAccept);
    connect(cancelBtn, &QPushButton::clicked, this, &SettingsDialog::onCancel);
}

void SettingsDialog::onAccept()
{
    settings_.isVerticalFretboard = (orientationCombo_->currentIndex() == 0);
    settings_.stringCount = stringsCombo_->currentIndex() + 3;
    settings_.fretCount = fretsSpin_->value();
    settings_.noteSpeed = speedSpin_->value();
    settings_.spawnInterval = intervalSpin_->value();
    settings_.trajectoryType = trajectoryCombo_->currentIndex();
    
    accept();
}

void SettingsDialog::onCancel()
{
    reject();
}