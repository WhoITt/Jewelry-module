#pragma once

// Хранение данных плагина в чертеже:
//   - описание кольца — JSON в XRecord словаря расширения тела, ключ VKR_RING;
//   - текущее положение кольца — XData тела (приложение VKR_NRX): мировая точка
//     и мировые направления. nanoCAD сам пересчитывает их при MOVE / ROTATE /
//     COPY / MIRROR, поэтому описание не расходится с телом;
//   - копии использованных профилей — NOD/VKR_PROFILES, ключ <id>_r<редакция>
//     (если под ним уже другая геометрия — <id>_r<редакция>_<начало хеша>).
//     Благодаря копиям чертёж открывается и перестраивается без библиотеки,
//     а кольца, построенные по старой редакции, находят именно её;
//   - связь контура профиля с записью библиотеки — XData полилинии (приложение
//     VKR_NRX, маркер profile-contour): id, открытая редакция и её хеш, базовая
//     точка (1011), оси профиля (1013) и масштаб единиц (1040).

#include "arxHeaders.h"

#include "Cad/ProfileDrawing.h"
#include "Profiles/ProfileModel.h"
#include "Profiles/ProfileResolver.h"
#include "Ring/RingDefinition.h"

#include <QByteArray>
#include <string>
#include <vector>

namespace vkr {
    namespace cad {

        // Записывает (или заменяет) JSON в XRecord словаря. dict открыт на запись.
        Acad::ErrorStatus writeJsonRecord(AcDbDictionary* dict, const wchar_t* key, const QByteArray& json);
        bool readJsonRecord(const AcDbDictionary* dict, const wchar_t* key, QByteArray& json);

        // entity — в базе и открыт на запись. Пишет и JSON описания, и XData с положением.
        Acad::ErrorStatus storeRingDefinition(AcDbEntity* entity, const ring::RingDefinition& ring,
            const std::vector<std::string>& componentIds);

        // Читает описание; положение (frame) берётся из XData, если она есть.
        bool readRingDefinition(const AcDbObjectId& entityId, ring::RingDefinition& out, std::wstring* error = nullptr);

        Acad::ErrorStatus storeRingFrame(AcDbEntity* entity, const ring::RingFrame& frame,
            const std::vector<std::string>& componentIds);
        bool readRingFrame(const AcDbEntity* entity, ring::RingFrame& out);

        Acad::ErrorStatus embedProfile(AcDbDatabase* db, const profile::Profile& p);
        // Копия по ссылке: сначала та, у которой совпал хеш, иначе — та же редакция.
        bool readEmbeddedProfile(AcDbDatabase* db, const profile::ProfileRef& ref, profile::Profile& out);

        // Связь контура с записью библиотеки. entity открыт на запись.
        Acad::ErrorStatus storeContourLink(AcDbEntity* entity, const ContourLink& link);
        bool readContourLink(const AcDbEntity* entity, ContourLink& out);

        // Источник профилей для поиска по ссылке: копии, встроенные в чертёж.
        class DrawingProfileSource : public profile::IProfileSource
        {
        public:
            explicit DrawingProfileSource(AcDbDatabase* db);
            bool find(const profile::ProfileRef& ref, profile::Profile& out, std::wstring& where) const override;

        private:
            AcDbDatabase* m_db;
        };

    } // namespace cad
} // namespace vkr
