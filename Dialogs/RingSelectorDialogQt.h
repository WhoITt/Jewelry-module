#pragma once

#include <vector>
#include <QDialog>
#include "GemSizeCatalog.h"
#include "../Ring/CRingEntity.h"

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QSlider;
class QColor;

class RingProfileLibrary;

class RingSelectorDialogQt : public QDialog
{
public:
    enum SettingType
    {
        kSettingNone = 0,
        kSettingProng = 1,
        kSettingBezel = 2
    };

    explicit RingSelectorDialogQt(RingProfileLibrary& lib, QWidget* parent = nullptr);
    ~RingSelectorDialogQt() override = default;
    void setRingEntity(CRingEntity&);
    int profileType() const;
    double ringSize() const;
    double bandWidth() const;
    double thickness() const;
    CRingEntity* m_pring=nullptr;
    bool edit = false;
    bool hasStone() const;
    QString gemType(int) const;
    double gemLength(int) const;
    double gemWidth(int) const;
    double gemHeight(int) const;
    double getAngleOfAddedProf();
    void setAngleChanged(double);
    SettingType settingType(int) const;
    int prongCount(int) const;
    QPushButton* m_btnEditProfiles = nullptr;
    void onEditProfilesClicked();
    void onAngleChanged(double value);
    //void setProfList(const std::vector<RingProfileData>&pl);
    //const std::vector<RingProfileData>& getProfList() const;
    //std::vector<RingProfileData> proflist;
    void setProfileType(int value);
    void setRingSize(double value);
    void setBandWidth(double value);
    void setThickness(double value);
    //void setHasStone(bool value);
    void setGemType(const QString& value);
    void setGemDimensions(double length, double width, double height);
    //void setSettingType(SettingType value);
    //void setProngCount(int value);
    void setGemTypeEnabled(bool enabled);
    void setSelectedColor(const QColor& color, const QString& name);

    double recommendedSeatRadius(int) const;
    double recommendedProngRadius(int) const;
    double recommendedProngHeight(int) const;
    double recommendedBezelHeight(int) const;
    double recommendedBezelThickness(int) const;
    QColor selectedColor() const;

private:
    void setupUi();
    void setupConnections();
    //void updateGemControls();
    //void updateSettingOptions();
    //void updateStoneLimits();
    void updatePreview();
    //void openStoneSizeList();
    //void applyStoneEntryAt(int index);
    void updateProfilePreview();
    void applyMetalColorPreset(const QColor& color);
    void updateColorPreview();
    void selectPaletteColor(const QColor& color, const QString& name, bool custom);
    //void updatePreviewVisibility();

private:

    QComboBox* m_comboProfile = nullptr;
    QDoubleSpinBox* m_spinRingSize = nullptr;
    QDoubleSpinBox* m_spinBandWidth = nullptr;
    QDoubleSpinBox* m_spinThickness = nullptr;
    QSpinBox* m_spinColorR = nullptr;
    QSpinBox* m_spinColorG = nullptr;
    QSpinBox* m_spinColorB = nullptr;
    QSlider* m_sliderColorR = nullptr;
    QSlider* m_sliderColorG = nullptr;
    QSlider* m_sliderColorB = nullptr;
    QLabel* m_labelProfilePreview = nullptr;
    QLabel* m_labelColorPreview = nullptr;
    QPushButton* btnEditProfiles = nullptr;
    //QLabel* m_labelGemPreviewTitle = nullptr;
    int IDofChosen=-5;

    //QCheckBox* m_checkStone = nullptr;
    //QComboBox* m_comboGemType = nullptr;
    //QDoubleSpinBox* m_spinGemCarat = nullptr;
    //QDoubleSpinBox* m_spinGemLength = nullptr;
    //QDoubleSpinBox* m_spinGemWidth = nullptr;
    //QDoubleSpinBox* m_spinGemHeight = nullptr;
    //QSlider* m_sliderStoneSize = nullptr;
    //QPushButton* m_buttonStoneSizeList = nullptr;
    //QLabel* m_labelGemTopView = nullptr;
    //QLabel* m_labelGemSideView = nullptr;

    //QComboBox* m_comboSetting = nullptr;
    //QSpinBox* m_spinProngCount = nullptr;
    //QLabel* m_labelSettingCount = nullptr;

    QLabel* m_labelInfo = nullptr;
    QLabel* m_labelLimits = nullptr;
    QLabel* m_labelPreview = nullptr;
    QLabel* m_labelGemCarat = nullptr;
    QLabel* m_labelGemLength = nullptr;
    QLabel* m_labelGemWidth = nullptr;
    QLabel* m_labelGemHeight = nullptr;

    QDialogButtonBox* m_buttonBox = nullptr;
    bool m_isUpdating = false;
    //bool m_gemTypeEditable = true;
    int m_currentStoneSizeIndex = 0;
    int m_selectedProfileIndex = -1;
    double angle=0.0;
    QString m_selectedColorName;
    RingProfileLibrary* mylib; 
    QSlider* m_sliderAngle;
    QLabel* m_labelAngleValue;
  
};
