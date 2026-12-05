#pragma once
#include <qdialog.h>
#include <QDialog>
#include <vector>
#include <Ring/CRingEntity.h>

class QSpinBox;
class QListWidget;
class QSlider;
class QComboBox;
class QLabel;
class QPushButton;

class ChangeGemAttachParamsDialog : public QDialog
{
    //Q_OBJECT
public:
    explicit ChangeGemAttachParamsDialog(QWidget* parent = nullptr);

    void setGemArray(std::vector<GemData>& gemsarr);
    void setGemToAttach(GemData& gem);
    void setgemtoedit(CJewelryGemstone&);
    CJewelryGemstone* stone = nullptr;

    void setRing(CRingEntity&);
private:
    void setupUi();
    void rebuildList();
    void updateControlsFromSelection();
   
    CRingEntity* m_ring = nullptr;
    //std::vector<GemData>* m_gems; // Локальная копия массива
    int m_selectedIndex = -1;    // Индекс выбранного камня

    // Виджеты
    QListWidget* m_listWidget = nullptr;
    QSlider* m_sliderAngle = nullptr;
    QLabel* m_labelAngle = nullptr;
    QComboBox* m_comboSetting = nullptr;
    QPushButton* m_btnDelete = nullptr;
    QPushButton* m_btnEdit = nullptr;
    QLabel* m_labelSettingCount = nullptr;
    QSpinBox* m_spinProngCount = nullptr;

private slots:
    void onSliderChanged(int value);
    void onSettingChanged(int index);
    void onDeleteClicked();
    void onEditClicked();
    void onListItemSelected();
    void onProngCountChanged(int value);
};

