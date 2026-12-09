#include "pch.h"
#include "Profiles/ProfileLibrary.h"

#include "Profiles/ProfileJson.h"
#include "Profiles/ProfileTemplates.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QString>
#include <QUuid>

#include <set>

namespace vkr {
namespace profile {

namespace {

const char* const kFileExtension = ".vkrprofile";

QString qs(const std::wstring& s) { return QString::fromStdWString(s); }

// В имени файла оставляем только безопасные символы.
QString safeFileStem(const std::string& id)
{
    QString stem;
    for (char ch : id)
    {
        const bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                        (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
        stem.append(ok ? QChar(ch) : QChar('_'));
    }
    return stem;
}

std::string nowUtc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
}

} // namespace

// --- BuiltinProfileRepository -----------------------------------------------

std::wstring BuiltinProfileRepository::displayName() const
{
    return L"Встроенные";
}

std::vector<Profile> BuiltinProfileRepository::loadAll(std::vector<std::wstring>*) const
{
    std::vector<Profile> list;
    for (const auto& t : builtinTemplates())
    {
        Profile p = t->generate({});
        p.contentHash = computeContentHash(p);
        list.push_back(p);
    }
    return list;
}

bool BuiltinProfileRepository::save(const Profile&, std::wstring* error)
{
    if (error != nullptr)
        *error = L"Встроенные профили изменять нельзя.";
    return false;
}

bool BuiltinProfileRepository::remove(const std::string&, std::wstring* error)
{
    if (error != nullptr)
        *error = L"Встроенные профили удалять нельзя.";
    return false;
}

// --- FolderProfileRepository ------------------------------------------------

FolderProfileRepository::FolderProfileRepository(const std::wstring& folder, const std::wstring& displayName)
    : m_folder(folder)
    , m_displayName(displayName)
{
}

std::wstring FolderProfileRepository::filePathFor(const std::string& id) const
{
    return QDir(qs(m_folder)).filePath(safeFileStem(id) + kFileExtension).toStdWString();
}

std::vector<Profile> FolderProfileRepository::loadAll(std::vector<std::wstring>* warnings) const
{
    std::vector<Profile> list;
    QDir dir(qs(m_folder));
    if (!dir.exists())
        return list;

    const QStringList files = dir.entryList(QStringList() << (QString("*") + kFileExtension), QDir::Files, QDir::Name);
    for (const QString& name : files)
    {
        QFile f(dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly))
        {
            if (warnings != nullptr)
                warnings->push_back(L"Не удалось открыть " + name.toStdWString());
            continue;
        }
        Profile p;
        std::wstring error;
        std::wstring warning;
        if (!profileFromJson(f.readAll(), p, &error, &warning))
        {
            if (warnings != nullptr)
                warnings->push_back(name.toStdWString() + L": " + error);
            continue;
        }
        if (p.id.empty())
        {
            if (warnings != nullptr)
                warnings->push_back(name.toStdWString() + L": у профиля нет id, файл пропущен.");
            continue;
        }
        if (!warning.empty() && warnings != nullptr)
            warnings->push_back(name.toStdWString() + L": " + warning);
        list.push_back(p);
    }
    return list;
}

bool FolderProfileRepository::save(const Profile& p, std::wstring* error)
{
    if (!QDir().mkpath(qs(m_folder)))
    {
        if (error != nullptr)
            *error = L"Не удалось создать папку " + m_folder;
        return false;
    }

    // QSaveFile пишет во временный файл и подменяет им прежний только после commit().
    QSaveFile f(qs(filePathFor(p.id)));
    if (!f.open(QIODevice::WriteOnly))
    {
        if (error != nullptr)
            *error = L"Не удалось записать " + filePathFor(p.id);
        return false;
    }
    f.write(profileToJson(p));
    if (!f.commit())
    {
        if (error != nullptr)
            *error = L"Не удалось сохранить " + filePathFor(p.id);
        return false;
    }
    return true;
}

bool FolderProfileRepository::remove(const std::string& id, std::wstring* error)
{
    const QString path = qs(filePathFor(id));
    if (!QFileInfo::exists(path))
    {
        if (error != nullptr)
            *error = L"Профиль не найден в папке.";
        return false;
    }
    if (!QFile::remove(path))
    {
        if (error != nullptr)
            *error = L"Не удалось удалить " + path.toStdWString();
        return false;
    }
    return true;
}

// --- ProfileLibrary ---------------------------------------------------------

void ProfileLibrary::addRepository(std::shared_ptr<IProfileRepository> repo)
{
    if (repo)
        m_repos.push_back(repo);
}

std::vector<LibraryEntry> ProfileLibrary::entries(std::vector<std::wstring>* warnings) const
{
    std::vector<LibraryEntry> result;
    std::set<std::string> seen;
    for (const auto& repo : m_repos)
    {
        for (const Profile& p : repo->loadAll(warnings))
        {
            if (!seen.insert(p.id).second)
                continue;
            LibraryEntry e;
            e.profile = p;
            e.sourceName = repo->displayName();
            e.readOnly = repo->readOnly();
            e.repository = repo;
            result.push_back(e);
        }
    }
    return result;
}

bool ProfileLibrary::find(const std::string& id, LibraryEntry& out) const
{
    for (const LibraryEntry& e : entries())
    {
        if (e.profile.id == id)
        {
            out = e;
            return true;
        }
    }
    return false;
}

std::shared_ptr<IProfileRepository> ProfileLibrary::firstWritable() const
{
    for (const auto& repo : m_repos)
    {
        if (!repo->readOnly())
            return repo;
    }
    return nullptr;
}

ValidationReport ProfileLibrary::store(Profile& p, IProfileRepository& target, std::wstring* savedTo) const
{
    geometry::moveAnchorToOrigin(p);
    ValidationReport report = validateProfile(p);
    if (!report.ok())
        return report;

    p.schemaVersion = kProfileSchemaVersion;
    p.modifiedUtc = nowUtc();
    if (p.createdUtc.empty())
        p.createdUtc = p.modifiedUtc;
    p.contentHash = computeContentHash(p);

    std::wstring error;
    if (!target.save(p, &error))
    {
        report.error("SAVE_FAILED", error);
        return report;
    }

    if (savedTo != nullptr)
    {
        auto folder = dynamic_cast<FolderProfileRepository*>(&target);
        *savedTo = folder != nullptr ? folder->filePathFor(p.id) : target.displayName();
    }
    return report;
}

ValidationReport ProfileLibrary::saveNew(Profile& p, std::wstring* savedTo)
{
    ValidationReport report;
    std::shared_ptr<IProfileRepository> target = firstWritable();
    if (!target)
    {
        report.error("NO_WRITABLE_REPOSITORY", L"Нет папки библиотеки, доступной для записи.");
        return report;
    }

    Profile candidate = p;
    candidate.id = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    candidate.revision = 1;
    candidate.createdUtc.clear();
    report = store(candidate, *target, savedTo);
    if (report.ok())
        p = candidate;
    return report;
}

ValidationReport ProfileLibrary::saveRevision(Profile& p, int baseRevision, std::wstring* savedTo)
{
    ValidationReport report;
    LibraryEntry existing;
    if (p.id.empty() || !find(p.id, existing))
    {
        report.error("PROFILE_NOT_FOUND", L"Записи с таким id в библиотеке нет — сохраните профиль как новый.");
        return report;
    }
    if (existing.readOnly || !existing.repository)
    {
        report.error("READ_ONLY", L"Встроенные профили изменять нельзя — сохраните пользовательскую копию.");
        return report;
    }
    if (existing.profile.revision != baseRevision)
    {
        report.error("REVISION_CONFLICT",
            L"Запись изменилась после открытия: открыта редакция " + std::to_wstring(baseRevision) +
                L", в библиотеке уже " + std::to_wstring(existing.profile.revision) + L".");
        return report;
    }

    Profile candidate = p;
    candidate.revision = existing.profile.revision + 1;
    candidate.createdUtc = existing.profile.createdUtc;
    report = store(candidate, *existing.repository, savedTo);
    if (report.ok())
        p = candidate;
    return report;
}

bool ProfileLibrary::remove(const std::string& id, std::wstring* error)
{
    for (const auto& repo : m_repos)
    {
        if (repo->readOnly())
            continue;
        if (repo->remove(id, nullptr))
            return true;
    }
    if (error != nullptr)
        *error = L"Профиль не найден среди изменяемых.";
    return false;
}

} // namespace profile
} // namespace vkr
