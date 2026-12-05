#include "pch.h"
#include "EditSingleProfileDialog.h"

#include <QVBoxLayout>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#pragma execution_character_set("utf-8")

EditSingleProfileDialog::EditSingleProfileDialog(const RingProfileData& pd, QWidget* parent)
    : QDialog(parent), profdata(pd)
{
    setWindowTitle(QString::fromWCharArray(L"Редактирование профиля"));
    setMinimumWidth(300);

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    QFormLayout* formLayout = new QFormLayout();

    m_spinAngle = new QDoubleSpinBox(this);
    m_spinAngle->setRange(0.0, 360.0);
    m_spinAngle->setDecimals(1); // Один знак после запятой
    m_spinAngle->setSuffix(QString::fromWCharArray(L" °"));
    m_spinAngle->setValue(profdata.angle); 
    formLayout->addRow(QString::fromWCharArray(L"Угол на кольце:"), m_spinAngle);

    m_spinWidth = new QDoubleSpinBox(this);
    m_spinWidth->setRange(0.5, 20.0);
    m_spinWidth->setDecimals(2);
    m_spinWidth->setSingleStep(0.1);
    m_spinWidth->setSuffix(QString::fromWCharArray(L" мм"));
    m_spinWidth->setValue(profdata.widthScale);
    formLayout->addRow(QString::fromWCharArray(L"Ширина шинки:"), m_spinWidth);

    m_spinThick = new QDoubleSpinBox(this);
    m_spinThick->setRange(0.5, 20.0);
    m_spinThick->setDecimals(2);
    m_spinThick->setSingleStep(0.1);
    m_spinThick->setSuffix(QString::fromWCharArray(L" мм"));
    m_spinThick->setValue(profdata.thickScale);
    formLayout->addRow(QString::fromWCharArray(L"Высота профиля:"), m_spinThick);

    mainLayout->addLayout(formLayout);

    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    mainLayout->addWidget(buttonBox);
}

RingProfileData EditSingleProfileDialog::getEditedProfile() const
{
    RingProfileData result = profdata; 

    result.angle = m_spinAngle->value();
    result.widthScale = m_spinWidth->value();
    result.thickScale = m_spinThick->value();

    return result;
}