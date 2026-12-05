#include "pch.h"
#include "RingSelectorDialogQt.h"
#include "GemSizeCatalog.h"
#include "StoneSizeListDialog.h"
#include "../ProfileLibruary/RingProfileLibrary.h"
#include "RingProfileListDialog.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSlider>
#include <QVBoxLayout>


namespace
{
double clampValue(double value, double minValue, double maxValue)
{
    if (value < minValue)
        return minValue;
    if (value > maxValue)
        return maxValue;
    return value;
}

void setupPlaceholderLabel(QLabel* label, const wchar_t* text, const QSize& size)
{
    label->setMinimumSize(size);
    label->setMaximumSize(size);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setScaledContents(false);
    label->setText(QString::fromWCharArray(text));
    label->setStyleSheet(
        "QLabel {"
        " background: #ffffff;"
        " color: #4b4b55;"
        " border: 1px solid #c9dbe6;"
        " border-radius: 6px;"
        " padding: 4px;"
        "}");
}

void applyPreviewPixmap(QLabel* label, const QPixmap& sourcePixmap)
{
    if (label == nullptr)
        return;

    const QSize targetSize = label->contentsRect().isValid()
        ? label->contentsRect().size()
        : label->size();

    if (sourcePixmap.isNull() || !targetSize.isValid())
    {
        label->clear();
        return;
    }

    QImage sourceImage = sourcePixmap.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (sourceImage.isNull())
    {
        label->clear();
        return;
    }

    QSize fittedSize = sourceImage.size();
    fittedSize.scale(targetSize, Qt::KeepAspectRatio);

    QImage scaledImage = sourceImage;
    QSize currentSize = scaledImage.size();
    while ((currentSize.width() > fittedSize.width() * 2) || (currentSize.height() > fittedSize.height() * 2))
    {
        currentSize = QSize(
            (currentSize.width() + 1) / 2,
            (currentSize.height() + 1) / 2);
        scaledImage = scaledImage.scaled(
            currentSize,
            Qt::KeepAspectRatio,
            Qt::SmoothTransformation);
    }

    if (scaledImage.size() != fittedSize)
    {
        scaledImage = scaledImage.scaled(
            fittedSize,
            Qt::KeepAspectRatio,
            Qt::SmoothTransformation);
    }

    QImage canvas(targetSize, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::white);

    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const QPoint topLeft(
        (targetSize.width() - scaledImage.width()) / 2,
        (targetSize.height() - scaledImage.height()) / 2);
    painter.drawImage(topLeft, scaledImage);
    painter.end();

    label->setPixmap(QPixmap::fromImage(canvas));
}
}

RingSelectorDialogQt::RingSelectorDialogQt(RingProfileLibrary& lib, QWidget* parent)
    : QDialog(parent)
    , mylib(&lib)   
    , m_selectedColorName(QString::fromWCharArray(L"Золотой"))
{
    setWindowFlag(Qt::WindowStaysOnTopHint, true);
    setModal(true);
    setupUi();
    //updateSettingOptions();
    setupConnections();
    //updateGemControls();
    updateProfilePreview();
    applyMetalColorPreset(QColor(212, 175, 55));
    updateColorPreview();
    //applyStoneEntryAt(0);
    //updateStoneLimits();
    updatePreview();
    setWindowTitle(QString::fromWCharArray(L"Создание ювелирного кольца"));
    setMinimumWidth(860);
    resize(900, 610);
    mylib = &lib;
}


void RingSelectorDialogQt::onEditProfilesClicked()
{
    if (m_pring == nullptr) return;
    RingProfileListDialog editor(this);
    editor.setRing(*m_pring);
    if (editor.exec() == QDialog::Accepted) {
        m_selectedProfileIndex = editor.getChosenProfIndex();

        if (m_selectedProfileIndex >= 0 && m_selectedProfileIndex < m_pring->ProfOfRing.size()) {
            auto& p = m_pring->ProfOfRing[m_selectedProfileIndex];

            int comboIdx = m_comboProfile->findData(p.type);
            if (comboIdx != -1) m_comboProfile->setCurrentIndex(comboIdx);

            m_spinBandWidth->setValue(p.widthScale);
            m_spinThickness->setValue(p.thickScale);
            m_sliderAngle->setValue(p.angle);
        }
        updatePreview();
       
    }
    m_pring->recordGraphicsModified();
}

double RingSelectorDialogQt::getAngleOfAddedProf()
{
    return angle;
}

void RingSelectorDialogQt::setAngleChanged(double a)
{
    angle = a;
}

void RingSelectorDialogQt::onAngleChanged(double value)
{
    updatePreview();
    updateProfilePreview();
    if (edit && m_pring && m_selectedProfileIndex >= 0 && m_selectedProfileIndex < m_pring->ProfOfRing.size())
    {
        m_pring->ProfOfRing[m_selectedProfileIndex].angle = value;
        m_pring->recordGraphicsModified();
    }
  
    m_labelAngleValue->setText(QString::number(value) + QString::fromWCharArray(L"°"));

   
}

void RingSelectorDialogQt::setupUi()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(16, 16, 16, 16);

    QHBoxLayout* contentRow = new QHBoxLayout();
    contentRow->setSpacing(12);

    QScrollArea* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    QWidget* contentWidget = new QWidget();
    QVBoxLayout* contentLayout = new QVBoxLayout(contentWidget);
    contentLayout->setSpacing(10);
    contentLayout->setContentsMargins(0, 0, 0, 0);

    QGroupBox* ringGroup = new QGroupBox(QString::fromWCharArray(L"Параметры кольца"));
    QGridLayout* ringLayout = new QGridLayout(ringGroup);

    QLabel* labelProfile = new QLabel(QString::fromWCharArray(L"Профиль:"));
    m_comboProfile = new QComboBox();
    /////////////////////////тут в комбо бокс выводится список профилей
    std::vector<RingProfile> ringProf;
    ringProf = mylib->ReturnProfileList();

    for (const auto& profile : ringProf)
    {
        m_comboProfile->addItem(profile.name, profile.type);
    }
    m_comboProfile->setMinimumHeight(30);
    ////////////////////////////
    m_labelProfilePreview = new QLabel();
    setupPlaceholderLabel(m_labelProfilePreview, L"Профиль кольца", QSize(170, 120));

    QLabel* labelRingSize = new QLabel(QString::fromWCharArray(L"Размер кольца:"));
    m_spinRingSize = new QDoubleSpinBox();
    m_spinRingSize->setRange(14.0, 24.0);
    m_spinRingSize->setSingleStep(0.5);
    m_spinRingSize->setDecimals(1);
    m_spinRingSize->setValue(18.0);
    m_spinRingSize->setSuffix(QString::fromWCharArray(L" мм"));
    m_spinRingSize->setMinimumHeight(30);

    QLabel* labelBandWidth = new QLabel(QString::fromWCharArray(L"Ширина шинки:"));
    m_spinBandWidth = new QDoubleSpinBox();
    m_spinBandWidth->setRange(1.5, 12.0);
    m_spinBandWidth->setSingleStep(0.1);
    m_spinBandWidth->setDecimals(2);
    m_spinBandWidth->setValue(2.8);
    m_spinBandWidth->setSuffix(QString::fromWCharArray(L" мм"));
    m_spinBandWidth->setMinimumHeight(30);

    QLabel* labelThickness = new QLabel(QString::fromWCharArray(L"Высота профиля:"));
    m_spinThickness = new QDoubleSpinBox();
    m_spinThickness->setRange(1.0, 6.0);
    m_spinThickness->setSingleStep(0.1);
    m_spinThickness->setDecimals(2);
    m_spinThickness->setValue(2.2);
    m_spinThickness->setSuffix(QString::fromWCharArray(L" мм"));
    m_spinThickness->setMinimumHeight(30);
  
    QLabel* labelMetalColor = new QLabel(QString::fromWCharArray(L"Цвет металла:"));

    m_spinColorR = new QSpinBox();
    m_spinColorG = new QSpinBox();
    m_spinColorB = new QSpinBox();
    for (QSpinBox* spin : { m_spinColorR, m_spinColorG, m_spinColorB })
    {
        spin->setRange(0, 255);
        spin->setMinimumHeight(28);
    }
    m_spinColorR->setValue(212);
    m_spinColorG->setValue(175);
    m_spinColorB->setValue(55);

    m_sliderColorR = new QSlider(Qt::Horizontal);
    m_sliderColorG = new QSlider(Qt::Horizontal);
    m_sliderColorB = new QSlider(Qt::Horizontal);
    for (QSlider* slider : { m_sliderColorR, m_sliderColorG, m_sliderColorB })
    {
        slider->setRange(0, 255);
    }
    m_sliderColorR->setValue(212);
    m_sliderColorG->setValue(175);
    m_sliderColorB->setValue(55);

    QWidget* paletteWidget = new QWidget();
    QGridLayout* paletteLayout = new QGridLayout(paletteWidget);
    paletteLayout->setContentsMargins(0, 0, 0, 0);
    paletteLayout->setSpacing(6);

    const struct PalettePreset
    {
        const wchar_t* name;
        QColor color;
    } presets[] = {
        {L"Золотой", QColor(212, 175, 55)},
        {L"Серебристый", QColor(192, 192, 192)},
        {L"Розовое золото", QColor(183, 110, 121)},
        {L"Белое золото", QColor(224, 224, 229)},
        {L"Красный", QColor(180, 50, 50)},
        {L"Зелёный", QColor(65, 150, 95)},
        {L"Синий", QColor(60, 90, 170)}
    };

    const int paletteColumns = 4;
    const int presetCount = static_cast<int>(sizeof(presets) / sizeof(presets[0]));
    for (int i = 0; i < presetCount; ++i)
    {
        const PalettePreset& preset = presets[i];
        QPushButton* button = new QPushButton();
        button->setToolTip(QString::fromWCharArray(preset.name));
        button->setFixedSize(24, 24);
        button->setStyleSheet(QString(
            "QPushButton { background-color: %1; border: 1px solid #5b5b66; border-radius: 13px; }"
            "QPushButton:hover { border: 2px solid #00d5d6; }")
            .arg(preset.color.name()));
        connect(button, &QPushButton::clicked, this, [this, preset]() {
            selectPaletteColor(preset.color, QString::fromWCharArray(preset.name), false);
        });
        paletteLayout->addWidget(button, i / paletteColumns, i % paletteColumns);
    }
    m_labelColorPreview = new QLabel();
    m_labelColorPreview->setMinimumHeight(32);
    m_labelColorPreview->setAlignment(Qt::AlignCenter);
    m_labelColorPreview->setStyleSheet("QLabel { border: 1px solid #5b5b66; border-radius: 6px; padding: 6px; }");

    ringLayout->addWidget(labelProfile, 0, 0);
    ringLayout->addWidget(m_comboProfile, 0, 1, 1, 2);
    ringLayout->addWidget(labelRingSize, 1, 0);
    ringLayout->addWidget(m_spinRingSize, 1, 1, 1, 2);
    ringLayout->addWidget(labelBandWidth, 2, 0);
    ringLayout->addWidget(m_spinBandWidth, 2, 1, 1, 2);
    ringLayout->addWidget(labelThickness, 3, 0);
    ringLayout->addWidget(m_spinThickness, 3, 1, 1, 2);
   
    QLabel* labelAngle = new QLabel(QString::fromWCharArray(L"Угол профиля:"));
    m_sliderAngle = new QSlider(Qt::Horizontal); 
    m_sliderAngle->setRange(0, 360);
    m_sliderAngle->setValue(0);
    m_labelAngleValue = new QLabel(QString::fromWCharArray(L"°"));

    if (m_pring != nullptr && !m_pring->ProfOfRing.empty())
    {
        int idx = 0; // По умолчанию берем первый профиль

        if (m_pring->ProfOfRing.size() == 1) {
            // Если профиль один, редактируем его (индекс 0)
            idx = 0;
        }
        else if (IDofChosen >= 0 && IDofChosen < m_pring->ProfOfRing.size()) {
            // Если профилей несколько и пользователь что-то выбрал в дочернем диалоге
            idx = IDofChosen;
        }
        else {
            // Если ничего не выбрано — берем последний добавленный (конец массива)
            idx = m_pring->ProfOfRing.size() - 1;
        }

        // Загружаем параметры выбранного профиля в поля
        int type = m_pring->ProfOfRing[idx].type;
        int comboIdx = m_comboProfile->findData(type);
        if (comboIdx != -1) m_comboProfile->setCurrentIndex(comboIdx);

        m_spinBandWidth->setValue(m_pring->ProfOfRing[idx].widthScale);
        m_spinThickness->setValue(m_pring->ProfOfRing[idx].thickScale);
        m_sliderAngle->setValue(m_pring->ProfOfRing[idx].angle);
    }

    ringLayout->addWidget(labelAngle, 4, 0);
    ringLayout->addWidget(m_sliderAngle, 4, 1);
    ringLayout->addWidget(m_labelAngleValue, 4, 2);

    connect(m_sliderAngle, &QSlider::valueChanged, this, &RingSelectorDialogQt::onAngleChanged);

    ringLayout->addWidget(labelMetalColor, 5, 0);
    ringLayout->addWidget(paletteWidget, 5, 1, 2, 2);
    ringLayout->addWidget(m_labelColorPreview, 7, 0, 1, 3);
    ringLayout->addWidget(new QLabel(QString::fromWCharArray(L"R:")), 8, 0);
    ringLayout->addWidget(m_spinColorR, 8, 1);
    ringLayout->addWidget(m_sliderColorR, 8, 2);
    ringLayout->addWidget(new QLabel(QString::fromWCharArray(L"G:")), 9, 0);
    ringLayout->addWidget(m_spinColorG, 9, 1);
    ringLayout->addWidget(m_sliderColorG, 9, 2);
    ringLayout->addWidget(new QLabel(QString::fromWCharArray(L"B:")), 10, 0);
    ringLayout->addWidget(m_spinColorB, 10, 1);
    ringLayout->addWidget(m_sliderColorB, 10, 2);
    contentLayout->addWidget(ringGroup);

    scrollArea->setWidget(contentWidget);
 
    QWidget* sidePanel = new QWidget(this);
    sidePanel->setMinimumWidth(270);
    sidePanel->setMaximumWidth(320);
    QVBoxLayout* sideLayout = new QVBoxLayout(sidePanel);
    sideLayout->setSpacing(10);
    sideLayout->setContentsMargins(0, 0, 0, 0);

    m_labelInfo = new QLabel();
    m_labelInfo->setWordWrap(true);
    m_labelInfo->setStyleSheet(
        "QLabel { color: #13293d; background-color: #edf4f8; border: 1px solid #c9dbe6; "
        "padding: 10px; border-radius: 6px; }");
    sideLayout->addWidget(m_labelInfo);

    m_labelPreview = new QLabel();
    m_labelPreview->setWordWrap(true);
    m_labelPreview->setStyleSheet(
        "QLabel { color: #1d3526; background-color: #e9f7ef; border: 1px solid #b7dcc1; "
        "padding: 10px; border-radius: 6px; font-weight: bold; }");
    sideLayout->addWidget(m_labelPreview);

    QGroupBox* previewGroup = new QGroupBox(QString::fromWCharArray(L"Предпросмотр"));
    QVBoxLayout* previewGroupLayout = new QVBoxLayout(previewGroup);
    previewGroupLayout->setSpacing(10);
    previewGroupLayout->setContentsMargins(10, 12, 10, 10);
    previewGroupLayout->addWidget(m_labelProfilePreview);

    sideLayout->addWidget(previewGroup);  
    sideLayout->addStretch();             

    // Сборка
    contentRow->addWidget(scrollArea, 1); 
    contentRow->addWidget(sidePanel, 0);  

    mainLayout->addLayout(contentRow, 1);
    QHBoxLayout* bottomLayout = new QHBoxLayout();

    btnEditProfiles = new QPushButton(QString::fromWCharArray(L"Редактировать профили"));
   
    btnEditProfiles->setEnabled(true);
   
    bottomLayout->addWidget(btnEditProfiles);
    m_btnEditProfiles = btnEditProfiles;

    bottomLayout->addStretch();

    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_buttonBox->button(QDialogButtonBox::Ok)->setText(QString::fromWCharArray(L"Применить"));
    m_buttonBox->button(QDialogButtonBox::Cancel)->setText(QString::fromWCharArray(L"Отмена"));
    bottomLayout->addWidget(m_buttonBox);

    mainLayout->addLayout(bottomLayout);

    connect(btnEditProfiles, &QPushButton::clicked, this, &RingSelectorDialogQt::onEditProfilesClicked);
}

void RingSelectorDialogQt::setupConnections()
{
    connect(m_comboProfile, QOverload<int>::of(&QComboBox::currentIndexChanged),
        [this](int) {
            updateProfilePreview();
            updatePreview();

            if ( edit && m_pring != nullptr) {
                if (m_selectedProfileIndex >= 0 && m_selectedProfileIndex < m_pring->ProfOfRing.size()) {
                    m_pring->ProfOfRing[m_selectedProfileIndex].type = m_comboProfile->currentData().toInt();
                    m_pring->recordGraphicsModified(); 
                }
            }
        });
    connect(m_sliderColorR, &QSlider::valueChanged, [this](int value) {
        if (m_spinColorR->value() != value)
            m_spinColorR->setValue(value);
        selectPaletteColor(selectedColor(), QString::fromWCharArray(L"Пользовательский RGB"), true);
    });
    connect(m_sliderColorG, &QSlider::valueChanged, [this](int value) {
        if (m_spinColorG->value() != value)
            m_spinColorG->setValue(value);
        selectPaletteColor(selectedColor(), QString::fromWCharArray(L"Пользовательский RGB"), true);
    });
    connect(m_sliderColorB, &QSlider::valueChanged, [this](int value) {
        if (m_spinColorB->value() != value)
            m_spinColorB->setValue(value);
        selectPaletteColor(selectedColor(), QString::fromWCharArray(L"Пользовательский RGB"), true);
    });
    connect(m_spinColorR, QOverload<int>::of(&QSpinBox::valueChanged), [this](int value) {
        if (m_sliderColorR->value() != value)
            m_sliderColorR->setValue(value);
        selectPaletteColor(selectedColor(), QString::fromWCharArray(L"Пользовательский RGB"), true);
    });
    connect(m_spinColorG, QOverload<int>::of(&QSpinBox::valueChanged), [this](int value) {
        if (m_sliderColorG->value() != value)
            m_sliderColorG->setValue(value);
        selectPaletteColor(selectedColor(), QString::fromWCharArray(L"Пользовательский RGB"), true);
    });
    connect(m_spinColorB, QOverload<int>::of(&QSpinBox::valueChanged), [this](int value) {
        if (m_sliderColorB->value() != value)
            m_sliderColorB->setValue(value);
        selectPaletteColor(selectedColor(), QString::fromWCharArray(L"Пользовательский RGB"), true);
    });
    connect(m_spinRingSize, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
        [this](double) {
            //updateStoneLimits();
    updatePreview(); });
    connect(m_spinBandWidth, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
        [this](double value) {
            updatePreview();
            if (edit && m_pring && m_selectedProfileIndex >= 0 && m_selectedProfileIndex < m_pring->ProfOfRing.size())
            {
                m_pring->ProfOfRing[m_selectedProfileIndex].widthScale = value;
                m_pring->recordGraphicsModified();
            }
        });

    connect(m_spinThickness, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
        [this](double value) {
            updatePreview();
            if (edit && m_pring && m_selectedProfileIndex >= 0 && m_selectedProfileIndex < m_pring->ProfOfRing.size())
            {
                m_pring->ProfOfRing[m_selectedProfileIndex].thickScale = value;
                m_pring->recordGraphicsModified();
            }
        });

 
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void RingSelectorDialogQt::updatePreview()
{
    QString text = QString::fromWCharArray(
        L"Кольцо: размер %1, ширина %2 мм, высота профиля %3 мм, цвет %4.")
        .arg(ringSize(), 0, 'f', 1)
        .arg(bandWidth(), 0, 'f', 2)
        .arg(thickness(), 0, 'f', 2)
        .arg(m_selectedColorName);

 /*   if (hasStone())
    {
        if (gemType() == "custom")
        {
            text += QString::fromWCharArray(L"\nВставка: круглая, %1 ct, диаметр %2 мм, глубина %3 мм.")
                .arg(m_spinGemCarat->value(), 0, 'f', 3)
                .arg(gemLength(), 0, 'f', 2)
                .arg(gemHeight(), 0, 'f', 2);
        }
        else if (gemType() == "princess")
        {
            text += QString::fromWCharArray(L"\nВставка: принцесса, %1 ct, %2×%2×%3 мм.")
                .arg(m_spinGemCarat->value(), 0, 'f', 3)
                .arg(gemLength(), 0, 'f', 2)
                .arg(gemHeight(), 0, 'f', 2);
        }
        else
        {
            text += QString::fromWCharArray(L"\nВставка: %1, %2 ct, размеры %3×%4×%5 мм.")
                .arg(m_comboGemType->currentText())
                .arg(m_spinGemCarat->value(), 0, 'f', 3)
                .arg(gemLength(), 0, 'f', 2)
                .arg(gemWidth(), 0, 'f', 2)
                .arg(gemHeight(), 0, 'f', 2);
        }

        if (settingType() == kSettingProng)
        {
            text += QString::fromWCharArray(L"\nЗакрепка: %1 мостика(ов)/лапок, посадочный радиус %2 мм.")
                .arg(prongCount())
                .arg(recommendedSeatRadius(), 0, 'f', 2);
        }
        else if (settingType() == kSettingBezel)
        {
            text += QString::fromWCharArray(L"\nЗакрепка: глухая, высота борта %1 мм, толщина борта %2 мм.")
                .arg(recommendedBezelHeight(), 0, 'f', 2)
                .arg(recommendedBezelThickness(), 0, 'f', 2);
        }
        else
        {
            text += QString::fromWCharArray(L"\nЗакрепка не используется.");
        }
    }
    else
    {*/
        text += QString::fromWCharArray(L"\nВставка не используется.");
    //}

    m_labelPreview->setText(text);
}

int RingSelectorDialogQt::profileType() const
{
    return m_comboProfile->currentData().toInt();
}

double RingSelectorDialogQt::ringSize() const
{
    return m_spinRingSize->value();
}

double RingSelectorDialogQt::bandWidth() const
{
    return m_spinBandWidth->value();
}

double RingSelectorDialogQt::thickness() const
{
    return m_spinThickness->value();
}

bool RingSelectorDialogQt::hasStone() const
{
    if (m_pring == nullptr) return false;
    bool b = !m_pring->gems.empty();
    return b;
}

QString RingSelectorDialogQt::gemType(int index) const
{
    return m_pring->gems[index].stoneShapeType;  // m_comboGemType->currentData().toString();
}

double RingSelectorDialogQt::gemLength(int index) const
{
    return m_pring->gems[index].stoneLength;
}

double RingSelectorDialogQt::gemWidth(int index) const
{
    return  m_pring->gems[index].stoneWidth;
}

double RingSelectorDialogQt::gemHeight(int index) const
{
    return  m_pring->gems[index].stoneHeight;
}

RingSelectorDialogQt::SettingType RingSelectorDialogQt::settingType(int index) const
{
    //return static_cast<SettingType>(m_comboSetting->currentData().toInt());
    return static_cast<SettingType>(m_pring->gems[index].set);
}

int RingSelectorDialogQt::prongCount(int index) const
{
    return m_pring->gems[index].prongCount;
}

void RingSelectorDialogQt::setProfileType(int value)
{
    m_comboProfile->setCurrentIndex(m_comboProfile->findData(value));
    updateProfilePreview();
    //updateStoneLimits();
    updatePreview();
    return;
}

void RingSelectorDialogQt::setRingEntity(CRingEntity&ent)
{
    m_pring = &ent;
}

void RingSelectorDialogQt::setRingSize(double value)
{
    m_spinRingSize->setValue(value);
    //updateStoneLimits();
    updatePreview();
    return;
}

void RingSelectorDialogQt::setBandWidth(double value)
{
    m_spinBandWidth->setValue(value);
    //updateStoneLimits();
    updatePreview();
}

void RingSelectorDialogQt::setThickness(double value)
{
    m_spinThickness->setValue(value);
    //updateStoneLimits();
    updatePreview();
}

//void RingSelectorDialogQt::setHasStone(bool value)
//{
//    //m_checkStone->setChecked(value);
//    updateGemControls();
//    updateStoneLimits();
//    updatePreview();
//}

//void RingSelectorDialogQt::setGemType(const QString& value)
//{
//    const int index = m_comboGemType->findData(value);
//    if (index >= 0)
//        m_comboGemType->setCurrentIndex(index);
//    m_currentStoneSizeIndex = 0;
//    //applyStoneEntryAt(0);
//    updateStoneLimits();
//    updatePreview();
//}

//void RingSelectorDialogQt::setGemDimensions(double length, double width, double height)
//{
//    const QVector<GemSizeEntry>& entries = GemSizeCatalog::entriesForGemType(gemType());
//    if (!entries.isEmpty())
//    {
//        int bestIndex = 0;
//        double bestScore = 1.0e18;
//        for (int i = 0; i < entries.size(); ++i)
//        {
//            const GemSizeEntry& e = entries[i];
//            const double score = std::abs(e.length - length) + std::abs(e.width - width) + std::abs(e.height - height);
//            if (score < bestScore)
//            {
//                bestScore = score;
//                bestIndex = i;
//            }
//        }
//        m_currentStoneSizeIndex = bestIndex;
//        //applyStoneEntryAt(bestIndex);
//    }
//    updateStoneLimits();
//    updatePreview();
//}

//void RingSelectorDialogQt::setSettingType(SettingType value)
//{
//    const int index = m_comboSetting->findData(value);
//    if (index >= 0)
//        m_comboSetting->setCurrentIndex(index);
//    updateGemControls();
//    updateStoneLimits();
//    updatePreview();
//}
//void RingSelectorDialogQt::setProngCount(int value)
//{
//    m_spinProngCount->setValue(value);
//    updatePreview();
//}
//void RingSelectorDialogQt::setGemTypeEnabled(bool enabled)
//{
//    m_gemTypeEditable = enabled;
//    updateGemControls();
//}

void RingSelectorDialogQt::setSelectedColor(const QColor& color, const QString& name)
{
    selectPaletteColor(color, name, false);
}

//void RingSelectorDialogQt::openStoneSizeList()
//{
//    const QVector<GemSizeEntry>& entries = GemSizeCatalog::entriesForGemType(gemType());
//    StoneSizeListDialog dialog(gemType(), entries, m_currentStoneSizeIndex, this);
//    if (dialog.exec() == QDialog::Accepted && dialog.selectedIndex() >= 0)
//    {
//        m_currentStoneSizeIndex = dialog.selectedIndex();
//        m_sliderStoneSize->setValue(m_currentStoneSizeIndex);
//        applyStoneEntryAt(m_currentStoneSizeIndex);
//    }
//}

//void RingSelectorDialogQt::applyStoneEntryAt(int index)
//{
//    const QVector<GemSizeEntry>& entries = GemSizeCatalog::entriesForGemType(gemType());
//    if (entries.isEmpty())
//        return;
//
//    if (index < 0)
//        index = 0;
//    if (index >= entries.size())
//        index = entries.size() - 1;
//
//    m_currentStoneSizeIndex = index;
//    const GemSizeEntry& entry = entries[index];
//    m_spinGemCarat->setValue(entry.carat);
//    m_spinGemLength->setValue(entry.length);
//    m_spinGemWidth->setValue(entry.width);
//    m_spinGemHeight->setValue(entry.height);
//    applyPreviewPixmap(
//        m_labelGemTopView,
//        GemSizeCatalog::createGemTopViewPreview(gemType(), QSize(132, 108)));
//    applyPreviewPixmap(
//        m_labelGemSideView,
//        GemSizeCatalog::createGemSideViewPreview(gemType(), QSize(132, 108)));
//    updateStoneLimits();
//    updatePreview();
//}

void RingSelectorDialogQt::updateProfilePreview()
{
    if (m_labelProfilePreview == nullptr || mylib == nullptr)
        return;

    const int type = profileType();

    applyPreviewPixmap(
        m_labelProfilePreview,
        GemSizeCatalog::createRingProfilePreview(profileType(), QSize(170, 120)));
    m_labelProfilePreview->setToolTip(mylib->GetName(type));
}

void RingSelectorDialogQt::applyMetalColorPreset(const QColor& color)
{
    QSignalBlocker blockRSpin(m_spinColorR);
    QSignalBlocker blockGSpin(m_spinColorG);
    QSignalBlocker blockBSpin(m_spinColorB);
    QSignalBlocker blockRSlider(m_sliderColorR);
    QSignalBlocker blockGSlider(m_sliderColorG);
    QSignalBlocker blockBSlider(m_sliderColorB);
    m_spinColorR->setValue(color.red());
    m_spinColorG->setValue(color.green());
    m_spinColorB->setValue(color.blue());
    m_sliderColorR->setValue(color.red());
    m_sliderColorG->setValue(color.green());
    m_sliderColorB->setValue(color.blue());
}

void RingSelectorDialogQt::updateColorPreview()
{
    if (m_labelColorPreview == nullptr)
        return;

    const QColor color = selectedColor();
    m_labelColorPreview->setText(
        m_selectedColorName);
    m_labelColorPreview->setStyleSheet(QString(
        "QLabel { background: %1; color: %2; border: 1px solid #5b5b66; border-radius: 6px; padding: 6px; }")
        .arg(color.name())
        .arg((color.lightness() < 110) ? "#f5f5f5" : "#111111"));
}

void RingSelectorDialogQt::selectPaletteColor(const QColor& color, const QString& name, bool custom)
{
    if (m_isUpdating)
        return;

    m_isUpdating = true;
    applyMetalColorPreset(color);
    m_selectedColorName = name;
    if (custom)
        m_selectedColorName = QString::fromWCharArray(L"Пользовательский RGB");
    updateColorPreview();
    updatePreview();
    m_isUpdating = false;
}

//void RingSelectorDialogQt::updatePreviewVisibility()
//{
//    const bool stoneVisible = hasStone();
//   /* m_labelGemPreviewTitle->setVisible(stoneVisible);
//    m_labelGemTopView->setVisible(stoneVisible);
//    m_labelGemSideView->setVisible(stoneVisible);*/
//}

double RingSelectorDialogQt::recommendedSeatRadius(int index) const
{
    const double seatBase = qMin(gemLength(index), gemWidth(index)) * 0.47;
    return clampValue(seatBase, 0.55, bandWidth() * 0.48);
}

double RingSelectorDialogQt::recommendedProngRadius(int index) const
{
    return clampValue(qMin(bandWidth(), gemWidth(index)) * 0.16, 0.38, 0.95);
}

double RingSelectorDialogQt::recommendedProngHeight(int index) const
{
    return clampValue(gemHeight(index) * 0.72, 0.95, 2.8);
}

double RingSelectorDialogQt::recommendedBezelHeight(int index) const
{
    return clampValue(gemHeight(index) * 0.84, 0.8, 3.0);
}

double RingSelectorDialogQt::recommendedBezelThickness(int index) const
{
    return clampValue(gemWidth(index) * 0.08, 0.25, 0.8);
}

QColor RingSelectorDialogQt::selectedColor() const
{
    return QColor(m_spinColorR->value(), m_spinColorG->value(), m_spinColorB->value());
}

