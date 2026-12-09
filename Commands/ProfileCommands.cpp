#include "pch.h"
#include "Commands/ProfileCommands.h"

#include "VKR_NRX.h"

#include <QApplication>
#include <QDateTime>
#include <QString>
#include "hostQtUi.h"

#include "Cad/CadUtils.h"
#include "Cad/DrawingStorage.h"
#include "Cad/ProfileDrawing.h"
#include "Cad/RingSolidBuilder.h"
#include "Dialogs/ProfilePickerDialogQt.h"
#include "Profiles/ProfileResolver.h"
#include "Profiles/ProfileTemplates.h"

#include <cmath>
#include <cwchar>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace vkr {
    namespace commands {

        namespace {

            const wchar_t* const kCommandGroup = L"VKR_PROFILE_COMMANDS";
            const int kNameBufferSize = 512;
            const int kKeywordBufferSize = 64;
            const wchar_t* const kUnchanged = L"Запись в библиотеке не изменена.";

            // Родительское окно для Qt-диалогов (как в VKR_NRX.cpp).
            HWND dialogParent()
            {
                if (QApplication::instance() == nullptr)
                {
                    static int argc = 1;
                    static char appName[] = "VKR_NRX";
                    static char* argv[] = { appName, nullptr };
                    new QApplication(argc, argv);
                }
                return adsw_acadMainWnd();
            }

            std::wstring wide(const std::string& s)
            {
                return QString::fromStdString(s).toStdWString();
            }

            void printWarnings(const std::vector<std::wstring>& warnings)
            {
                for (const std::wstring& w : warnings)
                    acutPrintf(L"\n  Предупреждение: %s", w.c_str());
            }

            std::vector<profile::LibraryEntry> loadEntries(const profile::ProfileLibrary& library)
            {
                std::vector<std::wstring> warnings;
                std::vector<profile::LibraryEntry> entries = library.entries(&warnings);
                printWarnings(warnings);
                return entries;
            }

            // Ширина и толщина профиля (габарит полилинии внешнего контура).
            void profileSize(const profile::Profile& p, double& width, double& thickness)
            {
                AcGePoint2d low;
                AcGePoint2d high;
                width = 0.0;
                thickness = 0.0;
                if (profile::geometry::extents(p, low, high))
                {
                    width = high.y - low.y;
                    thickness = high.x - low.x;
                }
            }

            void printEntries(const std::vector<profile::LibraryEntry>& entries)
            {
                for (size_t i = 0; i < entries.size(); ++i)
                {
                    const profile::Profile& p = entries[i].profile;
                    double w = 0.0;
                    double t = 0.0;
                    profileSize(p, w, t);
                    acutPrintf(L"\n  %d. %s [%s]  %.2f × %.2f мм, ред. %d, id %s",
                        static_cast<int>(i + 1), p.name.c_str(), entries[i].sourceName.c_str(),
                        w, t, p.revision, wide(p.id).c_str());
                }
            }

            // Где искать профили: библиотека, затем копии в чертеже.
            profile::ProfileResolver makeResolver(const std::shared_ptr<profile::ProfileLibrary>& library, AcDbDatabase* db)
            {
                profile::ProfileResolver resolver;
                resolver.addSource(std::make_shared<profile::LibraryProfileSource>(library));
                resolver.addSource(std::make_shared<cad::DrawingProfileSource>(db));
                return resolver;
            }

            // Ключевое слово: локальное или глобальное (после "_") — оба считаются одним.
            bool keywordIs(const wchar_t* got, const wchar_t* local, const wchar_t* global)
            {
                return std::wcscmp(got, local) == 0 || std::wcscmp(got, global) == 0;
            }

            // Временный маркер базовой точки (до перерисовки экрана). point — мировые координаты.
            void drawAnchorMarker(const AcGePoint3d& point)
            {
                resbuf rb;
                double size = 1.0;
                if (acedGetVar(L"VIEWSIZE", &rb) == RTNORM && rb.restype == RTREAL && rb.resval.rreal > 0.0)
                    size = rb.resval.rreal / 60.0;

                // acedGrDraw рисует в координатах текущей ПСК.
                AcGePoint3d p = point;
                p.transformBy(cad::currentUcs().inverse());
                const ads_point a1 = { p.x - size, p.y - size, p.z };
                const ads_point a2 = { p.x + size, p.y + size, p.z };
                const ads_point b1 = { p.x - size, p.y + size, p.z };
                const ads_point b2 = { p.x + size, p.y - size, p.z };
                const int kYellow = 2;
                acedGrDraw(a1, a2, kYellow, 0);
                acedGrDraw(b1, b2, kYellow, 0);
            }

            // Выбор контуров профиля: полилинии и окружности.
            bool selectContours(AcDbObjectIdArray& ids)
            {
                resbuf* filter = acutBuildList(RTDXF0, L"LWPOLYLINE,CIRCLE", RTNONE);
                ads_name ss;
                const int rc = acedSSGet(NULL, NULL, NULL, filter, ss);
                if (filter != nullptr)
                    acutRelRb(filter);
                if (rc != RTNORM)
                    return false;

                NRX::Int32 count = 0;
                acedSSLength(ss, &count);
                for (NRX::Int32 i = 0; i < count; ++i)
                {
                    ads_name en;
                    AcDbObjectId id;
                    if (acedSSName(ss, i, en) == RTNORM && acdbGetObjectId(id, en) == Acad::eOk)
                        ids.append(id);
                }
                acedSSFree(ss);
                return ids.length() > 0;
            }

            void eraseEntities(const AcDbObjectIdArray& ids)
            {
                for (int i = 0; i < ids.length(); ++i)
                {
                    AcDbEntity* entity = nullptr;
                    if (acdbOpenObject(entity, ids[i], AcDb::kForWrite) == Acad::eOk)
                    {
                        entity->erase();
                        entity->close();
                    }
                }
            }

            void printSaved(const profile::Profile& p, const std::wstring& savedTo, bool newRecord)
            {
                profile::SectionProps props;
                profile::geometry::measure(p, props);
                if (newRecord)
                    acutPrintf(L"\nПрофиль «%s» сохранён как новая запись.", p.name.c_str());
                else
                    acutPrintf(L"\nПрофиль «%s»: сохранена редакция %d.", p.name.c_str(), p.revision);
                acutPrintf(L"\n  id %s, ред. %d", wide(p.id).c_str(), p.revision);
                acutPrintf(L"\n  Ширина %.2f мм, толщина %.2f мм, площадь %.3f мм²",
                    props.width(), props.thickness(), props.area);
                acutPrintf(L"\n  Файл: %s", savedTo.c_str());
                if (!newRecord)
                {
                    acutPrintf(L"\n  Следующие построения RINGSWEEP возьмут редакцию %d. Уже построенные кольца"
                               L" ссылаются на свою редакцию и её хеш и перестраиваются по копии в чертеже.",
                        p.revision);
                }
            }

            // --- RINGSWEEP --------------------------------------------------------------

            void cmdRingSweep()
            {
                AcDbDatabase* db = acdbHostApplicationServices()->workingDatabase();
                std::shared_ptr<profile::ProfileLibrary> library = cad::openProfileLibrary();
                const std::vector<profile::LibraryEntry> entries = loadEntries(*library);

                QWinWidget host(dialogParent());
                host.showCentered();
                ProfilePickerDialogQt dialog(entries, &host);
                if (dialog.exec() != QDialog::Accepted)
                {
                    acutPrintf(L"\nОперация отменена.");
                    return;
                }

                // Текущая редакция записи: по ней и строим.
                profile::LibraryEntry chosen;
                if (!library->find(dialog.selectedProfileId(), chosen))
                {
                    acutPrintf(L"\nПрофиль не найден в библиотеке.");
                    return;
                }

                ads_point picked;
                if (acedGetPoint(NULL, L"\nУкажите центр кольца: ", picked) != RTNORM)
                {
                    acutPrintf(L"\nТочка не указана.");
                    return;
                }

                // Кольцо ставится по текущей ПСК: ось пальца — Y ПСК, «верх» — Z ПСК.
                // В мировой системе это то же положение, что у команды RING.
                const AcGeMatrix3d ucs = cad::currentUcs();
                AcGePoint3d center = asPnt3d(picked);
                center.transformBy(ucs);
                AcGeVector3d axis = AcGeVector3d::kYAxis;
                axis.transformBy(ucs);
                AcGeVector3d up = AcGeVector3d::kZAxis;
                up.transformBy(ucs);

                ring::RingDefinition definition;
                definition.innerDiameter = dialog.innerDiameter();
                definition.frame.origin = cad::toVec3(center);
                definition.frame.axis = cad::toVec3(axis);
                definition.frame.up = cad::toVec3(up);

                ring::RingComponent component;
                component.path.kind = ring::PathDef::Kind::Circle;
                component.strategy = dialog.method();

                // Ссылка на точную редакцию: id + номер + хеш геометрии.
                const bool isTemplate = chosen.profile.source.kind == "template";
                ring::SectionStation station;
                station.profile.id = chosen.profile.id;
                station.profile.revision = chosen.profile.revision;
                station.profile.contentHash = chosen.profile.contentHash;
                if (isTemplate)
                {
                    station.width = dialog.width();
                    station.thickness = dialog.thickness();
                }
                else
                {
                    // Нарисованный профиль: масштаб только если ширину меняли.
                    station.width = dialog.widthChanged() ? dialog.width() : 0.0;
                    station.thickness = 0.0;
                }
                component.sections.push_back(station);
                definition.components.push_back(component);

                const profile::ProfileResolver resolver = makeResolver(library, db);
                const cad::RingSolidBuilder builder(resolver);
                cad::BuildResult result = builder.build(definition);
                if (!result.ok())
                {
                    acutPrintf(L"\nКольцо не построено:");
                    cad::printReport(result.report);
                    return;
                }

                AcCmColor gold;
                gold.setRGB(212, 175, 55);
                int added = 0;
                for (cad::BuiltBody& body : result.bodies)
                {
                    AcDb3dSolid* solid = body.solid.release();
                    solid->setDatabaseDefaults();
                    solid->setColor(gold);

                    AcDbObjectId solidId;
                    Acad::ErrorStatus es = cad::appendToModelSpace(solid, solidId);
                    if (es != Acad::eOk)
                    {
                        delete solid;
                        acutPrintf(L"\nНе удалось добавить тело в чертёж: %s", cad::errorText(es).c_str());
                        continue;
                    }
                    es = cad::storeRingDefinition(solid, definition, body.componentIds);
                    solid->close();
                    ++added;
                    if (es != Acad::eOk)
                    {
                        acutPrintf(L"\n  Предупреждение: описание кольца не сохранено в чертеже (%s).",
                            cad::errorText(es).c_str());
                    }
                }

                // Копии профилей в чертёж: каждую геометрию один раз. По ним кольцо
                // перестраивается и после того, как запись в библиотеке получит новую редакцию.
                std::set<std::string> embedded;
                for (const cad::ComponentReport& cr : result.components)
                {
                    for (const profile::ResolvedProfile& rp : cr.profiles)
                    {
                        const std::string key = rp.profile.id + "#" + std::to_string(rp.profile.revision) + "#" +
                                                rp.profile.contentHash;
                        if (!embedded.insert(key).second)
                            continue;
                        const Acad::ErrorStatus es = cad::embedProfile(db, rp.profile);
                        if (es != Acad::eOk)
                        {
                            acutPrintf(L"\n  Предупреждение: копия профиля не сохранена в чертеже (%s).",
                                cad::errorText(es).c_str());
                        }
                    }
                }

                acutPrintf(L"\n========================================");
                acutPrintf(L"\nКольцо построено, тел: %d", added);
                acutPrintf(L"\n----------------------------------------");
                acutPrintf(L"\n  Размер кольца: %.2f мм (внутренний диаметр)", definition.innerDiameter);
                for (const cad::ComponentReport& cr : result.components)
                {
                    acutPrintf(L"\n  Компонент «%s»: %s", wide(cr.componentId).c_str(), cr.strategyName.c_str());
                    for (size_t i = 0; i < cr.sizedProfiles.size(); ++i)
                    {
                        double w = 0.0;
                        double t = 0.0;
                        profileSize(cr.sizedProfiles[i], w, t);
                        acutPrintf(L"\n    Профиль: %s, ред. %d (%s), ширина %.2f мм, толщина %.2f мм",
                            cr.profiles[i].profile.name.c_str(), cr.profiles[i].profile.revision,
                            cr.profiles[i].where.c_str(), w, t);
                    }
                    if (cr.volume > 0.0)
                        acutPrintf(L"\n    Объём металла: %.2f мм³", cr.volume);
                }
                cad::printReport(result.report);
                acutPrintf(L"\n========================================");
            }

            // --- PROFILEEDIT ------------------------------------------------------------
            // Выбрать запись в библиотеке и открыть её контур в чертеже. Сохраняет правку
            // PROFILESAVE; пока его не вызвали, запись в библиотеке не меняется.

            void cmdProfileEdit()
            {
                AcDbDatabase* db = acdbHostApplicationServices()->workingDatabase();
                std::shared_ptr<profile::ProfileLibrary> library = cad::openProfileLibrary();
                const std::vector<profile::LibraryEntry> entries = loadEntries(*library);
                if (entries.empty())
                {
                    acutPrintf(L"\nБиблиотека пуста.");
                    return;
                }

                QWinWidget host(dialogParent());
                host.showCentered();
                ProfilePickerDialogQt dialog(entries, &host, ProfilePickerDialogQt::Purpose::OpenForEdit);
                if (dialog.exec() != QDialog::Accepted)
                {
                    acutPrintf(L"\nОперация отменена.");
                    return;
                }

                profile::LibraryEntry chosen;
                if (!library->find(dialog.selectedProfileId(), chosen))
                {
                    acutPrintf(L"\nПрофиль не найден в библиотеке.");
                    return;
                }

                ads_point picked;
                if (acedGetPoint(NULL, L"\nТочка вставки — базовая точка профиля: ", picked) != RTNORM)
                {
                    acutPrintf(L"\nОперация отменена.");
                    return;
                }

                // Профиль кладётся в плоскость XY текущей ПСК (X — толщина, Y — ширина),
                // в единицах чертежа. Всё это запоминается в связи контура с записью.
                const AcGeMatrix3d ucs = cad::currentUcs();
                AcGePoint3d at = asPnt3d(picked);
                at.transformBy(ucs);
                bool unitsKnown = true;
                const double unitsToMm = cad::drawingUnitsToMm(db, &unitsKnown);
                const cad::ProfilePlacement placement = cad::ProfilePlacement::inUcs(ucs, at, unitsToMm);

                cad::ContourLink link;
                link.mode = chosen.readOnly ? cad::ContourLink::Mode::Copy : cad::ContourLink::Mode::Edit;
                link.profileId = chosen.profile.id;
                link.baseRevision = chosen.profile.revision;
                link.baseHash = chosen.profile.contentHash;

                AcDbObjectIdArray ids;
                const Acad::ErrorStatus es = cad::insertProfile(chosen.profile, placement, &link, ids, db);
                if (es != Acad::eOk)
                {
                    eraseEntities(ids);
                    acutPrintf(L"\nКонтур не вставлен: %s", cad::errorText(es).c_str());
                    return;
                }

                acutPrintf(L"\nПрофиль «%s» открыт в чертеже, контуров: %d.", chosen.profile.name.c_str(), ids.length());
                if (chosen.readOnly)
                {
                    acutPrintf(L"\n  Это встроенный шаблон: PROFILESAVE сохранит его как вашу копию.");
                }
                else
                {
                    acutPrintf(L"\n  Открыта редакция %d. PROFILESAVE сохранит редакцию %d этой же записи (тот же id).",
                        chosen.profile.revision, chosen.profile.revision + 1);
                }
                if (!unitsKnown)
                    acutPrintf(L"\n  Единицы чертежа не заданы — контур вставлен в миллиметрах.");
                acutPrintf(L"\n  Меняйте контур штатными средствами: ручки, PEDIT, FILLET, STRETCH, MOVE, ROTATE.");
                acutPrintf(L"\n  Дуги остаются дугами, базовая точка и оси профиля следуют за контуром.");
                acutPrintf(L"\n  Сохранить: PROFILESAVE и выберите контуры. Отказаться: удалите контуры — запись не изменится.");
            }

            // --- PROFILESAVE ------------------------------------------------------------
            // Контур, открытый PROFILEEDIT, сохраняется новой редакцией той же записи
            // (или копией). Нарисованный с нуля контур — новой записью. Пока не выбран
            // последний ответ, в библиотеку ничего не пишется.

            struct SaveTarget
            {
                bool linked = false;                // у контуров есть связь с записью
                cad::ContourLink link;
                bool haveBase = false;              // запись по связи нашлась в библиотеке
                profile::LibraryEntry base;
                bool asRevision = false;            // новая редакция той же записи (иначе новая запись)
                int baseRevision = 0;               // редакция, на которую опирается правка
            };

            // Связь контуров с записью. Берётся у внешнего (самого большого) контура, иначе
            // у любого выбранного. Контуры разных записей вместе сохранить нельзя.
            bool findLink(const AcDbObjectIdArray& ids, cad::ContourLink& out, bool& linked)
            {
                linked = false;
                double bestArea = -1.0;
                std::string profileId;
                for (int i = 0; i < ids.length(); ++i)
                {
                    AcDbEntity* entity = nullptr;
                    if (acdbOpenObject(entity, ids[i], AcDb::kForRead) != Acad::eOk)
                        continue;
                    cad::ContourLink link;
                    const bool has = cad::readContourLink(entity, link);
                    double area = 0.0;
                    if (const AcDbCurve* curve = AcDbCurve::cast(entity))
                        curve->getArea(area);
                    entity->close();
                    if (!has)
                        continue;

                    if (!profileId.empty() && link.profileId != profileId)
                    {
                        acutPrintf(L"\nВыбраны контуры разных профилей — сохраняйте их по одному.");
                        return false;
                    }
                    profileId = link.profileId;
                    if (area > bestArea)
                    {
                        bestArea = area;
                        out = link;
                        linked = true;
                    }
                }
                return true;
            }

            void cmdProfileSave()
            {
                AcDbDatabase* db = acdbHostApplicationServices()->workingDatabase();
                acutPrintf(L"\nВыберите контуры профиля: внешний и, если есть, отверстия (полилинии, окружности).");
                AcDbObjectIdArray ids;
                if (!selectContours(ids))
                {
                    acutPrintf(L"\nКонтуры не выбраны. %s", kUnchanged);
                    return;
                }

                SaveTarget target;
                if (!findLink(ids, target.link, target.linked))
                    return;

                // Оси и единицы профиля: из связи (контур открыт PROFILEEDIT или вставлен
                // PROFILEINSERT), иначе — плоскость XY текущей ПСК и единицы чертежа.
                const AcGeMatrix3d ucs = cad::currentUcs();
                bool unitsKnown = true;
                const double drawingUnits = cad::drawingUnitsToMm(db, &unitsKnown);
                cad::ProfilePlacement placement;
                if (target.linked)
                {
                    placement = target.link.placement;
                    if (std::fabs(placement.unitsToMm - drawingUnits) > 1.0e-9 * drawingUnits)
                    {
                        acutPrintf(L"\nКонтур вставлен при %g мм в единице чертежа, сейчас единица чертежа — %g мм."
                                   L" Размеры считаю по единицам вставки.", placement.unitsToMm, drawingUnits);
                    }
                }
                else
                {
                    AcGePoint3d origin = AcGePoint3d::kOrigin;
                    origin.transformBy(ucs);
                    placement = cad::ProfilePlacement::inUcs(ucs, origin, drawingUnits);
                    acutPrintf(L"\nПрофиль читается в плоскости XY текущей ПСК:");
                    acutPrintf(L"\n  X — наружу от пальца (толщина), Y — вдоль пальца (ширина).");
                    if (!unitsKnown)
                        acutPrintf(L"\nЕдиницы чертежа не заданы — считаю, что чертёж в миллиметрах.");
                }

                profile::Profile p;
                std::wstring error;
                if (!cad::readContours(ids, placement, p.contours, error))
                {
                    acutPrintf(L"\n%s %s", error.c_str(), kUnchanged);
                    return;
                }

                // Запись, из которой открыт контур.
                std::shared_ptr<profile::ProfileLibrary> library = cad::openProfileLibrary();
                if (target.linked)
                {
                    target.haveBase = library->find(target.link.profileId, target.base);
                    if (!target.haveBase)
                    {
                        acutPrintf(L"\nЗаписи, из которой открыт контур (id %s), в библиотеке нет — сохраню профиль как новый.",
                            wide(target.link.profileId).c_str());
                    }
                }
                if (target.haveBase)
                {
                    acutPrintf(L"\nКонтур из библиотеки: «%s» (%s).", target.base.profile.name.c_str(),
                        target.base.sourceName.c_str());
                    if (target.base.profile.contours.size() != p.contours.size())
                    {
                        acutPrintf(L"\n  Внимание: в записи контуров %d, выбрано %d. Невыбранное отверстие пропадёт из профиля.",
                            static_cast<int>(target.base.profile.contours.size()), static_cast<int>(p.contours.size()));
                    }
                }

                // Новая редакция или копия.
                target.asRevision = target.haveBase && !target.base.readOnly &&
                                    target.link.mode == cad::ContourLink::Mode::Edit;
                target.baseRevision = target.link.baseRevision;
                if (target.haveBase && target.base.readOnly)
                    acutPrintf(L"\n  Встроенный шаблон не изменяется — будет сохранена ваша копия.");

                wchar_t keyword[kKeywordBufferSize] = {};
                if (target.asRevision)
                {
                    const profile::Profile& current = target.base.profile;
                    const bool conflict = current.revision != target.link.baseRevision ||
                                          (!target.link.baseHash.empty() && !current.contentHash.empty() &&
                                           current.contentHash != target.link.baseHash);
                    if (conflict)
                    {
                        acutPrintf(L"\nЗапись изменилась после открытия: открыта ред. %d, в библиотеке уже ред. %d.",
                            target.link.baseRevision, current.revision);
                        acedInitGet(0, L"Перезаписать Копия _ Overwrite Copy");
                        const int rc = acedGetKword(L"\nСохранить поверх или отдельной копией [Перезаписать/Копия] <Отмена>: ",
                            keyword, kKeywordBufferSize);
                        if (rc != RTNORM)
                        {
                            acutPrintf(L"\nОтменено. %s", kUnchanged);
                            return;
                        }
                        if (keywordIs(keyword, L"Перезаписать", L"Overwrite"))
                            target.baseRevision = current.revision;
                        else
                            target.asRevision = false;
                    }
                    else
                    {
                        acutPrintf(L"\n  Открыта редакция %d.", current.revision);
                        acedInitGet(0, L"Редакция Копия _ Revision Copy");
                        const int rc = acedGetKword(L"\nСохранить как [Редакция/Копия] <Редакция>: ", keyword, kKeywordBufferSize);
                        if (rc == RTNORM && keywordIs(keyword, L"Копия", L"Copy"))
                            target.asRevision = false;
                        else if (rc != RTNORM && rc != RTNONE)
                        {
                            acutPrintf(L"\nОтменено. %s", kUnchanged);
                            return;
                        }
                    }
                }

                // Свойства записи: имя, описание, категория, признаки — от исходной записи.
                if (target.haveBase)
                {
                    const std::vector<profile::Contour> contours = p.contours;
                    p = target.base.profile;
                    p.contours = contours;
                }
                else
                {
                    p.source.kind = "drawn";
                    p.category = "shank";
                }

                // Базовая точка. У открытого из библиотеки контура она уже есть: начало осей
                // профиля (в записи базовая точка всегда в (0, 0)), nanoCAD двигает её вместе с контуром.
                AcGePoint2d low;
                AcGePoint2d high;
                profile::geometry::extents(p, low, high);
                p.anchor = target.linked ? AcGePoint2d(0.0, 0.0) : profile::geometry::defaultAnchor(low, high);

                const AcGeMatrix3d toWorld = placement.profileToWorld();
                const AcGeMatrix3d toProfile = placement.worldToProfile();
                AcGePoint3d anchorWorld(p.anchor.x, p.anchor.y, 0.0);
                anchorWorld.transformBy(toWorld);
                drawAnchorMarker(anchorWorld);

                acedInitGet(0, NULL);
                ads_point basePoint;
                const int rcPoint = acedGetPoint(NULL, target.linked
                    ? L"\nБазовая точка — ляжет на внутреннюю поверхность кольца <оставить прежнюю (метка)>: "
                    : L"\nБазовая точка — ляжет на внутреннюю поверхность кольца <середина внутренней стороны (метка)>: ",
                    basePoint);
                acedRedraw(NULL, 1);
                if (rcPoint == RTNORM)
                {
                    // Точка ПСК -> мир -> оси профиля (мм). Точку вне плоскости профиля проецируем.
                    AcGePoint3d world = asPnt3d(basePoint);
                    world.transformBy(ucs);
                    AcGePoint3d local = world;
                    local.transformBy(toProfile);
                    if (std::fabs(local.z) > 1.0e-6)
                        acutPrintf(L"\nТочка вне плоскости профиля — взята её проекция на плоскость.");
                    p.anchor = AcGePoint2d(local.x, local.y);
                    anchorWorld = AcGePoint3d(local.x, local.y, 0.0);
                    anchorWorld.transformBy(toWorld);
                }
                else if (rcPoint != RTNONE)
                {
                    acutPrintf(L"\nОтменено. %s", kUnchanged);
                    return;
                }

                // Имя.
                std::wstring defaultName;
                if (target.haveBase)
                    defaultName = target.asRevision ? target.base.profile.name : target.base.profile.name + L" (копия)";
                else
                    defaultName = (QString::fromWCharArray(L"Профиль ") +
                                   QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm")).toStdWString();
                const std::wstring namePrompt = L"\nИмя профиля <" + defaultName + L">: ";
                // Размер буфера передаём явно: acedGetString без размера пишет до 1024 символов.
                wchar_t profileName[kNameBufferSize] = {};
                if (acedGetStringB(Adesk::kTrue, namePrompt.c_str(), profileName, kNameBufferSize) != RTNORM)
                {
                    acutPrintf(L"\nОтменено. %s", kUnchanged);
                    return;
                }
                p.name = profileName[0] != 0 ? std::wstring(profileName) : defaultName;

                // Изменилась ли геометрия (контуры относительно базовой точки).
                const bool shapeChanged = !target.haveBase || !profile::geometry::sameShape(p, target.base.profile);
                if (target.asRevision && !shapeChanged && p.name == target.base.profile.name)
                {
                    acutPrintf(L"\nИзменений нет: контур, базовая точка и имя совпадают с редакцией %d. %s",
                        target.base.profile.revision, kUnchanged);
                    return;
                }
                // Шаблон с изменённой геометрией формулами больше не пересоздать: профиль становится нарисованным.
                if (shapeChanged && p.source.kind == "template")
                {
                    p.source = profile::ProfileSource();
                    p.source.kind = "drawn";
                    p.namedPoints.clear();
                    acutPrintf(L"\n  Геометрия шаблона изменена — профиль сохраняется как нарисованный"
                               L" (масштабируется равномерно).");
                }

                std::wstring savedTo;
                const profile::ValidationReport report = target.asRevision
                    ? library->saveRevision(p, target.baseRevision, &savedTo)
                    : library->saveNew(p, &savedTo);
                if (!report.ok())
                {
                    acutPrintf(L"\nПрофиль не сохранён. %s", kUnchanged);
                    cad::printReport(report);
                    return;
                }

                // Контуры в чертеже теперь связаны с сохранённой редакцией: следующий
                // PROFILESAVE продолжит эту же запись.
                cad::ContourLink saved;
                saved.mode = cad::ContourLink::Mode::Edit;
                saved.profileId = p.id;
                saved.baseRevision = p.revision;
                saved.baseHash = p.contentHash;
                saved.placement = placement;
                saved.placement.anchor = anchorWorld;
                int unlinked = 0;
                for (int i = 0; i < ids.length(); ++i)
                {
                    AcDbEntity* entity = nullptr;
                    if (acdbOpenObject(entity, ids[i], AcDb::kForWrite) != Acad::eOk)
                    {
                        ++unlinked;
                        continue;
                    }
                    if (cad::storeContourLink(entity, saved) != Acad::eOk)
                        ++unlinked;
                    entity->close();
                }

                printSaved(p, savedTo, !target.asRevision);
                if (unlinked > 0)
                    acutPrintf(L"\n  Связь с записью не обновлена у контуров: %d (слой заблокирован?).", unlinked);
                cad::printReport(report);
            }

            // --- PROFILELIST ------------------------------------------------------------

            void cmdProfileList()
            {
                std::shared_ptr<profile::ProfileLibrary> library = cad::openProfileLibrary();
                const std::vector<profile::LibraryEntry> entries = loadEntries(*library);
                acutPrintf(L"\nПапка библиотеки: %s", cad::profileLibraryFolder().c_str());
                acutPrintf(L"\nПрофилей: %d", static_cast<int>(entries.size()));
                printEntries(entries);
            }

            // --- PROFILEINSERT ----------------------------------------------------------
            // Профиль как заготовка: PROFILESAVE по этим контурам создаёт новую запись.

            void cmdProfileInsert()
            {
                std::shared_ptr<profile::ProfileLibrary> library = cad::openProfileLibrary();
                const std::vector<profile::LibraryEntry> entries = loadEntries(*library);
                if (entries.empty())
                {
                    acutPrintf(L"\nБиблиотека пуста.");
                    return;
                }
                printEntries(entries);

                acedInitGet(RSG_NONULL | RSG_NOZERO | RSG_NONEG, NULL);
                int number = 0;
                if (acedGetInt(L"\nНомер профиля: ", &number) != RTNORM)
                    return;
                if (number < 1 || number > static_cast<int>(entries.size()))
                {
                    acutPrintf(L"\nНет профиля с таким номером.");
                    return;
                }

                ads_point picked;
                if (acedGetPoint(NULL, L"\nТочка вставки (базовая точка профиля): ", picked) != RTNORM)
                    return;

                // Профиль — в плоскость XY текущей ПСК, базовая точка — в указанную точку.
                const profile::LibraryEntry& entry = entries[number - 1];
                const profile::Profile p = profile::sizeProfile(entry.profile, 0.0, 0.0);
                AcDbDatabase* db = acdbHostApplicationServices()->workingDatabase();
                const AcGeMatrix3d ucs = cad::currentUcs();
                AcGePoint3d at = asPnt3d(picked);
                at.transformBy(ucs);
                const cad::ProfilePlacement placement = cad::ProfilePlacement::inUcs(ucs, at, cad::drawingUnitsToMm(db));

                cad::ContourLink link;
                link.mode = cad::ContourLink::Mode::Copy;
                link.profileId = entry.profile.id;
                link.baseRevision = entry.profile.revision;
                link.baseHash = entry.profile.contentHash;

                AcDbObjectIdArray ids;
                const Acad::ErrorStatus es = cad::insertProfile(p, placement, &link, ids, db);
                if (es != Acad::eOk)
                {
                    eraseEntities(ids);
                    acutPrintf(L"\nКонтур не вставлен: %s", cad::errorText(es).c_str());
                    return;
                }
                acutPrintf(L"\nВставлено контуров: %d. Измените их и сохраните новым профилем командой PROFILESAVE.",
                    ids.length());
                acutPrintf(L"\nЧтобы изменить саму запись библиотеки, используйте PROFILEEDIT.");
            }

        } // namespace

        void registerProfileCommands()
        {
            acedRegCmds->addCommand(kCommandGroup, L"RINGSWEEP", L"RINGSWEEP", ACRX_CMD_MODAL, cmdRingSweep);
            acedRegCmds->addCommand(kCommandGroup, L"PROFILESAVE", L"PROFILESAVE", ACRX_CMD_MODAL, cmdProfileSave);
            acedRegCmds->addCommand(kCommandGroup, L"PROFILEEDIT", L"PROFILEEDIT", ACRX_CMD_MODAL, cmdProfileEdit);
            acedRegCmds->addCommand(kCommandGroup, L"PROFILELIST", L"PROFILELIST", ACRX_CMD_MODAL, cmdProfileList);
            acedRegCmds->addCommand(kCommandGroup, L"PROFILEINSERT", L"PROFILEINSERT", ACRX_CMD_MODAL, cmdProfileInsert);
        }

        void unregisterProfileCommands()
        {
            acedRegCmds->removeGroup(kCommandGroup);
        }

    } // namespace commands
} // namespace vkr
