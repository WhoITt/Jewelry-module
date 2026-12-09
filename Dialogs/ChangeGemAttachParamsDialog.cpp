#include "pch.h"
#include "ChangeGemAttachParamsDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QSlider>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QSpinBox>
#include <Dialogs/GemstoneSelectorDialogQt.h>

ChangeGemAttachParamsDialog::ChangeGemAttachParamsDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QString::fromWCharArray(L"Параметры камней"));
    resize(500, 450);
    setupUi();
}

void ChangeGemAttachParamsDialog::setupUi()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);

    m_listWidget = new QListWidget(this);
    mainLayout->addWidget(m_listWidget, 1); 
    QHBoxLayout* controlRow = new QHBoxLayout();

    QLabel* labelSetting = new QLabel(QString::fromWCharArray(L"Закрепка:"), this);
    m_comboSetting = new QComboBox(this);
    m_comboSetting->addItem(QString::fromWCharArray(L"Без закрепки"), 0);
    m_comboSetting->addItem(QString::fromWCharArray(L"Крапановая"), 1);
    m_comboSetting->addItem(QString::fromWCharArray(L"Глухая"), 2);
    m_comboSetting->setEnabled(false);

    m_labelSettingCount = new QLabel(QString::fromWCharArray(L"Количество крапанов:"));
    m_spinProngCount = new QSpinBox();
    m_spinProngCount->setRange(3, 8);
    m_spinProngCount->setValue(4);
    m_spinProngCount->setMinimumHeight(30); 

    controlRow->addWidget(labelSetting);
    controlRow->addWidget(m_comboSetting);
    controlRow->addSpacing(20);                
    controlRow->addWidget(m_labelSettingCount);
    controlRow->addWidget(m_spinProngCount);

    mainLayout->addLayout(controlRow);

    QHBoxLayout* controlAngle = new QHBoxLayout();

    QLabel* labelAngle = new QLabel(QString::fromWCharArray(L"Угол:"), this);
    m_sliderAngle = new QSlider(Qt::Horizontal, this);
    m_sliderAngle->setRange(0, 360);
    m_sliderAngle->setEnabled(false); 

    m_labelAngle = new QLabel(QString::fromWCharArray(L"°"), this);
    m_labelAngle->setMinimumWidth(40);

    controlAngle->addWidget(labelAngle);        
    controlAngle->addWidget(m_sliderAngle, 1); 
    controlAngle->addWidget(m_labelAngle);     
    mainLayout->addLayout(controlAngle);
 
    QHBoxLayout* btnRow = new QHBoxLayout();
    m_btnEdit = new QPushButton(QString::fromWCharArray(L"Редактировать"), this);
    m_btnDelete = new QPushButton(QString::fromWCharArray(L"Удалить"), this);
    m_btnEdit->setEnabled(false);
    m_btnDelete->setEnabled(false);

    btnRow->addWidget(m_btnEdit);
    btnRow->addWidget(m_btnDelete);
    btnRow->addStretch();
    mainLayout->addLayout(btnRow);

    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);

    connect(m_listWidget, &QListWidget::itemSelectionChanged, this, &ChangeGemAttachParamsDialog::onListItemSelected);
    connect(m_sliderAngle, &QSlider::valueChanged, this, &ChangeGemAttachParamsDialog::onSliderChanged);
    connect(m_comboSetting, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ChangeGemAttachParamsDialog::onSettingChanged);
    connect(m_btnDelete, &QPushButton::clicked, this, &ChangeGemAttachParamsDialog::onDeleteClicked);
    connect(m_btnEdit, &QPushButton::clicked, this, &ChangeGemAttachParamsDialog::onEditClicked);
    connect(m_spinProngCount, QOverload<int>::of(&QSpinBox::valueChanged), this, &ChangeGemAttachParamsDialog::onProngCountChanged);
}

void ChangeGemAttachParamsDialog::setGemArray(std::vector<GemData>& gemsarr)
{
    rebuildList();
}

void ChangeGemAttachParamsDialog::setGemToAttach(GemData& gem)
{
    m_ring->gems.push_back(gem);
    rebuildList();
}

void ChangeGemAttachParamsDialog::rebuildList()
{
    m_listWidget->clear();
    m_selectedIndex = -1;

    for (size_t i = 0; i < m_ring->gems.size(); ++i) {
        QString info = QString::fromWCharArray(L"Камень %1 | Угол: %2° | Закрепка: %3")
            .arg(i + 1)
            .arg(m_ring->gems[i].angle)
            .arg(m_ring->gems[i].attachtype); 

        QListWidgetItem* item = new QListWidgetItem(info, m_listWidget);
        item->setData(Qt::UserRole, i); 
    }

    if (m_listWidget->count() > 0) {
        m_listWidget->setCurrentRow(0);
    }
    else {
        m_selectedIndex = -1;
        updateControlsFromSelection();
    }
}

void ChangeGemAttachParamsDialog::updateControlsFromSelection()
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_ring->gems.size()) {
        m_sliderAngle->setEnabled(false);
        m_comboSetting->setEnabled(false);
        m_btnEdit->setEnabled(false);
        m_btnDelete->setEnabled(false);
        return;
    }

    m_sliderAngle->setEnabled(true);
    m_comboSetting->setEnabled(true);
    m_btnEdit->setEnabled(true);
    m_btnDelete->setEnabled(true);

    m_sliderAngle->blockSignals(true);
    m_comboSetting->blockSignals(true);

    m_sliderAngle->setValue(static_cast<int>(m_ring->gems[m_selectedIndex].angle));
    m_labelAngle->setText(QString::number(m_ring->gems[m_selectedIndex].angle) + "°");

    int settingIdx = m_comboSetting->findData(m_ring->gems[m_selectedIndex].attachtype);
    if (settingIdx != -1) m_comboSetting->setCurrentIndex(settingIdx);

    m_spinProngCount->setEnabled(m_ring->gems[m_selectedIndex].attachtype == 1);

    m_sliderAngle->blockSignals(false);
    m_comboSetting->blockSignals(false);
}

void ChangeGemAttachParamsDialog::setRing(CRingEntity&ring)
{
    m_ring = &ring;
    return;
}

void ChangeGemAttachParamsDialog::setgemtoedit(CJewelryGemstone&gem)
{
    stone = &gem;
}

void ChangeGemAttachParamsDialog::onListItemSelected()
{

    QListWidgetItem* item = m_listWidget->currentItem();
    if (item) {
        m_selectedIndex = item->data(Qt::UserRole).toInt();
        updateControlsFromSelection();
    }
}

void ChangeGemAttachParamsDialog::onSliderChanged(int value)
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_ring->gems.size()) return;
    bool isTooClose = false;
    for (size_t i = 0; i < m_ring->gems.size(); ++i) {
        if (i == m_selectedIndex) continue; 

        double diff = std::abs(value - m_ring->gems[i].angle);
        if (diff > 180.0) diff = 360.0 - diff;

        if (diff < 5.0) { 
            isTooClose = true;
            break;
        }
    }

    if (isTooClose) {
        m_labelAngle->setStyleSheet("color: red; font-weight: bold;");
        m_labelAngle->setToolTip(QString::fromWCharArray(L"Угол слишком близок к другому камню!"));
    }
    else {
        m_labelAngle->setStyleSheet("");
        m_labelAngle->setToolTip("");
    }

    QListWidgetItem* item = m_listWidget->item(m_selectedIndex);
    if (item) {
        item->setText(QString::fromWCharArray(L"Камень %1 | Угол: %2° | Закрепка: %3")
            .arg(m_selectedIndex + 1)
            .arg(value)
            .arg(m_ring->gems[m_selectedIndex].attachtype));
    }

    auto& gem = m_ring->gems[m_selectedIndex];

    const double deltaRad = (double(value) - gem.angle) * M_PI / 180.0;
    if (deltaRad == 0.0) return;
    CJewelryGemstone* pGemstone = nullptr;
    bool needClose = false;

    if (stone != nullptr && stone->id() == gem.stoneId) {
        pGemstone = stone; 
    }
    else {
        if (acdbOpenObject(pGemstone, gem.stoneId, AcDb::kForWrite) != Acad::eOk || pGemstone == nullptr) {
            return;
        }
        needClose = true;
    }

    double pavilionDepth = pGemstone->getMyField();

    double length, width, height;
    pGemstone->getDimensions(length, width, height);

    AcGePoint3d basePos = m_ring->getGemPosition(value);
    AcGeVector3d radialDir = basePos - m_ring->center();
    radialDir.normalize();

    double offsetDist = pavilionDepth - (height * 0.06);

    if (offsetDist < 0.0) offsetDist = 0.0;

    AcGePoint3d finalPos = basePos + radialDir * offsetDist;

    AcGeVector3d vec = finalPos - gem.stoneCenter;
    AcGeMatrix3d move = AcGeMatrix3d::translation(vec);
    AcGeMatrix3d rotate;
    rotate.setToRotation(deltaRad, AcGeVector3d::kYAxis, gem.stoneCenter);

    pGemstone->transformBy(rotate);
    pGemstone->transformBy(move);

    gem.stoneCenter = finalPos;
    gem.angle = double(value);

    if (needClose) {
        pGemstone->close();
    }
    m_labelAngle->setText(QString::number(value) + QString::fromWCharArray(L"°"));
    m_ring->recordGraphicsModified();
}

void ChangeGemAttachParamsDialog::onSettingChanged(int index)
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_ring->gems.size()) return;

    int attachType = m_comboSetting->currentData().toInt();
    m_ring->gems[m_selectedIndex].attachtype = attachType;
    m_spinProngCount->setEnabled(attachType == 1);
    QListWidgetItem* item = m_listWidget->item(m_selectedIndex);
    if (item) {
        item->setText(QString::fromWCharArray(L"Камень %1 | Угол: %2° | Закрепка: %3")
            .arg(m_selectedIndex + 1)
            .arg(m_ring->gems[m_selectedIndex].angle)
            .arg(attachType));
    }
}

void ChangeGemAttachParamsDialog::onDeleteClicked()
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_ring->gems.size()) return;

    m_ring->gems.erase(m_ring->gems.begin() + m_selectedIndex);
    m_selectedIndex = -1;
    rebuildList(); 
    m_ring->recordGraphicsModified();
}

void ChangeGemAttachParamsDialog::onProngCountChanged(int value)
{
    m_ring->setProngCount(value, m_selectedIndex);
    m_ring->recordGraphicsModified();
}

void ChangeGemAttachParamsDialog::onEditClicked()
{
        if (m_selectedIndex < 0 || m_selectedIndex >= m_ring->gems.size()) return;

        CJewelryGemstone* pGemstone = nullptr;
        if (acdbOpenObject(pGemstone, m_ring->gems[m_selectedIndex].stoneId, AcDb::kForWrite) != Acad::eOk || pGemstone == nullptr)
        {
            acutPrintf(L"\nВыбранный объект не является камнем.");
            return;
        }

    const QString gemType = QString::fromWCharArray(pGemstone->typeId());
    double length = 0.0;
    double width = 0.0;
    double height = 0.0;
    pGemstone->getDimensions(length, width, height);

    GemstoneSelectorDialogQt dialog;
    dialog.setWindowTitle(QString::fromWCharArray(L"Редактирование камня"));
    dialog.setGemType(gemType);
    dialog.setGemDimensions(length, width, height);
    dialog.setQuantity(1);
    dialog.setQuantityEnabled(false);
    dialog.setGemTypeEnabled(false);


    if (dialog.exec() != QDialog::Accepted)
    {
        pGemstone->close();
        return;
    }

    pGemstone->setDimensions(dialog.getLength(), dialog.getWidth(), dialog.getHeight());
    pGemstone->setColor(pGemstone->defaultColor());

    m_ring->gems[m_selectedIndex].stoneLength = dialog.getLength();
    m_ring->gems[m_selectedIndex].stoneWidth = dialog.getWidth();
    m_ring->gems[m_selectedIndex].stoneHeight = dialog.getHeight();

    pGemstone->close();
    rebuildList();
    m_ring->recordGraphicsModified();
}