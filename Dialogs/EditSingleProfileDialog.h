#pragma once
#include <qdialog.h>
#include <Ring/CRingEntity.h>
#include <QDialog>

class QDoubleSpinBox;

class EditSingleProfileDialog : public QDialog
{
public:
    explicit EditSingleProfileDialog(const RingProfileData& pd, QWidget* parent = nullptr);
    RingProfileData getEditedProfile() const;

private:
    RingProfileData profdata; 

    // Поля ввода
    QDoubleSpinBox* m_spinAngle = nullptr;
    QDoubleSpinBox* m_spinWidth = nullptr;
    QDoubleSpinBox* m_spinThick = nullptr;
};

