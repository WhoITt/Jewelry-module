#pragma once

// Поиск профиля по ссылке из описания кольца.
// Источники (библиотека, копия в чертеже) перебираются по порядку; сначала ищется
// точное совпадение геометрии по хешу во всех источниках, и только если его нет —
// профиль с тем же id (с предупреждением, что он изменился).

#include "Profiles/ProfileLibrary.h"
#include "Profiles/ProfileModel.h"
#include "Profiles/ProfileValidator.h"

#include <memory>
#include <string>
#include <vector>

namespace vkr {
namespace profile {

class IProfileSource
{
public:
    virtual ~IProfileSource() = default;

    // Профиль с id из ссылки. where — где нашли (для сообщений пользователю).
    virtual bool find(const ProfileRef& ref, Profile& out, std::wstring& where) const = 0;
};

class LibraryProfileSource : public IProfileSource
{
public:
    explicit LibraryProfileSource(std::shared_ptr<const ProfileLibrary> library);
    bool find(const ProfileRef& ref, Profile& out, std::wstring& where) const override;

private:
    std::shared_ptr<const ProfileLibrary> m_library;
};

struct ResolvedProfile
{
    Profile profile;
    std::wstring where;
    bool exact = false;          // геометрия совпала с той, по которой строили
};

class ProfileResolver
{
public:
    void addSource(std::shared_ptr<IProfileSource> source);
    bool resolve(const ProfileRef& ref, ResolvedProfile& out, ValidationReport& report) const;

private:
    std::vector<std::shared_ptr<IProfileSource>> m_sources;
};

} // namespace profile
} // namespace vkr
