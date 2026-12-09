#pragma once

// Окно библиотеки профилей: список, превью сечения, результат проверки.
//   BuildRing  — для RINGSWEEP: ещё размер кольца, ширина/толщина и способ построения;
//   OpenForEdit — для PROFILEEDIT: выбрать запись, чтобы открыть её контур в чертеже.

#include "Profiles/ProfileLibrary.h"

#include <QDialog>
#include <QPixmap>
#include <QSize>

#include <string>
#include <vector>

class QComboBox;
class QDialogButtonBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QWidget;

class ProfilePickerDialogQt : public QDialog
{
public:
    enum class Purpose
    {
        BuildRing,
        OpenForEdit
    };

    ProfilePickerDialogQt(const std::vector<vkr::profile::LibraryEntry>& entries, QWidget* parent = nullptr,
        Purpose purpose = Purpose::BuildRing);
    ~ProfilePickerDialogQt() override = default;

    std::string selectedProfileId() const;
    double innerDiameter() const;
    double width() const;
    double thickness() const;
    std::string method() const;          // "revolve" | "sweep"

    // Пользователь менял ширину. Для нарисованного профиля без изменений
    // ширину не передаём — профиль строится как есть, без округления.
    bool widthChanged() const { return m_widthEdited; }

    // Превью сечения (используется и в других окнах).
    static QPixmap renderProfile(const vkr::profile::Profile& p, const QSize& size);

private:
    void setupUi();
    void onProfileChanged();
    void onWidthChanged();
    void updatePreview();
    const vkr::profile::LibraryEntry* current() const;
    vkr::profile::Profile sizedProfile() const;

private:
    std::vector<vkr::profile::LibraryEntry> m_entries;
    Purpose m_purpose = Purpose::BuildRing;

    QListWidget* m_list = nullptr;
    QLabel* m_preview = nullptr;
    QLabel* m_info = nullptr;
    QLabel* m_report = nullptr;
    QWidget* m_sizeForm = nullptr;
    QDoubleSpinBox* m_diameter = nullptr;
    QDoubleSpinBox* m_width = nullptr;
    QDoubleSpinBox* m_thickness = nullptr;
    QComboBox* m_method = nullptr;
    QDialogButtonBox* m_buttons = nullptr;
    bool m_widthEdited = false;
};
