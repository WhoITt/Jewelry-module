#include "pch.h"
#include "Profiles/ProfileResolver.h"

namespace vkr {
namespace profile {

LibraryProfileSource::LibraryProfileSource(std::shared_ptr<const ProfileLibrary> library)
    : m_library(std::move(library))
{
}

bool LibraryProfileSource::find(const ProfileRef& ref, Profile& out, std::wstring& where) const
{
    if (!m_library)
        return false;
    LibraryEntry entry;
    if (!m_library->find(ref.id, entry))
        return false;
    out = entry.profile;
    where = L"библиотека («" + entry.sourceName + L"»)";
    return true;
}

void ProfileResolver::addSource(std::shared_ptr<IProfileSource> source)
{
    if (source)
        m_sources.push_back(std::move(source));
}

bool ProfileResolver::resolve(const ProfileRef& ref, ResolvedProfile& out, ValidationReport& report) const
{
    struct Candidate
    {
        Profile profile;
        std::wstring where;
    };
    std::vector<Candidate> candidates;

    for (const auto& source : m_sources)
    {
        Candidate c;
        if (!source->find(ref, c.profile, c.where))
            continue;
        if (!ref.contentHash.empty() && c.profile.contentHash == ref.contentHash)
        {
            out.profile = c.profile;
            out.where = c.where;
            out.exact = true;
            return true;
        }
        candidates.push_back(c);
    }

    if (candidates.empty())
    {
        report.error("PROFILE_NOT_FOUND", L"Профиль не найден ни в библиотеке, ни в чертеже.");
        return false;
    }

    const Candidate& best = candidates.front();
    out.profile = best.profile;
    out.where = best.where;
    out.exact = ref.contentHash.empty();
    if (!ref.contentHash.empty())
    {
        report.warning("PROFILE_CHANGED",
            L"Профиль «" + best.profile.name + L"» изменился с момента построения кольца (редакция " +
                std::to_wstring(ref.revision) + L" → " + std::to_wstring(best.profile.revision) +
                L"). Используется версия из: " + best.where + L".");
    }
    return true;
}

} // namespace profile
} // namespace vkr
