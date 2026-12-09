#pragma once

// Вспомогательные функции слоя nanoCAD: ПСК, единицы чертежа, папка библиотеки,
// добавление в пространство модели, вывод отчёта проверок в командную строку.

#include "arxHeaders.h"

#include "Profiles/ProfileLibrary.h"
#include "Profiles/ProfileValidator.h"
#include "Ring/RingDefinition.h"

#include <memory>
#include <string>

namespace vkr {
	namespace cad {

		// Папка, где лежит VKR_NRX.nrx.
		std::wstring moduleDirectory();

		// Папка библиотеки профилей: переменная среды VKR_PROFILE_LIBRARY,
		// иначе <папка плагина>\ProfileLibrary.
		std::wstring profileLibraryFolder();

		// Библиотека: «Мои» (папка рядом с плагином) важнее встроенных шаблонов.
		std::shared_ptr<profile::ProfileLibrary> openProfileLibrary();

		// Матрица текущей ПСК: переводит координаты ПСК в мировые.
		AcGeMatrix3d currentUcs();

		AcGePoint3d toPoint(const ring::Vec3& v);
		AcGeVector3d toVector(const ring::Vec3& v);
		ring::Vec3 toVec3(const AcGePoint3d& p);
		ring::Vec3 toVec3(const AcGeVector3d& v);

		// Сколько миллиметров в одной единице чертежа (acdbGetUnitsConversion по INSUNITS).
		// known = false, если единицы не заданы: тогда считаем, что чертёж в миллиметрах.
		double drawingUnitsToMm(AcDbDatabase* db, bool* known = nullptr);

		// Добавляет объект в пространство модели (по умолчанию — текущего чертежа).
		// Объект остаётся открытым на запись.
		Acad::ErrorStatus appendToModelSpace(AcDbEntity* entity, AcDbObjectId& id, AcDbDatabase* db = nullptr);

		std::wstring errorText(Acad::ErrorStatus es);

		void printReport(const profile::ValidationReport& report);

	} // namespace cad
} // namespace vkr
