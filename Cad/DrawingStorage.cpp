#include "pch.h"
#include "Cad/DrawingStorage.h"

#include "Cad/CadUtils.h"
#include "Cad/TextChunks.h"
#include "Profiles/ProfileJson.h"
#include "Ring/RingJson.h"

#include <QString>

namespace vkr {
    namespace cad {

        namespace {

            const wchar_t* const kAppName = L"VKR_NRX";
            const wchar_t* const kFrameMarker = L"ring-frame";
            const wchar_t* const kContourMarker = L"profile-contour";
            const wchar_t* const kRingKey = L"VKR_RING";
            const wchar_t* const kProfilesDict = L"VKR_PROFILES";
            const size_t kChunk = 250;               // длина куска строки в XRecord
            const short kRecordFormatVersion = 1;
            const short kFrameFormatVersion = 1;
            const short kContourFormatVersion = 1;

            std::wstring wide(const std::string& s)
            {
                return QString::fromStdString(s).toStdWString();
            }

            std::string narrow(const std::wstring& s)
            {
                return QString::fromStdWString(s).toStdString();
            }

            // Ключ словаря: только безопасные символы.
            std::wstring safeKey(const std::string& id)
            {
                std::wstring key;
                for (char ch : id)
                {
                    const bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
                    key.push_back(ok ? static_cast<wchar_t>(ch) : L'_');
                }
                return key;
            }

            // Каждая редакция профиля хранится отдельно: кольца из разных редакций не мешают друг другу.
            std::wstring profileKey(const std::string& id, int revision)
            {
                return safeKey(id) + L"_r" + std::to_wstring(revision);
            }

            // Запасной ключ с началом хеша: если под основным ключом уже лежит другая геометрия
            // той же редакции (файл библиотеки правили не через плагин), её копию не затираем.
            std::wstring hashedProfileKey(const std::string& id, int revision, const std::string& contentHash)
            {
                const std::string prefix = "sha256:";
                std::string hex = contentHash.compare(0, prefix.size(), prefix) == 0 ? contentHash.substr(prefix.size())
                                                                                     : contentHash;
                return profileKey(id, revision) + L"_" + safeKey(hex.substr(0, 16));
            }

            // Цепочка resbuf, собираемая по одному элементу с проверкой каждого выделения памяти.
            class RbChain
            {
            public:
                RbChain() = default;
                RbChain(const RbChain&) = delete;
                RbChain& operator=(const RbChain&) = delete;
                ~RbChain()
                {
                    if (m_head != nullptr)
                        acutRelRb(m_head);
                }

                bool ok() const { return m_ok && m_head != nullptr; }
                resbuf* head() const { return m_head; }

                void addShort(int code, short value)
                {
                    if (resbuf* rb = append(code))
                        rb->resval.rint = value;
                }

                void addString(int code, const std::wstring& value)
                {
                    resbuf* rb = append(code);
                    if (rb == nullptr)
                        return;
                    ACHAR* copy = nullptr;
                    if (acutNewString(value.c_str(), copy) != Acad::eOk || copy == nullptr)
                    {
                        m_ok = false;
                        return;
                    }
                    rb->resval.rstring = copy;
                }

                void addLong(int code, int value)
                {
                    if (resbuf* rb = append(code))
                        rb->resval.rlong = value;
                }

                void addReal(int code, double value)
                {
                    if (resbuf* rb = append(code))
                        rb->resval.rreal = value;
                }

                void addTriple(int code, double x, double y, double z)
                {
                    if (resbuf* rb = append(code))
                    {
                        rb->resval.rpoint[0] = x;
                        rb->resval.rpoint[1] = y;
                        rb->resval.rpoint[2] = z;
                    }
                }

            private:
                resbuf* append(int code)
                {
                    if (!m_ok)
                        return nullptr;
                    resbuf* rb = acutNewRb(code);
                    if (rb == nullptr)
                    {
                        m_ok = false;
                        return nullptr;
                    }
                    if (m_head == nullptr)
                        m_head = rb;
                    else
                        m_tail->rbnext = rb;
                    m_tail = rb;
                    return rb;
                }

                resbuf* m_head = nullptr;
                resbuf* m_tail = nullptr;
                bool m_ok = true;
            };

            bool openProfilesDictionary(AcDbDatabase* db, AcDb::OpenMode mode, AcDbDictionary*& profiles,
                Acad::ErrorStatus& es)
            {
                profiles = nullptr;
                AcDbDictionary* nod = nullptr;
                es = db->getNamedObjectsDictionary(nod, mode == AcDb::kForWrite ? AcDb::kForWrite : AcDb::kForRead);
                if (es != Acad::eOk)
                    return false;

                AcDbObject* obj = nullptr;
                if (nod->getAt(kProfilesDict, obj, mode) == Acad::eOk)
                {
                    profiles = AcDbDictionary::cast(obj);
                    if (profiles == nullptr)
                    {
                        obj->close();
                        nod->close();
                        es = Acad::eWrongObjectType;
                        return false;
                    }
                    nod->close();
                    return true;
                }

                if (mode != AcDb::kForWrite)
                {
                    nod->close();
                    es = Acad::eKeyNotFound;
                    return false;
                }

                profiles = new AcDbDictionary();
                AcDbObjectId id;
                es = nod->setAt(kProfilesDict, profiles, id);
                nod->close();
                if (es != Acad::eOk)
                {
                    delete profiles;
                    profiles = nullptr;
                    return false;
                }
                return true;
            }

        } // namespace

        Acad::ErrorStatus writeJsonRecord(AcDbDictionary* dict, const wchar_t* key, const QByteArray& json)
        {
            if (dict == nullptr)
                return Acad::eNullObjectPointer;

            // Сначала собираем данные: если не хватит памяти, чертёж не трогаем.
            RbChain chain;
            chain.addShort(AcDb::kDxfInt16, kRecordFormatVersion);
            for (const std::wstring& piece : splitForRecord(QString::fromUtf8(json).toStdWString(), kChunk))
                chain.addString(AcDb::kDxfText, piece);
            if (!chain.ok())
                return Acad::eOutOfMemory;

            AcDbXrecord* record = nullptr;
            bool isNew = false;
            AcDbObject* existing = nullptr;
            if (dict->getAt(key, existing, AcDb::kForWrite) == Acad::eOk)
            {
                record = AcDbXrecord::cast(existing);
                if (record == nullptr)
                {
                    existing->close();
                    return Acad::eWrongObjectType;
                }
            }
            else
            {
                record = new AcDbXrecord();
                isNew = true;
            }

            Acad::ErrorStatus es = record->setFromRbChain(*chain.head());
            if (es == Acad::eOk && isNew)
            {
                AcDbObjectId id;
                es = dict->setAt(key, record, id);
            }
            if (isNew && es != Acad::eOk)
            {
                delete record;
                return es;
            }
            record->close();
            return es;
        }

        bool readJsonRecord(const AcDbDictionary* dict, const wchar_t* key, QByteArray& json)
        {
            if (dict == nullptr)
                return false;
            AcDbObject* obj = nullptr;
            if (dict->getAt(key, obj, AcDb::kForRead) != Acad::eOk)
                return false;
            AcDbXrecord* record = AcDbXrecord::cast(obj);
            if (record == nullptr)
            {
                obj->close();
                return false;
            }

            resbuf* chain = nullptr;
            const Acad::ErrorStatus es = record->rbChain(&chain);
            record->close();
            if (es != Acad::eOk || chain == nullptr)
                return false;

            std::wstring text;
            for (resbuf* rb = chain; rb != nullptr; rb = rb->rbnext)
            {
                if (rb->restype == AcDb::kDxfText && rb->resval.rstring != nullptr)
                    text += rb->resval.rstring;
            }
            acutRelRb(chain);
            json = QString::fromStdWString(text).toUtf8();
            return !json.isEmpty();
        }

        Acad::ErrorStatus storeRingFrame(AcDbEntity* entity, const ring::RingFrame& frame,
            const std::vector<std::string>& componentIds)
        {
            if (entity == nullptr)
                return Acad::eNullObjectPointer;
            acdbRegApp(kAppName);

            // 1011 — мировая точка, 1013 — мировое направление: их пересчитывает сам nanoCAD.
            RbChain chain;
            chain.addString(AcDb::kDxfRegAppName, kAppName);
            chain.addString(AcDb::kDxfXdAsciiString, kFrameMarker);
            chain.addShort(AcDb::kDxfXdInteger16, kFrameFormatVersion);
            chain.addTriple(AcDb::kDxfXdWorldXCoord, frame.origin.x, frame.origin.y, frame.origin.z);
            chain.addTriple(AcDb::kDxfXdWorldXDir, frame.axis.x, frame.axis.y, frame.axis.z);
            chain.addTriple(AcDb::kDxfXdWorldXDir, frame.up.x, frame.up.y, frame.up.z);
            for (const std::string& id : componentIds)
                chain.addString(AcDb::kDxfXdAsciiString, wide(id));
            if (!chain.ok())
                return Acad::eOutOfMemory;
            return entity->setXData(chain.head());
        }

        bool readRingFrame(const AcDbEntity* entity, ring::RingFrame& out)
        {
            if (entity == nullptr)
                return false;
            resbuf* xdata = entity->xData(kAppName);
            if (xdata == nullptr)
                return false;

            bool marker = false;
            bool hasOrigin = false;
            int directions = 0;
            ring::RingFrame frame;
            for (resbuf* rb = xdata; rb != nullptr; rb = rb->rbnext)
            {
                if (rb->restype == AcDb::kDxfXdAsciiString && rb->resval.rstring != nullptr &&
                    std::wstring(rb->resval.rstring) == kFrameMarker)
                {
                    marker = true;
                }
                else if (rb->restype == AcDb::kDxfXdWorldXCoord && !hasOrigin)
                {
                    frame.origin = ring::Vec3(rb->resval.rpoint[0], rb->resval.rpoint[1], rb->resval.rpoint[2]);
                    hasOrigin = true;
                }
                else if (rb->restype == AcDb::kDxfXdWorldXDir && directions < 2)
                {
                    const ring::Vec3 v(rb->resval.rpoint[0], rb->resval.rpoint[1], rb->resval.rpoint[2]);
                    if (directions == 0)
                        frame.axis = v;
                    else
                        frame.up = v;
                    ++directions;
                }
            }
            acutRelRb(xdata);

            if (!marker || !hasOrigin || directions < 2)
                return false;
            out = frame;
            return true;
        }

        Acad::ErrorStatus storeRingDefinition(AcDbEntity* entity, const ring::RingDefinition& ring,
            const std::vector<std::string>& componentIds)
        {
            if (entity == nullptr)
                return Acad::eNullObjectPointer;

            Acad::ErrorStatus es = entity->createExtensionDictionary();
            if (es != Acad::eOk && es != Acad::eAlreadyInDb)
                return es;

            AcDbDictionary* dict = nullptr;
            es = acdbOpenObject(dict, entity->extensionDictionary(), AcDb::kForWrite);
            if (es != Acad::eOk)
                return es;
            es = writeJsonRecord(dict, kRingKey, ring::ringToJson(ring));
            dict->close();
            if (es != Acad::eOk)
                return es;

            return storeRingFrame(entity, ring.frame, componentIds);
        }

        bool readRingDefinition(const AcDbObjectId& entityId, ring::RingDefinition& out, std::wstring* error)
        {
            AcDbEntity* entity = nullptr;
            if (acdbOpenObject(entity, entityId, AcDb::kForRead) != Acad::eOk)
                return false;
            const AcDbObjectId dictId = entity->extensionDictionary();
            ring::RingFrame liveFrame;
            const bool hasLiveFrame = readRingFrame(entity, liveFrame);
            entity->close();
            if (dictId.isNull())
                return false;

            AcDbDictionary* dict = nullptr;
            if (acdbOpenObject(dict, dictId, AcDb::kForRead) != Acad::eOk)
                return false;
            QByteArray json;
            const bool found = readJsonRecord(dict, kRingKey, json);
            dict->close();
            if (!found || !ring::ringFromJson(json, out, error))
                return false;

            // Положение берём с тела: оно могло быть перенесено или повёрнуто после построения.
            if (hasLiveFrame)
                out.frame = liveFrame;
            return true;
        }

        Acad::ErrorStatus embedProfile(AcDbDatabase* db, const profile::Profile& p)
        {
            if (db == nullptr)
                return Acad::eNullObjectPointer;

            AcDbDictionary* profiles = nullptr;
            Acad::ErrorStatus es = Acad::eOk;
            if (!openProfilesDictionary(db, AcDb::kForWrite, profiles, es))
                return es;

            // Копия редакции уже есть. Та же геометрия — перезаписываем (тот же JSON).
            // Другая — кладём рядом под ключом с хешем: старые кольца сохраняют свою копию.
            const std::string hash = profile::computeContentHash(p);
            std::wstring key = profileKey(p.id, p.revision);
            QByteArray existingJson;
            profile::Profile existing;
            if (readJsonRecord(profiles, key.c_str(), existingJson) && profile::profileFromJson(existingJson, existing) &&
                existing.contentHash != hash)
            {
                key = hashedProfileKey(p.id, p.revision, hash);
            }

            es = writeJsonRecord(profiles, key.c_str(), profile::profileToJson(p, true));
            profiles->close();
            return es;
        }

        bool readEmbeddedProfile(AcDbDatabase* db, const profile::ProfileRef& ref, profile::Profile& out)
        {
            if (db == nullptr)
                return false;
            AcDbDictionary* profiles = nullptr;
            Acad::ErrorStatus es = Acad::eOk;
            if (!openProfilesDictionary(db, AcDb::kForRead, profiles, es))
                return false;

            QByteArray json;
            profile::Profile byRevision;
            const bool hasRevision = readJsonRecord(profiles, profileKey(ref.id, ref.revision).c_str(), json) &&
                                     profile::profileFromJson(json, byRevision);
            bool found = false;
            if (hasRevision && (ref.contentHash.empty() || byRevision.contentHash == ref.contentHash))
            {
                out = byRevision;
                found = true;
            }
            else if (!ref.contentHash.empty())
            {
                profile::Profile byHash;
                QByteArray hashedJson;
                if (readJsonRecord(profiles, hashedProfileKey(ref.id, ref.revision, ref.contentHash).c_str(), hashedJson) &&
                    profile::profileFromJson(hashedJson, byHash))
                {
                    out = byHash;
                    found = true;
                }
            }
            if (!found && hasRevision)
            {
                // Та же редакция, но другая геометрия: поиск по ссылке предупредит об этом.
                out = byRevision;
                found = true;
            }
            profiles->close();
            return found;
        }

        Acad::ErrorStatus storeContourLink(AcDbEntity* entity, const ContourLink& link)
        {
            if (entity == nullptr)
                return Acad::eNullObjectPointer;
            acdbRegApp(kAppName);

            // 1011 / 1013 — мировые точка и направления: nanoCAD двигает их вместе с контуром.
            // 1040 — просто число: масштаб единиц не меняется командой SCALE.
            const ProfilePlacement& pl = link.placement;
            RbChain chain;
            chain.addString(AcDb::kDxfRegAppName, kAppName);
            chain.addString(AcDb::kDxfXdAsciiString, kContourMarker);
            chain.addShort(AcDb::kDxfXdInteger16, kContourFormatVersion);
            chain.addString(AcDb::kDxfXdAsciiString, link.mode == ContourLink::Mode::Copy ? L"copy" : L"edit");
            chain.addString(AcDb::kDxfXdAsciiString, wide(link.profileId));
            chain.addString(AcDb::kDxfXdAsciiString, wide(link.baseHash));
            chain.addLong(AcDb::kDxfXdInteger32, link.baseRevision);
            chain.addTriple(AcDb::kDxfXdWorldXCoord, pl.anchor.x, pl.anchor.y, pl.anchor.z);
            chain.addTriple(AcDb::kDxfXdWorldXDir, pl.uAxis.x, pl.uAxis.y, pl.uAxis.z);
            chain.addTriple(AcDb::kDxfXdWorldXDir, pl.vAxis.x, pl.vAxis.y, pl.vAxis.z);
            chain.addReal(AcDb::kDxfXdReal, pl.unitsToMm);
            if (!chain.ok())
                return Acad::eOutOfMemory;
            return entity->setXData(chain.head());
        }

        bool readContourLink(const AcDbEntity* entity, ContourLink& out)
        {
            if (entity == nullptr)
                return false;
            resbuf* xdata = entity->xData(kAppName);
            if (xdata == nullptr)
                return false;

            ContourLink link;
            int strings = 0;
            int directions = 0;
            bool marker = false;
            bool hasAnchor = false;
            bool hasRevision = false;
            for (resbuf* rb = xdata; rb != nullptr; rb = rb->rbnext)
            {
                if (rb->restype == AcDb::kDxfXdAsciiString)
                {
                    const std::wstring s = rb->resval.rstring != nullptr ? rb->resval.rstring : L"";
                    if (strings == 0)
                        marker = s == kContourMarker;
                    else if (strings == 1)
                        link.mode = s == L"copy" ? ContourLink::Mode::Copy : ContourLink::Mode::Edit;
                    else if (strings == 2)
                        link.profileId = narrow(s);
                    else if (strings == 3)
                        link.baseHash = narrow(s);
                    ++strings;
                }
                else if (rb->restype == AcDb::kDxfXdInteger32)
                {
                    link.baseRevision = static_cast<int>(rb->resval.rlong);
                    hasRevision = true;
                }
                else if (rb->restype == AcDb::kDxfXdWorldXCoord && !hasAnchor)
                {
                    link.placement.anchor = AcGePoint3d(rb->resval.rpoint[0], rb->resval.rpoint[1], rb->resval.rpoint[2]);
                    hasAnchor = true;
                }
                else if (rb->restype == AcDb::kDxfXdWorldXDir && directions < 2)
                {
                    const AcGeVector3d v(rb->resval.rpoint[0], rb->resval.rpoint[1], rb->resval.rpoint[2]);
                    if (directions == 0)
                        link.placement.uAxis = v;
                    else
                        link.placement.vAxis = v;
                    ++directions;
                }
                else if (rb->restype == AcDb::kDxfXdReal)
                {
                    link.placement.unitsToMm = rb->resval.rreal;
                }
            }
            acutRelRb(xdata);

            if (!marker || link.profileId.empty() || !hasRevision || !hasAnchor || directions < 2 ||
                !link.placement.normalize())
            {
                return false;
            }
            out = link;
            return true;
        }

        DrawingProfileSource::DrawingProfileSource(AcDbDatabase* db)
            : m_db(db)
        {
        }

        bool DrawingProfileSource::find(const profile::ProfileRef& ref, profile::Profile& out, std::wstring& where) const
        {
            if (!readEmbeddedProfile(m_db, ref, out))
                return false;
            where = L"копия в чертеже";
            return true;
        }

    } // namespace cad
} // namespace vkr
