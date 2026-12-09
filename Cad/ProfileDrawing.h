#pragma once

// Профиль <-> чертёж. Контуры профиля вставляются в чертёж обычными полилиниями
// и читаются обратно; плоскость, базовую точку и единицы чертежа пересчитывает
// nanoCAD (AcGeMatrix3d, AcDbEntity::transformBy / getTransformedCopy).
//
// У вставленного для правки контура в XData лежит связь с записью библиотеки
// (ContourLink, см. Cad/DrawingStorage): id, открытая редакция, базовая точка
// и оси профиля. Точка и оси хранятся как мировые (коды 1011 / 1013), поэтому
// nanoCAD сам двигает их вместе с контуром при MOVE / ROTATE / MIRROR / COPY.

#include "arxHeaders.h"

#include "Profiles/ProfileModel.h"

#include <string>
#include <vector>

namespace vkr {
    namespace cad {

        // Где профиль лежит в чертеже.
        struct ProfilePlacement
        {
            AcGePoint3d anchor;          // базовая точка профиля, мировые координаты
            AcGeVector3d uAxis;          // ось U профиля (X) в мире
            AcGeVector3d vAxis;          // ось V профиля (Y) в мире
            double unitsToMm = 1.0;      // мм в одной единице чертежа

            ProfilePlacement();

            // Плоскость XY ПСК, базовая точка — в мировой точке anchorWcs.
            static ProfilePlacement inUcs(const AcGeMatrix3d& ucs, const AcGePoint3d& anchorWcs, double unitsToMm);

            // Оси профиля (мм) -> мир (единицы чертежа) и обратно.
            AcGeMatrix3d profileToWorld() const;
            AcGeMatrix3d worldToProfile() const;

            // Приводит оси к ортонормированным. false — оси вырождены.
            bool normalize();
        };

        // Связь контура в чертеже с записью библиотеки.
        struct ContourLink
        {
            enum class Mode
            {
                Edit,   // открыт для правки: PROFILESAVE сохраняет новую редакцию той же записи
                Copy    // вставлен как заготовка: PROFILESAVE сохраняет новый профиль
            };

            Mode mode = Mode::Edit;
            std::string profileId;
            int baseRevision = 0;        // редакция, которую открыли
            std::string baseHash;        // её хеш геометрии
            ProfilePlacement placement;
        };

        // Вставляет контуры профиля полилиниями в пространство модели. Базовая точка профиля
        // ложится в placement.anchor. Если link задан, он записывается в XData каждой полилинии
        // (его placement заменяется на фактический). ids — созданные объекты (закрыты).
        Acad::ErrorStatus insertProfile(const profile::Profile& p, const ProfilePlacement& placement,
            const ContourLink* link, AcDbObjectIdArray& ids, AcDbDatabase* db = nullptr);

        // Объект чертежа -> контур в осях профиля (LWPOLYLINE или CIRCLE).
        // worldToProfile — ProfilePlacement::worldToProfile(): плоскость и единицы.
        bool entityToContour(const AcDbEntity* entity, const AcGeMatrix3d& worldToProfile,
            profile::Contour& out, std::wstring& error);

        // Выбранные объекты -> контуры профиля в осях placement. Самый большой по площади
        // (площадь считает AcDbRegion) — внешний контур, он первый; остальные — отверстия.
        bool readContours(const AcDbObjectIdArray& ids, const ProfilePlacement& placement,
            std::vector<profile::Contour>& out, std::wstring& error);

    } // namespace cad
} // namespace vkr
