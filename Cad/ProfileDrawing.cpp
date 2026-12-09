#include "pch.h"
#include "Cad/ProfileDrawing.h"

#include "Cad/CadUtils.h"
#include "Cad/DrawingStorage.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace vkr {
    namespace cad {

        // --- ProfilePlacement -------------------------------------------------------

        ProfilePlacement::ProfilePlacement()
            : anchor(AcGePoint3d::kOrigin)
            , uAxis(AcGeVector3d::kXAxis)
            , vAxis(AcGeVector3d::kYAxis)
        {
        }

        ProfilePlacement ProfilePlacement::inUcs(const AcGeMatrix3d& ucs, const AcGePoint3d& anchorWcs, double unitsToMm)
        {
            ProfilePlacement placement;
            placement.anchor = anchorWcs;
            placement.uAxis = AcGeVector3d::kXAxis;
            placement.uAxis.transformBy(ucs);
            placement.vAxis = AcGeVector3d::kYAxis;
            placement.vAxis.transformBy(ucs);
            placement.unitsToMm = unitsToMm;
            placement.normalize();
            return placement;
        }

        bool ProfilePlacement::normalize()
        {
            if (!(unitsToMm > 0.0))
                unitsToMm = 1.0;
            if (uAxis.length() < 1.0e-12)
                return false;
            uAxis.normalize();
            vAxis = vAxis - uAxis * vAxis.dotProduct(uAxis);
            if (vAxis.length() < 1.0e-12)
                return false;
            vAxis.normalize();
            return true;
        }

        AcGeMatrix3d ProfilePlacement::profileToWorld() const
        {
            // Мм профиля -> единицы чертежа, затем оси профиля -> мировые.
            AcGeMatrix3d frame;
            frame.setCoordSystem(anchor, uAxis, vAxis, uAxis.crossProduct(vAxis));
            return frame * AcGeMatrix3d::scaling(1.0 / unitsToMm);
        }

        AcGeMatrix3d ProfilePlacement::worldToProfile() const
        {
            return profileToWorld().inverse();
        }

        // --- Вставка и чтение -------------------------------------------------------

        Acad::ErrorStatus insertProfile(const profile::Profile& p, const ProfilePlacement& placement,
            const ContourLink* link, AcDbObjectIdArray& ids, AcDbDatabase* db)
        {
            if (db == nullptr)
                db = acdbHostApplicationServices()->workingDatabase();

            // Базовая точка профиля — в начало его осей, тогда она ляжет в placement.anchor.
            profile::Profile local = p;
            profile::geometry::moveAnchorToOrigin(local);

            ContourLink actual;
            if (link != nullptr)
            {
                actual = *link;
                actual.placement = placement;
            }

            const AcGeMatrix3d toWorld = placement.profileToWorld();
            for (const profile::Contour& c : local.contours)
            {
                std::unique_ptr<AcDbPolyline> pl = profile::geometry::makePolyline(c);
                pl->setDatabaseDefaults(db);
                Acad::ErrorStatus es = pl->transformBy(toWorld);
                if (es != Acad::eOk)
                    return es;

                AcDbObjectId id;
                es = appendToModelSpace(pl.get(), id, db);
                if (es != Acad::eOk)
                    return es;
                AcDbPolyline* inDb = pl.release();   // теперь им владеет чертёж
                if (link != nullptr)
                    es = storeContourLink(inDb, actual);
                inDb->close();
                ids.append(id);
                if (es != Acad::eOk)
                    return es;
            }
            return Acad::eOk;
        }

        bool entityToContour(const AcDbEntity* entity, const AcGeMatrix3d& worldToProfile,
            profile::Contour& out, std::wstring& error)
        {
            if (entity == nullptr)
            {
                error = L"Объект не задан.";
                return false;
            }

            // Копия объекта в осях профиля и в миллиметрах: пересчёт делает nanoCAD.
            AcDbEntity* copy = nullptr;
            const Acad::ErrorStatus es = entity->getTransformedCopy(worldToProfile, copy);
            if (es != Acad::eOk || copy == nullptr)
            {
                error = L"Не удалось перевести объект в оси профиля (" + errorText(es) + L").";
                return false;
            }
            std::unique_ptr<AcDbEntity> holder(copy);

            if (const AcDbPolyline* pl = AcDbPolyline::cast(copy))
                return profile::geometry::contourFromPolyline(*pl, out, error);

            if (const AcDbCircle* circle = AcDbCircle::cast(copy))
            {
                AcGeVector3d normal = circle->normal();
                normal.normalize();
                if (std::fabs(std::fabs(normal.z) - 1.0) > 1.0e-6)
                {
                    error = L"Окружность не лежит в плоскости профиля (плоскость XY текущей ПСК).";
                    return false;
                }
                // Окружность — две полуокружности (bulge 1), как её хранила бы LWPOLYLINE.
                const AcGePoint3d c = circle->center();
                const double r = circle->radius();
                out.vertices.clear();
                out.vertices.push_back(profile::Vertex(c.x, c.y - r, 1.0));
                out.vertices.push_back(profile::Vertex(c.x, c.y + r, 1.0));
                return true;
            }

            error = L"Поддерживаются замкнутая полилиния (LWPOLYLINE) и окружность.";
            return false;
        }

        bool readContours(const AcDbObjectIdArray& ids, const ProfilePlacement& placement,
            std::vector<profile::Contour>& out, std::wstring& error)
        {
            struct Item
            {
                profile::Contour contour;
                double area = 0.0;
            };
            std::vector<Item> items;

            const AcGeMatrix3d toProfile = placement.worldToProfile();
            for (int i = 0; i < ids.length(); ++i)
            {
                const std::wstring prefix = ids.length() > 1 ? L"Контур " + std::to_wstring(i + 1) + L": " : L"";
                AcDbEntity* entity = nullptr;
                const Acad::ErrorStatus es = acdbOpenObject(entity, ids[i], AcDb::kForRead);
                if (es != Acad::eOk)
                {
                    error = prefix + L"объект не открывается (" + errorText(es) + L").";
                    return false;
                }
                Item item;
                std::wstring why;
                const bool converted = entityToContour(entity, toProfile, item.contour, why);
                entity->close();
                if (!converted)
                {
                    error = prefix + why;
                    return false;
                }
                std::unique_ptr<AcDbRegion> region = profile::geometry::makeContourRegion(item.contour, why);
                if (!region || region->getArea(item.area) != Acad::eOk)
                {
                    error = prefix + (why.empty() ? L"nanoCAD не построил по нему область." : why);
                    return false;
                }
                items.push_back(item);
            }
            if (items.empty())
            {
                error = L"Не выбрано ни одного контура.";
                return false;
            }

            std::stable_sort(items.begin(), items.end(),
                [](const Item& a, const Item& b) { return a.area > b.area; });
            out.clear();
            for (size_t i = 0; i < items.size(); ++i)
            {
                items[i].contour.role = i == 0 ? profile::ContourRole::Outer : profile::ContourRole::Hole;
                out.push_back(items[i].contour);
            }
            return true;
        }

    } // namespace cad
} // namespace vkr
