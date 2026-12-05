#include "pch.h"

#include "VKR_NRX.h"

#include <QApplication>

#include "Dialogs/GemSizeCatalog.h"
#include "Dialogs/GemstoneSelectorDialogQt.h"
#include "Dialogs/RingSelectorDialogQt.h"
#include "Gems/CCustomGemstone.h"
#include "Gems/CPrincessGemstone.h"
#include "Ring/CRingEntity.h"
#include "Gems/CPearGemstone.h"
#include "Gems/CEmeraldGemstone.h"
#include "Gems/CMarquiseGemstone.h"
#include "ProfileLibruary/RingProfileLibrary.h"
#include "Dialogs/AddRingProfileDialog.h"
#include "ChangeGemAttachParamsDialog.h"

static QApplication* g_pQApp = nullptr;
std::unique_ptr<RingProfileLibrary> lib;


static void addToModelSpaceNc(NcDbObjectId& objId, NcDbEntity* pEnt)
{
    NcDbBlockTable* pBT = nullptr;
    ncdbHostApplicationServices()->workingDatabase()->getBlockTable(pBT, NcDb::kForRead);

    NcDbBlockTableRecord* pMS = nullptr;
    pBT->getAt(NCDB_MODEL_SPACE, pMS, NcDb::kForWrite);
    pBT->close();

    pMS->appendNcDbEntity(objId, pEnt);
    pMS->close();
}

static bool promptEntityId(const wchar_t* prompt, AcDbObjectId& objectId)
{
    ads_name entName;
    ads_point pickPoint;
    if (acedEntSel(prompt, entName, pickPoint) != RTNORM)
        return false;
    return acdbGetObjectId(objectId, entName) == Acad::eOk;
}

static const wchar_t* profileNameRu(RingProfileType profileType) 
{
    QString result = QString::fromWCharArray(L"Нет библиотеки");

    if (lib) {
        result = lib->GetName(int(profileType));
    }

    static std::wstring cachedStr;
    cachedStr = result.toStdWString();

    return cachedStr.c_str();
}

static const wchar_t* settingNameRu(SettingType settingType)
{
    switch (settingType)
    {
    case kSettingProng:
        return L"Крапановая";
    case kSettingBezel:
        return L"Глухая";
    case kSettingNone:
    default:
        return L"Без закрепки";
    }
}

static const wchar_t* ringColorNameRu(const QColor& color)
{
    if (color == QColor(212, 175, 55))
        return L"Золотой";
    if (color == QColor(192, 192, 192))
        return L"Серебристый";
    if (color == QColor(183, 110, 121))
        return L"Розовое золото";
    if (color == QColor(224, 224, 229))
        return L"Белое золото";
    if (color == QColor(180, 50, 50))
        return L"Красный";
    if (color == QColor(65, 150, 95))
        return L"Зелёный";
    if (color == QColor(60, 90, 170))
        return L"Синий";
    return L"Пользовательский RGB";
}

static CJewelryGemstone* createGemstoneByType(
    const QString& gemType,
    const AcGePoint3d& center,
    double length,
    double width,
    double height);

//static void orientAndPlaceGemstone(CJewelryGemstone* pGemstone, const AcGePoint3d& seatCenter, double angleDeg, double gemHeight)
//{
//    if (!pGemstone) return;
//
//    // 1. Получаем центр камня
//    AcGePoint3d currentCenter = pGemstone->center();
//
//    AcGeMatrix3d baseRot;
//    baseRot.setToRotation(-M_PI / 2.0, AcGeVector3d::kXAxis, currentCenter); // <--- ПОДБЕРИ ЗНАК
//    pGemstone->transformBy(baseRot);
//
//    // 3. Поворачиваем на угол кольца (вокруг Y)
//    AcGePoint3d ringCenter(0, 0, 0); // Или m_ring->center(), если он доступен
//    AcGeMatrix3d angleRot;
//    angleRot.setToRotation(angleDeg * M_PI / 180.0, AcGeVector3d::kYAxis, ringCenter);
//    pGemstone->transformBy(angleRot);
//
//    // 4. Перемещаем в нужную точку
//    AcGePoint3d newCenter = pGemstone->center();
//    pGemstone->transformBy(AcGeMatrix3d::translation(seatCenter - newCenter));
//}

static CJewelryGemstone* createGemstoneByType(
    const QString& gemType,
    const AcGePoint3d& center,
    double length,
    double width,
    double height)
{
    CJewelryGemstone* pGemstone = nullptr;
    if (gemType == "emerald")
        pGemstone = new CEmeraldGemstone(center, length, width, height);
    else if (gemType == "princess")
        pGemstone = new CPrincessGemstone(center, length);
    else if (gemType == "pear")
        pGemstone = new CPearGemstone(center, length, width, height);
    else if (gemType == "marquise")
        pGemstone = new CMarquiseGemstone(center, length, width, height);
    else if (gemType == "custom")
        pGemstone = new CCustomGemstone(center, length);
    else
        return nullptr;

    pGemstone->setDimensions(length, width, height);
    pGemstone->setColor(pGemstone->defaultColor());
    return pGemstone;
}

static void applyRingDialogColor(CRingEntity* pRing, const RingSelectorDialogQt& dialog)
{
    if (pRing == nullptr)
        return;

    NcCmColor ringColor;
    const QColor qRingColor = dialog.selectedColor();
    ringColor.setRGB(qRingColor.red(), qRingColor.green(), qRingColor.blue());
    pRing->setColor(ringColor);
}

static void updateRingStoneData(
    CRingEntity* pRing,
    const RingSelectorDialogQt& dialog,
    const CJewelryGemstone* pStone,
    const AcDbObjectId& stoneId, 
    double angleDeg)
{
    if (pRing == nullptr || pStone == nullptr)
        return;
    for (int i = 0; i < pRing->gems.size(); ++i)
    {
        pRing->setStoneSeatRadius(dialog.recommendedSeatRadius(i),i);
        pRing->setStoneDimensions(dialog.gemLength(i), dialog.gemWidth(i), dialog.gemHeight(i),i);
        pRing->setStoneShapeType(pStone->outlineShape(),i);

        //pRing->setStoneByAngle(angleDeg,i);

        //pRing->setLinkedStoneId(stoneId,i);
    }
   
}

static void printGemstoneSummary(
    const wchar_t* title,
    const QString& gemType,
    CJewelryGemstone* pGemstone,
    double length,
    double width,
    double height)
{
    const std::wstring cutName = GemSizeCatalog::gemDisplayName(gemType).toStdWString();
    acutPrintf(L"\n%s", title);
    acutPrintf(L"\n  Огранка: %s", cutName.c_str());
    if (gemType == "custom")
        acutPrintf(L"\n  Диаметр: %.2f мм", length);
    else if (gemType == "princess")
        acutPrintf(L"\n  Сторона квадрата: %.2f мм", length);
    else
        acutPrintf(L"\n  Размеры: %.2f x %.2f x %.2f мм", length, width, height);
    acutPrintf(L"\n  Высота/глубина: %.2f мм", height);

    if (pGemstone != nullptr)
    {
        acutPrintf(L"\n  Вес: %.3f карат", pGemstone->caratWeight());
        acutPrintf(L"\n  Объем: %.3f мм^3", pGemstone->volume());
        acutPrintf(L"\n  Количество граней: %d", pGemstone->facetCount());
    }
}

static void printRingSummary(
    const wchar_t* title,
    const RingSelectorDialogQt& dialog,
    CJewelryGemstone* pGemstone)
{
    //const CRingEntity::RingProfileType profileType =
    //    static_cast<CRingEntity::RingProfileType>(dialog.profileType());
    //const bool hasStone = profileType != CRingEntity::kProfileConcave && dialog.hasStone();
    //const CRingEntity::SettingType settingType = hasStone
    //    ? static_cast<CRingEntity::SettingType>(dialog.settingType())
    //    : CRingEntity::kSettingNone;
    //const QColor color = dialog.selectedColor();
    //acutPrintf(L"\n========================================");
    //acutPrintf(L"\n%s", title);
    //acutPrintf(L"\n----------------------------------------");
    //acutPrintf(L"\nКольцо:");
    ////acutPrintf(L"\n  Профиль: %s", profileNameRu(profileType));//поменять ,чтоб, во-первых, данные брались из метода, 
    ////который берет данные из вектора и по ним запрашивает их у бд, во-вторых,
    ////чтоб можно было вывести названия не только одного профиля
    ////если профили некоторые повторяются, то повторно не выводить. метод будет возвращать массив строк, а тут они пусть выводятся
    //acutPrintf(L"\n  Размер кольца: %.1f мм", dialog.ringSize());
    //acutPrintf(L"\n  Внутренний радиус: %.2f мм", dialog.ringSize() * 0.5);
    //acutPrintf(L"\n  Ширина шинки: %.2f мм", dialog.bandWidth());
    //acutPrintf(L"\n  Высота профиля: %.2f мм", dialog.thickness());
    //acutPrintf(L"\n  Цвет металла: %s (RGB %d, %d, %d)",
    //    ringColorNameRu(color),
    //    color.red(),
    //    color.green(),
    //    color.blue());

    //acutPrintf(L"\nЗакрепка:");
    //acutPrintf(L"\n  Тип: %s", settingNameRu(settingType));
    //if (hasStone && settingType == CRingEntity::kSettingProng)
    //{
    //    acutPrintf(L"\n  Количество крапанов: %d", dialog.prongCount());
    //    acutPrintf(L"\n  Радиус/толщина крапана: %.2f мм", dialog.recommendedProngRadius());
    //    acutPrintf(L"\n  Высота крапана: %.2f мм", dialog.recommendedProngHeight());
    //    acutPrintf(L"\n  Радиус посадочного места: %.2f мм", dialog.recommendedSeatRadius());
    //}
    //else if (hasStone && settingType == CRingEntity::kSettingBezel)
    //{
    //    acutPrintf(L"\n  Высота борта: %.2f мм", dialog.recommendedBezelHeight());
    //    acutPrintf(L"\n  Толщина борта: %.2f мм", dialog.recommendedBezelThickness());
    //    acutPrintf(L"\n  Радиус посадочного места: %.2f мм", dialog.recommendedSeatRadius());
    //}
    //else
    //{
    //    acutPrintf(L"\n  Размеры закрепки не используются.");
    //}

    //if (hasStone)
    //{
    //    printGemstoneSummary(
    //        L"\nВставка:",
    //        dialog.gemType(),
    //        pGemstone,
    //        dialog.gemLength(),
    //        dialog.gemWidth(),
    //        dialog.gemHeight());
    //}
    //else
    //{
    //    acutPrintf(L"\nВставка: не используется.");
    //}
    //acutPrintf(L"\n========================================");
}

static std::wstring ensureStlExtension(const wchar_t* path)
{
    std::wstring result = path != nullptr ? path : L"";
    if (result.length() < 4 ||
        _wcsicmp(result.c_str() + result.length() - 4, L".stl") != 0)
    {
        result += L".stl";
    }
    return result;
}

static AcGeVector3d triangleNormal(
    const AcGePoint3d& a,
    const AcGePoint3d& b,
    const AcGePoint3d& c)
{
    AcGeVector3d normal = (b - a).crossProduct(c - a);
    if (normal.length() > 1.0e-9)
        normal.normalize();
    else
        normal = AcGeVector3d(0.0, 0.0, 1.0);
    return normal;
}

static int countStlTriangles(
    const AcGePoint3dArray& vertices,
    const AcArray<Adesk::Int32>& faceList)
{
    int triangleCount = 0;
    int pos = 0;
    while (pos < faceList.length())
    {
        const int count = faceList[pos++];
        if (count < 3 || pos + count > faceList.length())
            break;

        for (int i = 1; i < count - 1; ++i)
        {
            const int indexA = faceList[pos];
            const int indexB = faceList[pos + i];
            const int indexC = faceList[pos + i + 1];
            if (indexA >= 0 && indexA < vertices.length() &&
                indexB >= 0 && indexB < vertices.length() &&
                indexC >= 0 && indexC < vertices.length())
            {
                ++triangleCount;
            }
        }
        pos += count;
    }
    return triangleCount;
}

static bool writeBinaryStlTriangle(
    FILE* pFile,
    const AcGePoint3d& a,
    const AcGePoint3d& b,
    const AcGePoint3d& c)
{
    if (pFile == nullptr)
        return false;

    const AcGeVector3d n = triangleNormal(a, b, c);
    const float data[12] = {
        static_cast<float>(n.x), static_cast<float>(n.y), static_cast<float>(n.z),
        static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(a.z),
        static_cast<float>(b.x), static_cast<float>(b.y), static_cast<float>(b.z),
        static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)
    };
    const unsigned short attributeByteCount = 0;
    return fwrite(data, sizeof(float), 12, pFile) == 12 &&
        fwrite(&attributeByteCount, sizeof(attributeByteCount), 1, pFile) == 1;
}

static bool writeRingGeometryToStl(
    const std::wstring& filePath,
    const AcGePoint3dArray& vertices,
    const AcArray<Adesk::Int32>& faceList,
    int& triangleCount)
{
    triangleCount = 0;

    const int countedTriangles = countStlTriangles(vertices, faceList);
    if (countedTriangles <= 0)
        return false;

    FILE* pFile = nullptr;
    if (_wfopen_s(&pFile, filePath.c_str(), L"wb") != 0 || pFile == nullptr)
        return false;

    char header[80] = {};
    const char headerText[] = "VKR_NRX ring mesh - metal and setting only";
    memcpy(header, headerText, sizeof(headerText) - 1);
    const unsigned int stlTriangleCount = static_cast<unsigned int>(countedTriangles);
    fwrite(header, sizeof(header), 1, pFile);
    fwrite(&stlTriangleCount, sizeof(stlTriangleCount), 1, pFile);

    int pos = 0;
    while (pos < faceList.length())
    {
        const int count = faceList[pos++];
        if (count < 3 || pos + count > faceList.length())
            break;

        const int baseIndex = faceList[pos];
        for (int i = 1; i < count - 1; ++i)
        {
            const int indexA = baseIndex;
            const int indexB = faceList[pos + i];
            const int indexC = faceList[pos + i + 1];
            if (indexA >= 0 && indexA < vertices.length() &&
                indexB >= 0 && indexB < vertices.length() &&
                indexC >= 0 && indexC < vertices.length())
            {
                if (!writeBinaryStlTriangle(
                    pFile,
                    vertices[indexA],
                    vertices[indexB],
                    vertices[indexC]))
                {
                    fclose(pFile);
                    return false;
                }
                ++triangleCount;
            }
        }
        pos += count;
    }

    fclose(pFile);
    return triangleCount == countedTriangles;
}

void cmdCreateRing()
{
    if (!g_pQApp)
    {
        static int argc = 1;
        static char arg0[] = "nCad";
        static char* argv[] = { arg0, nullptr };
        g_pQApp = new QApplication(argc, argv);
    }
   
    RingSelectorDialogQt dialog(*lib);
 
    if (dialog.exec() != QDialog::Accepted)
    {
        acutPrintf(L"\nОперация отменена.");
        return;
    }

    ads_point centerPt;
    if (acedGetPoint(NULL, L"\nУкажите центр кольца: ", centerPt) != RTNORM)
    {
        acutPrintf(L"\nТочка вставки не выбрана.");
        return;
    }
  
    const double ringSize = dialog.ringSize();
    const double innerRadius = ringSize * 0.5;
    const double bandWidth = dialog.bandWidth();
    const double thickness = dialog.thickness();
    if (innerRadius <= 0.0 || bandWidth <= 0.0 || thickness <= 0.0)
    {
        acutPrintf(L"\nПараметры кольца должны быть больше нуля.");
        return;
    }

    CRingEntity* pRing = new CRingEntity(
        AcGePoint3d(centerPt[0], centerPt[1], centerPt[2]),
        innerRadius,
        bandWidth,
        thickness
    );
    pRing->setDatabaseDefaults();
    dialog.setRingEntity(*pRing);
    const RingProfileType profileType =
        static_cast<RingProfileType>(dialog.profileType());
  
    if (pRing->ProfOfRing.empty()) {
        RingProfileData firstprof = { 1,profileType,dialog.getAngleOfAddedProf() , bandWidth,thickness};
        pRing->ProfOfRing.push_back(firstprof);
    }
  
    NcCmColor ringColor;
    const QColor qRingColor = dialog.selectedColor();
    ringColor.setRGB(qRingColor.red(), qRingColor.green(), qRingColor.blue());
    pRing->setColor(ringColor);
    const AcGePoint3d ringCenter(centerPt[0], centerPt[1], centerPt[2]);

    NcDbObjectId objId;
    addToModelSpaceNc(objId, pRing);

    pRing->close();

    bool summaryPrinted = false;

    if (!summaryPrinted)
        printRingSummary(L"Кольцо создано успешно!", dialog, nullptr);
}

void cmdAttachStoneToRing()
{
    if (!g_pQApp)
    {
        int argc = 0;
        g_pQApp = new QApplication(argc, nullptr);
    }

    AcDbObjectId ringId;
    if (!promptEntityId(L"\nВыберите кольцо: ", ringId))
    {
        acutPrintf(L"\nКольцо не выбрано.");
        return;
    }

    CRingEntity* pRing = nullptr;
    if (acdbOpenObject(pRing, ringId, AcDb::kForWrite) != Acad::eOk || pRing == nullptr)
    {
        acutPrintf(L"\nНе удалось открыть кольцо.");
        return;
    }

    AcDbObjectId stoneId;
    if (!promptEntityId(L"\nВыберите камень: ", stoneId))
    {
        pRing->close();
        acutPrintf(L"\nКамень не выбран.");
        return;
    }

    CJewelryGemstone* pGemstone = nullptr;
    if (acdbOpenObject(pGemstone, stoneId, AcDb::kForWrite) != Acad::eOk || pGemstone == nullptr)
    {
        pRing->close();
        acutPrintf(L"\nНе удалось открыть камень.");
        return;
    }

    GemData newGem;
    newGem.stoneId = stoneId;
    newGem.angle = 0.0;
    newGem.attachtype = kSettingProng; 
    newGem.prongCount = 4;
    newGem.stoneSeatRadius = 1.0;

    double length = 0.0, width = 0.0, height = 0.0;
    pGemstone->getDimensions(length, width, height);
    newGem.stoneLength = length;
    newGem.stoneWidth = width;
    newGem.stoneHeight = height;

    newGem.stoneShapeType = pGemstone->outlineShape();

    ChangeGemAttachParamsDialog dialog;
    dialog.setRing(*pRing);
    dialog.setGemToAttach(newGem);

    if (dialog.exec() == QDialog::Accepted)
    {
        if (pRing->gems.empty()) return;

        int newGemIndex = pRing->gems.size() - 1;
        double finalAngle = pRing->gems[newGemIndex].angle;
        AcGePoint3d targetPos = pRing->getGemPosition(finalAngle);

        AcGeVector3d radial = targetPos - pRing->center();
        radial.normalize();

        // Ось Z = radial (наружу)
        AcGeVector3d zAxis = radial;
        // Ось X = перпендикуляр (например, глобальный Y, скрещенный с radial)
        AcGeVector3d xAxis = AcGeVector3d::kYAxis.crossProduct(zAxis).normalize();
        // Ось Y = Z x X
        AcGeVector3d yAxis = zAxis.crossProduct(xAxis);

        // 2. Строим матрицу, которая ставит камень в точку targetPos с нужными осями
        AcGeMatrix3d orientMat;
        orientMat.setCoordSystem(targetPos, xAxis, yAxis, zAxis);

        AcGeVector3d shiftToOrigin(
            -pGemstone->center().x,
            -pGemstone->center().y,
            -pGemstone->center().z
        );
        pGemstone->transformBy(AcGeMatrix3d::translation(shiftToOrigin)); 
        pGemstone->transformBy(orientMat); 

        pRing->gems[newGemIndex].stoneCenter = targetPos;
    }

    pRing->recordGraphicsModified();
    pGemstone->close();
    pRing->close();
}

void cmdEditGemstone()
{
    if (!g_pQApp)
    {
        int argc = 0;
        g_pQApp = new QApplication(argc, nullptr);
    }

    AcDbObjectId stoneId;
    if (!promptEntityId(L"\nВыберите камень для редактирования: ", stoneId))
    {
        acutPrintf(L"\nКамень не выбран.");
        return;
    }

    CJewelryGemstone* pGemstone = nullptr;
    if (acdbOpenObject(pGemstone, stoneId, AcDb::kForWrite) != Acad::eOk || pGemstone == nullptr)
    {
        acutPrintf(L"\nВыбранный объект не является камнем.");
        return;
    }

    const QString gemType = QString::fromWCharArray(pGemstone->typeId());
    double length = 0.0;
    double width = 0.0;
    double height = 0.0;
    pGemstone->getDimensions(length, width, height);

    GemstoneSelectorDialogQt dialog;
    dialog.setWindowTitle(QString::fromWCharArray(L"Редактирование камня"));
    dialog.setGemType(gemType);
    dialog.setGemDimensions(length, width, height);
    dialog.setQuantity(1);
    dialog.setQuantityEnabled(false);
    dialog.setGemTypeEnabled(false);

    if (dialog.exec() != QDialog::Accepted)
    {
        pGemstone->close();
        acutPrintf(L"\nРедактирование камня отменено.");
        return;
    }

    pGemstone->setDimensions(dialog.getLength(), dialog.getWidth(), dialog.getHeight());
    pGemstone->setColor(pGemstone->defaultColor());
    printGemstoneSummary(
        L"\nКамень обновлен:",
        gemType,
        pGemstone,
        dialog.getLength(),
        dialog.getWidth(),
        dialog.getHeight());
    pGemstone->close();
}

void cmdEditRing()
{
    if (!g_pQApp)
    {
        int argc = 0;
        g_pQApp = new QApplication(argc, nullptr);
    }

    AcDbObjectId ringId;
    if (!promptEntityId(L"\nВыберите кольцо для редактирования: ", ringId))
    {
        acutPrintf(L"\nКольцо не выбрано.");
        return;
    }

    CRingEntity* pRing = nullptr;
    if (acdbOpenObject(pRing, ringId, AcDb::kForWrite) != Acad::eOk || pRing == nullptr)
    {
        acutPrintf(L"\nВыбранный объект не является кольцом.");
        return;
    }

    RingProfileLibrary lib;
    RingSelectorDialogQt dialog(lib);
    dialog.setWindowTitle(QString::fromWCharArray(L"Редактирование кольца"));
    dialog.setRingSize(pRing->innerRadius() * 2.0);
    dialog.edit = true;
    dialog.setRingEntity(*pRing);
    //dialog.btnEditProfiles->setEnabled(true);

    if (dialog.exec() != QDialog::Accepted)
    {
        pRing->close();
        acutPrintf(L"\nРедактирование кольца отменено.");
        return;
    }

    pRing->setInnerRadius(dialog.ringSize() * 0.5);
  
    applyRingDialogColor(pRing, dialog);

    pRing->recordGraphicsModified();
    bool summaryPrinted = false;
 
    if (!summaryPrinted)
        printRingSummary(L"Кольцо обновлено!", dialog, nullptr);

    pRing->close();
}

void cmdExportRingStl()
{
    AcDbObjectId ringId;
    if (!promptEntityId(L"\nВыберите кольцо для экспорта STL: ", ringId))
    {
        acutPrintf(L"\nКольцо не выбрано.");
        return;
    }

    CRingEntity* pRing = nullptr;
    if (acdbOpenObject(pRing, ringId, AcDb::kForRead) != Acad::eOk || pRing == nullptr)
    {
        acutPrintf(L"\nВыбранный объект не является кольцом.");
        return;
    }

    wchar_t pathBuffer[1024] = {};
    if (acedGetString(Adesk::kTrue, L"\nУкажите путь STL-файла: ", pathBuffer) != RTNORM)
    {
        pRing->close();
        acutPrintf(L"\nЭкспорт STL отменен.");
        return;
    }

    const std::wstring filePath = ensureStlExtension(pathBuffer);
    AcGePoint3dArray vertices;
    AcArray<Adesk::Int32> faceList;
    
        pRing->buildRingGeometry(vertices, faceList);
   
 
    int triangleCount = 0;
    const bool ok = writeRingGeometryToStl(filePath, vertices, faceList, triangleCount);
    pRing->close();

    if (!ok)
    {
        acutPrintf(L"\nНе удалось записать STL-файл.");
        return;
    }

    acutPrintf(L"\n========================================");
    acutPrintf(L"\nSTL экспорт выполнен.");
    acutPrintf(L"\n----------------------------------------");
    acutPrintf(L"\nФайл: %s", filePath.c_str());
    acutPrintf(L"\nЭкспортирована геометрия кольца и закрепки.");
    acutPrintf(L"\nКамни не экспортировались: они используются как визуальные вставки и параметры посадки.");
    acutPrintf(L"\nКоличество треугольников: %d", triangleCount);
    acutPrintf(L"\n========================================");
}

void initCustomClasses()
{
    CJewelryGemstone::rxInit();
    CCustomGemstone::rxInit();
    CPrincessGemstone::rxInit();
    CPearGemstone::rxInit();
    CEmeraldGemstone::rxInit();
    CMarquiseGemstone::rxInit();
    CRingEntity::rxInit();
    acrxBuildClassHierarchy();

    acutPrintf(L"\n Класс CCustomGemstone зарегистрирован");
    acutPrintf(L"\n Базовый класс: CJewelryGemstone (абстрактный)");
    acutPrintf(L"\n Базовый класс: AcDbEntity");
    acutPrintf(L"\n Класс CPearGemstone зарегистрирован");
}

void uninitCustomClasses()
{
    deleteAcRxClass(CCustomGemstone::desc());  
    deleteAcRxClass(CPrincessGemstone::desc());
    deleteAcRxClass(CPearGemstone::desc());
    deleteAcRxClass(CEmeraldGemstone::desc());
    deleteAcRxClass(CMarquiseGemstone::desc());
    deleteAcRxClass(CJewelryGemstone::desc());
    deleteAcRxClass(CRingEntity::desc());
    acutPrintf(L"\n Класс CCustomGemstone удален");
}

void cmdInsertGemstone()
{
    if (!g_pQApp)
    {
        int argc = 0;
        g_pQApp = new QApplication(argc, nullptr);
    }

    GemstoneSelectorDialogQt dialog;
    if (dialog.exec() == QDialog::Accepted)
    {
        QString gemType = dialog.getGemType();
        int quantity = dialog.getQuantity();
        double length = dialog.getLength();
        double width = dialog.getWidth();
        double height = dialog.getHeight();
        wchar_t typeBuf[512];
        memset(typeBuf, 0, sizeof(typeBuf));
        int len = gemType.toWCharArray(typeBuf);
        typeBuf[len] = 0;

        for (int i = 0; i < quantity; i++)
        {
            ads_point pt;
            wchar_t prompt[256];
            swprintf(prompt, 256, L"\nУкажите точку вставки камня %d из %d: ", i + 1, quantity);

            if (acedGetPoint(NULL, prompt, pt) != RTNORM)
            {
                acutPrintf(L"\n✗ Отменено пользователем\n");
                break; 
            }

            AcGePoint3d center(pt[0], pt[1], pt[2]);
            CJewelryGemstone* pGemstone = createGemstoneByType(gemType, center, length, width, height);

            if (pGemstone)
            {
                double weight = pGemstone->caratWeight();
                double volume = pGemstone->volume();
                int facets = pGemstone->facetCount();
                pGemstone->setDatabaseDefaults();
                NcDbObjectId objId;
                addToModelSpaceNc(objId, pGemstone);
                acutPrintf(L"\n----------------------------------------");
                acutPrintf(L"\n✓ Камень %d создан успешно", i + 1);
                acutPrintf(L"\n  Тип: %s", typeBuf);
                acutPrintf(L"\n  Вес: %.3f карат", weight);
                acutPrintf(L"\n  Объем: %.3f мм³", volume);
                acutPrintf(L"\n  Количество граней: %d", facets);
                acutPrintf(L"\n----------------------------------------");
                pGemstone->close();
            }
        }

        acutPrintf(L"\nСоздание завершено!\n");
    }
    else
    {
        acutPrintf(L"\nОтменено пользователем.\n");
    }
}

void cmdAddExtraProfile()
{
    if (!g_pQApp)
    {
        static int argc = 1;
        static char arg0[] = "ncad";
        static char* argv[] = { arg0, nullptr };
        g_pQApp = new QApplication(argc, argv);
    }

    AddRingProfileDialog dlg;
    SetWindowLongPtr((HWND)dlg.winId(), GWLP_HWNDPARENT, (LONG_PTR)adsw_acadMainWnd());
    dlg.setRingProfileLibruary(*lib);

    RingProfileData newprof;
   
    int res = dlg.exec();
    AcDbObjectId rId = dlg.GetRingId();
    int selected = dlg.selectedProfileType();
    double angle = dlg.getAngleOnCircle();
    if (res==AddRingProfileDialog::kCreateRing)
    {
        cmdCreateRing();
		return;
  
    }

    else if (res == AddRingProfileDialog::kResultSelectRing)
    {
        CRingEntity* ring = nullptr;
        if (acdbOpenObject(ring, rId, NcDb::kForWrite) != Acad::eOk)
        {
            acutPrintf(L"\nНе удалось открыть кольцо для записи.");
            return;
        }
        bool isTooClose = false;
        for (const auto& prof : ring->ProfOfRing) {
            double diff = std::abs(angle - prof.angle);
            if (diff > 180.0) diff = 360.0 - diff; 
            if (diff < 5.0) { 
                isTooClose = true;
                break;
            }
        }

        if (isTooClose) {
            acutPrintf(L"\nОшибка: на этом угле уже есть профиль или он слишком близко!");
            ring->close();
            return;
        }

        ring->AddExtraProfile(selected, angle, 2.8, 2.2);
        ring->close();
    }
}

void cmdMoveGemOnRing()
{
    if (!g_pQApp)
    {
        int argc = 0;
        g_pQApp = new QApplication(argc, nullptr);
    }

    AcDbObjectId ringId;
    if (!promptEntityId(L"\nВыберите кольцо для редактирования камней: ", ringId))
    {
        acutPrintf(L"\nКольцо не выбрано.");
        return;
    }

    CRingEntity* pRing = nullptr;
    if (acdbOpenObject(pRing, ringId, AcDb::kForWrite) != Acad::eOk || pRing == nullptr)
    {
        acutPrintf(L"\nНе удалось открыть кольцо.");
        return;
    }

    if (pRing->gems.empty())
    {
        acutPrintf(L"\nУ этого кольца нет камней для редактирования.");
        pRing->close();
        return;
    }

    // 3. Открываем диалог и передаем ему ВЕСЬ МАССИВ
    ChangeGemAttachParamsDialog dialog;
    dialog.setGemArray(pRing->gems);

    if (dialog.exec() == QDialog::Accepted)
    {
        // 5. Обязательно пересчитываем позиции камней и перерисовываем
        // (если у тебя есть метод updateAllStones)
        // pRing->updateAllStones(); 
        pRing->recordGraphicsModified();
    }

    pRing->close();
}

extern "C" __declspec(dllexport) AcRx::AppRetCode
ncrxEntryPoint(AcRx::AppMsgCode msg, void* appId)
{
    switch (msg)
    {
    case AcRx::kInitAppMsg:
    {
        acrxDynamicLinker->unlockApplication(appId);
        acrxDynamicLinker->registerAppMDIAware(appId);

        initCustomClasses();
        lib = std::make_unique<RingProfileLibrary>();

        acedRegCmds->addCommand(
            L"VKR_GEMSTONE",
            L"GLOBAL_GEM",
            L"GEM",
            ACRX_CMD_MODAL,
            cmdInsertGemstone
        );

        acedRegCmds->addCommand(
            L"VKR_JEWELRY_COMMANDS",
            L"RING",
            L"RING",
            ACRX_CMD_MODAL,
            cmdCreateRing
        );

        acedRegCmds->addCommand(
            L"VKR_JEWELRY_COMMANDS",
            L"ATTACHSTONE",
            L"ATTACHSTONE",
            ACRX_CMD_MODAL,
            cmdAttachStoneToRing
        );

        acedRegCmds->addCommand(
            L"VKR_GEMSTONE",
            L"EDITGEM",
            L"EDITGEM",
            ACRX_CMD_MODAL,
            cmdEditGemstone
        );

        acedRegCmds->addCommand(
            L"VKR_JEWELRY_COMMANDS",
            L"EDITRING",
            L"EDITRING",
            ACRX_CMD_MODAL,
            cmdEditRing
        );

        acedRegCmds->addCommand(
            L"VKR_JEWELRY_COMMANDS",
            L"EXPORTSTL",
            L"EXPORTSTL",
            ACRX_CMD_MODAL,
            cmdExportRingStl
        );

        acedRegCmds->addCommand(
            L"VKR_JEWELRY_COMMANDS",
            L"RINGPROFILE",
            L"RINGPROFILE",
            ACRX_CMD_MODAL,
            cmdAddExtraProfile
        );

        acedRegCmds->addCommand(
            L"VKR_GEMSTONE",
            L"MOVEGEM",
            L"MOVEGEM",
            ACRX_CMD_MODAL,
            cmdMoveGemOnRing
        );

        acutPrintf(L"\nVKR NRX Application v4.0 загружено");
        acutPrintf(L"\nДоступные команды:");
        acutPrintf(L"\n  GEM / RING / ATTACHSTONE / EDITGEM / EDITRING / EXPORTSTL / RINGPROFILE / MOVEGEM ");

        break;
    }

    case AcRx::kUnloadAppMsg:
    {
        acedRegCmds->removeGroup(L"VKR_GEMSTONE");
        acedRegCmds->removeGroup(L"VKR_JEWELRY_COMMANDS");

        uninitCustomClasses();

        if (g_pQApp)
        {
            delete g_pQApp;
            g_pQApp = nullptr;
        }

        acutPrintf(L"\nVKR NRX Application v4.0 выгружено\n");
        break;
    }

    default:
        break;
    }

    return AcRx::kRetOK;
}

