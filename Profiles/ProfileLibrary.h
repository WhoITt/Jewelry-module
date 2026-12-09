#pragma once

// Библиотека профилей: набор хранилищ с приоритетом.
// Сейчас: папка с файлами *.vkrprofile рядом с плагином + встроенные шаблоны.
// Запись библиотеки — профиль с постоянным id; каждое сохранение правки
// увеличивает её редакцию, id не меняется.

#include "Profiles/ProfileModel.h"
#include "Profiles/ProfileValidator.h"

#include <memory>
#include <string>
#include <vector>

namespace vkr {
namespace profile {

class IProfileRepository
{
public:
    virtual ~IProfileRepository() = default;

    virtual std::wstring displayName() const = 0;
    virtual bool readOnly() const = 0;
    virtual std::vector<Profile> loadAll(std::vector<std::wstring>* warnings = nullptr) const = 0;
    virtual bool save(const Profile& p, std::wstring* error = nullptr) = 0;
    virtual bool remove(const std::string& id, std::wstring* error = nullptr) = 0;
};

// Встроенные шаблоны с параметрами по умолчанию.
class BuiltinProfileRepository : public IProfileRepository
{
public:
    std::wstring displayName() const override;
    bool readOnly() const override { return true; }
    std::vector<Profile> loadAll(std::vector<std::wstring>* warnings = nullptr) const override;
    bool save(const Profile& p, std::wstring* error = nullptr) override;
    bool remove(const std::string& id, std::wstring* error = nullptr) override;
};

// Папка: один файл <id>.vkrprofile (JSON) на запись. Новая редакция заменяет файл
// целиком и атомарно (QSaveFile): при сбое остаётся прежний файл.
class FolderProfileRepository : public IProfileRepository
{
public:
    FolderProfileRepository(const std::wstring& folder, const std::wstring& displayName);

    std::wstring folder() const { return m_folder; }
    std::wstring filePathFor(const std::string& id) const;

    std::wstring displayName() const override { return m_displayName; }
    bool readOnly() const override { return false; }
    std::vector<Profile> loadAll(std::vector<std::wstring>* warnings = nullptr) const override;
    bool save(const Profile& p, std::wstring* error = nullptr) override;
    bool remove(const std::string& id, std::wstring* error = nullptr) override;

private:
    std::wstring m_folder;
    std::wstring m_displayName;
};

struct LibraryEntry
{
    Profile profile;
    std::wstring sourceName;    // «Встроенные», «Мои» ...
    bool readOnly = true;
    std::shared_ptr<IProfileRepository> repository;   // где лежит запись
};

class ProfileLibrary
{
public:
    // Хранилища в порядке приоритета: первое добавленное важнее.
    void addRepository(std::shared_ptr<IProfileRepository> repo);

    // Все профили; при совпадении id побеждает хранилище с большим приоритетом.
    std::vector<LibraryEntry> entries(std::vector<std::wstring>* warnings = nullptr) const;
    bool find(const std::string& id, LibraryEntry& out) const;

    // Новая пользовательская запись: новый id, редакция 1. Так же сохраняется
    // копия встроенного шаблона. Профиль проверяется, базовая точка переносится в (0,0).
    // При ошибке ничего не пишется и p не меняется.
    ValidationReport saveNew(Profile& p, std::wstring* savedTo = nullptr);

    // Новая редакция существующей пользовательской записи с тем же id.
    // baseRevision — редакция, открытая для правки: если в библиотеке уже другая,
    // запись не трогается (REVISION_CONFLICT). При любой ошибке файл остаётся прежним.
    ValidationReport saveRevision(Profile& p, int baseRevision, std::wstring* savedTo = nullptr);

    bool remove(const std::string& id, std::wstring* error = nullptr);

private:
    std::shared_ptr<IProfileRepository> firstWritable() const;
    ValidationReport store(Profile& p, IProfileRepository& target, std::wstring* savedTo) const;

    std::vector<std::shared_ptr<IProfileRepository>> m_repos;
};

} // namespace profile
} // namespace vkr
