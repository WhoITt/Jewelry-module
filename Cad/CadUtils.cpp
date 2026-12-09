#include "pch.h"
#include "Cad/CadUtils.h"

#include <cwchar>
#include <vector>

namespace vkr {
    namespace cad {

        namespace {

            void moduleAnchor() {}

        } // namespace

        std::wstring moduleDirectory()
        {
            HMODULE module = nullptr;
            if (!GetModuleHandleExW(
                    GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    reinterpret_cast<LPCWSTR>(&moduleAnchor), &module))
            {
                return std::wstring();
            }

            std::vector<wchar_t> buffer(MAX_PATH);
            for (;;)
            {
                const DWORD len = GetModuleFileNameW(module, buffer.data(), static_cast<DWORD>(buffer.size()));
                if (len == 0)
                    return std::wstring();
                if (len < buffer.size())
                    break;
                buffer.resize(buffer.size() * 2);
            }

            std::wstring path(buffer.data());
            const size_t slash = path.find_last_of(L"\\/");
            return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
        }

        std::wstring profileLibraryFolder()
        {
            wchar_t env[MAX_PATH * 2] = {};
            const DWORD len = GetEnvironmentVariableW(L"VKR_PROFILE_LIBRARY", env, MAX_PATH * 2);
            if (len > 0 && len < MAX_PATH * 2)
                return env;
            return moduleDirectory() + L"\\ProfileLibrary";
        }

        std::shared_ptr<profile::ProfileLibrary> openProfileLibrary()
        {
            auto library = std::make_shared<profile::ProfileLibrary>();
            library->addRepository(std::make_shared<profile::FolderProfileRepository>(profileLibraryFolder(), L"Мои"));
            library->addRepository(std::make_shared<profile::BuiltinProfileRepository>());
            return library;
        }

        AcGeMatrix3d currentUcs()
        {
            AcGeMatrix3d ucs;
            if (acedGetCurrentUCS(ucs) != Acad::eOk)
                ucs.setToIdentity();
            return ucs;
        }

        AcGePoint3d toPoint(const ring::Vec3& v)
        {
            return AcGePoint3d(v.x, v.y, v.z);
        }

        AcGeVector3d toVector(const ring::Vec3& v)
        {
            return AcGeVector3d(v.x, v.y, v.z);
        }

        ring::Vec3 toVec3(const AcGePoint3d& p)
        {
            return ring::Vec3(p.x, p.y, p.z);
        }

        ring::Vec3 toVec3(const AcGeVector3d& v)
        {
            return ring::Vec3(v.x, v.y, v.z);
        }

        double drawingUnitsToMm(AcDbDatabase* db, bool* known)
        {
            if (known != nullptr)
                *known = false;
            if (db == nullptr || db->insunits() == AcDb::kUnitsUndefined)
                return 1.0;

            // Коэффициент даёт сам nanoCAD — для любых единиц INSUNITS, а не только мм / см / м / дюймов.
            double factor = 0.0;
            if (acdbGetUnitsConversion(db->insunits(), AcDb::kUnitsMillimeters, factor) != Acad::eOk || factor <= 0.0)
                return 1.0;
            if (known != nullptr)
                *known = true;
            return factor;
        }

        Acad::ErrorStatus appendToModelSpace(AcDbEntity* entity, AcDbObjectId& id, AcDbDatabase* db)
        {
            if (db == nullptr)
                db = acdbHostApplicationServices()->workingDatabase();
            AcDbBlockTable* table = nullptr;
            Acad::ErrorStatus es = db->getBlockTable(table, AcDb::kForRead);
            if (es != Acad::eOk)
                return es;

            AcDbBlockTableRecord* modelSpace = nullptr;
            es = table->getAt(ACDB_MODEL_SPACE, modelSpace, AcDb::kForWrite);
            table->close();
            if (es != Acad::eOk)
                return es;

            es = modelSpace->appendAcDbEntity(id, entity);
            modelSpace->close();
            return es;
        }

        std::wstring errorText(Acad::ErrorStatus es)
        {
            const ACHAR* text = acadErrorStatusText(es);
            if (text != nullptr && text[0] != 0)
                return text;
            return L"код " + std::to_wstring(static_cast<int>(es));
        }

        void printReport(const profile::ValidationReport& report)
        {
            for (const profile::Issue& issue : report.issues)
            {
                const bool isError = issue.severity == profile::Severity::Error;
                acutPrintf(isError ? L"\n  Ошибка: %s" : L"\n  Предупреждение: %s", issue.message.c_str());
            }
        }

    } // namespace cad
} // namespace vkr
