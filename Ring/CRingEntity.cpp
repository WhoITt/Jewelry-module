#include "pch.h"
#include "CRingEntity.h"
#include "../Gems/CJewelryGemstone.h"
#include <algorithm>
#include <cmath>
#include "../ProfileLibruary/RingProfileLibrary.h"

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

Adesk::UInt32 CRingEntity::kCurrentVersionNumber = 4;

ACRX_DXF_DEFINE_MEMBERS(
    CRingEntity,
    AcDbEntity,
    AcDb::kDHL_CURRENT,
    AcDb::kMReleaseCurrent,
    AcDbProxyEntity::kAllAllowedBits,
    RINGENTITY,
    L"VKR_NRX"
);

namespace
{
double clampPositive(double value, double fallback)
{
    return value > 1.0e-6 ? value : fallback;
}

double clampMin(double value, double minValue)
{
    return value > minValue ? value : minValue;
}

double clampValue(double value, double minValue, double maxValue)
{
    return std::max(minValue, std::min(maxValue, value));
}

void appendTriangle(
    AcArray<Adesk::Int32>& faceList,
    Adesk::Int32 a,
    Adesk::Int32 b,
    Adesk::Int32 c)
{
    faceList.append(3);
    faceList.append(a);
    faceList.append(b);
    faceList.append(c);
}
}

CRingEntity::CRingEntity()
    : NcDbEntity()
    , m_center(AcGePoint3d::kOrigin)
    , m_innerRadius(9.0)
    , m_railStoneCount(0)
{
    ProfOfRing.clear();
    gems.clear();
}

CRingEntity::CRingEntity(
    const AcGePoint3d& center,
    double innerRadius,
    double bandWidth,
    double thickness)
    : NcDbEntity()
    , m_center(center)
    , m_innerRadius(clampPositive(innerRadius, 9.0))
    , m_railStoneCount(0)
{
    ProfOfRing.clear();
    gems.clear();
}

CRingEntity::~CRingEntity()
{

}

Acad::ErrorStatus CRingEntity::AddGem(GemData gem)
{
    assertWriteEnabled();
    gems.push_back(gem);
    return Acad::eOk;
}

//Acad::ErrorStatus CRingEntity::setUpdatedProfList(std::vector<RingProfileData>newprofs)
//{
//    assertWriteEnabled();
//    ProfOfRing.clear();
//    ProfOfRing = newprofs;
//    recordGraphicsModified();
//    return Acad::eOk;
//}

const std::vector<RingProfileData>& CRingEntity::getProfList() const
{
    return ProfOfRing; 
}

void CRingEntity::getSurroundingProfiles(double angleRad,
    const RingProfileData*& profA,
    const RingProfileData*& profB,
    double& t) const
{
    profA = nullptr;
    profB = nullptr;
    t = 0.0;

    if (ProfOfRing.empty()) return;

    double angleDeg = angleRad * 180.0 / M_PI;
    angleDeg = std::fmod(angleDeg, 360.0);
    if (angleDeg < 0.0) angleDeg += 360.0;

    for (size_t i = 0; i < ProfOfRing.size(); ++i) {
        const auto& current = ProfOfRing[i];
        const auto& next = ProfOfRing[(i + 1) % ProfOfRing.size()];

        double a1 = current.angle;
        double a2 = next.angle;
        double p = angleDeg;

        if (a2 < a1) a2 += 360.0;
        if (p < a1) p += 360.0;

        if (p >= a1 && p <= a2) {
            profA = &current;
            profB = &next;

            double deltaAngle = a2 - a1;
            t = (deltaAngle > 1e-6) ? ((p - a1) / deltaAngle) : 0.0;
            return;
        }
    }
}

AcGePoint3d CRingEntity::getGemPosition(double angleDeg) const {
    double rad = angleDeg * M_PI / 180.0;
    double thickness = getThicknessAtAngle(rad);
    double radius = m_innerRadius + thickness;
   
    return m_center + AcGeVector3d(
        -radius * std::cos(rad),
        0.0, 
        radius * std::sin(rad)
    );
}

double CRingEntity::getWidthAtAngle(double angleRad) const
{
    if (ProfOfRing.empty()) return 2.8; 

    const RingProfileData* profA = nullptr;
    const RingProfileData* profB = nullptr;
    double t = 0.0;

    getSurroundingProfiles(angleRad, profA, profB, t);

    if (profA && profB) {
        return profA->widthScale * (1.0 - t) + profB->widthScale * t;
    }
    return ProfOfRing[0].widthScale; 
}

double CRingEntity::getThicknessAtAngle(double angleRad) const
{
    if (ProfOfRing.empty()) return 2.2; 

    const RingProfileData* profA = nullptr;
    const RingProfileData* profB = nullptr;
    double t = 0.0;

    getSurroundingProfiles(angleRad, profA, profB, t);

    if (profA && profB) {
        return profA->thickScale * (1.0 - t) + profB->thickScale * t;
    }
    return ProfOfRing[0].thickScale; 
}

Acad::ErrorStatus CRingEntity::setStoneByAngle(double angleDeg, int index)
{
    assertWriteEnabled();
    updateSeatCenterFromCurrentRing(angleDeg, index); 
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setCenter(const AcGePoint3d& center)
{
    assertWriteEnabled();
    m_center = center;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setInnerRadius(double radius)
{
    assertWriteEnabled();
    if (radius <= 0.0)
        return Acad::eInvalidInput;
    m_innerRadius = radius;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::AddExtraProfile( int type, double angle, double ws, double ts)
{
    assertWriteEnabled();
    if (type < 0 || type >= 4)
        return Acad::eInvalidInput;
    int num = ProfOfRing.size();
    RingProfileData rpd = { num, type, angle, ws, ts };
    ProfOfRing.push_back(rpd);
    recordGraphicsModified();     
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setBandWidth(int index, double width)
{
    assertWriteEnabled();
    if (width <= 0.0)
        return Acad::eInvalidInput;
    ProfOfRing[index].widthScale = width;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setThickness(int index, double thickness)
{
    assertWriteEnabled();
    if (thickness <= 0.0)
        return Acad::eInvalidInput;
    ProfOfRing[index].thickScale = thickness;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setRingProfileLibruary(RingProfileLibrary& plib)
{
    assertWriteEnabled();
    lib = &plib;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setStoneCenter(const AcGePoint3d& center,int index)
{
    assertWriteEnabled();
    gems[index].stoneCenter = center;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setStoneSeatRadius(double radius, int index)
{
    assertWriteEnabled();
    if (radius <= 0.0)
        return Acad::eInvalidInput;
    gems[index].stoneSeatRadius = radius;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setSettingType(SettingType type, int index)
{
    assertWriteEnabled();

    if (type < kSettingNone || type > kSettingBezel)
        return Acad::eInvalidInput;

    gems[index].set = type;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setProngCount(int count,int index)
{
    assertWriteEnabled();
    if (count < 3 || count > 12)
        return Acad::eInvalidInput;
    gems[index].prongCount = count;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setProngRadius(double radius,int index)
{
    assertWriteEnabled();
    if (radius <= 0.0)
        return Acad::eInvalidInput;
    gems[index].prongRadius = radius;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setProngHeight(double height,int index)
{
    assertWriteEnabled();
    if (height <= 0.0)
        return Acad::eInvalidInput;
    gems[index].prongHeight = height;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setStoneDimensions(double length, double width, double height,int index)
{
    assertWriteEnabled();
    if (length <= 0.0 || width <= 0.0 || height <= 0.0)
        return Acad::eInvalidInput;
    gems[index].stoneLength = length;
    gems[index].stoneWidth = width;
    gems[index].stoneHeight = height;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setStoneShapeType(StoneShapeType type,int index)
{
    assertWriteEnabled();
    if (type < CJewelryGemstone::kOutlineRound || type > CJewelryGemstone::kOutlinePear)
        return Acad::eInvalidInput;
    
    gems[index].stoneShapeType = type;
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::setLinkedStoneId(const AcDbObjectId& id,int index)
{
    assertWriteEnabled();
    gems[index].stoneId = id;
    return Acad::eOk;
}

AcGePoint3d CRingEntity::sweepProfilePoint(double sweepRadius, double localX, double localZ, double angleRad) const
{
    return m_center + AcGeVector3d(
        (sweepRadius + localX) * std::cos(angleRad),
        localZ,
        (sweepRadius + localX) * std::sin(angleRad)
    );
}

void CRingEntity::appendQuad(
    AcArray<Adesk::Int32>& faceList,
    Adesk::Int32 a,
    Adesk::Int32 b,
    Adesk::Int32 c,
    Adesk::Int32 d) const
{
    faceList.append(4);
    faceList.append(a);
    faceList.append(b);
    faceList.append(c);
    faceList.append(d);
}

void CRingEntity::buildProfileContour(AcGePoint3dArray& profilePoints,int ID) const
{
    if (ID < 0 || ID >= ProfOfRing.size() || !lib) {
        profilePoints.setLogicalLength(0); // Возвращаем пустой контур
        return;
    }
        lib->ReturnProfileGeometry(ProfOfRing[ID].type, ProfOfRing[ID].widthScale, ProfOfRing[ID].thickScale, profilePoints);
    
}

//нигде не вызывается
void CRingEntity::appendProngCylinder(
    const AcGePoint3d& baseCenter,
    AcGePoint3dArray& vertices,
    AcArray<Adesk::Int32>& faceList, int index) const
{
    const int startIndex = vertices.length();
    const double shoulderZ = baseCenter.z + gems[index].prongHeight * 0.62;
    const double topZ = baseCenter.z + gems[index].prongHeight;
    //направление наклона штифта к камню
    AcGeVector3d inward = gems[index].stoneCenter - baseCenter;
    inward.z = 0.0;
    if (inward.length() > 1.0e-6)
        inward.normalize();
    //на сколько сместится верхушка штифта к камню
    const AcGeVector3d topOffset = inward * (gems[index].prongRadius * 0.42);
    //радиусы окружностей на трех уровнях
    const double radii[3] = { gems[index].prongRadius * 1.55, gems[index].prongRadius * 1.18,gems[index].prongRadius * 0.72 };
    //высоты на трех уровнях
    const double zLevels[3] = { baseCenter.z, shoulderZ, topZ };
    //горизонтальные сдвиги каждого уровня
    const AcGeVector3d offsets[3] = {
        AcGeVector3d(0.0, 0.0, 0.0),
        inward * (gems[index].prongRadius * 0.08),
        topOffset
    };

    for (int level = 0; level < 3; ++level)//цик по трем уровням
    {
        for (int i = 0; i < kProngSegmentCount; ++i)//цикл по трем сегметнам
        {
            const double angle = (2.0 * M_PI * i) / kProngSegmentCount;
            const double dx = radii[level] * std::cos(angle);
            const double dy = radii[level] * std::sin(angle);
            vertices.append(AcGePoint3d(
                baseCenter.x + offsets[level].x + dx,
                baseCenter.y + offsets[level].y + dy,
                zLevels[level]));
        }
    }
    //строим боковую поверхность поясами
    for (int level = 0; level < 2; ++level)
    {
        const int levelStart = startIndex + level * kProngSegmentCount;
        const int nextLevelStart = levelStart + kProngSegmentCount;
        //замыкаем окружности
        for (int i = 0; i < kProngSegmentCount; ++i)
        {
            const int next = (i + 1) % kProngSegmentCount;
            //4 вершины задают 4хугольник
            appendQuad(
                faceList,
                levelStart + i,
                levelStart + next,
                nextLevelStart + next,
                nextLevelStart + i);
        }
    }
    //доб центральную точку нижнего основания
    const int bottomCenterIndex = vertices.length();
    vertices.append(AcGePoint3d(baseCenter.x, baseCenter.y, baseCenter.z));
    //доб центр верхнего основания ,смещенного на офсет
    const int topCenterIndex = vertices.length();
    vertices.append(AcGePoint3d(
        baseCenter.x + topOffset.x,
        baseCenter.y + topOffset.y,
        topZ));

    const int bottomStart = startIndex;
    const int topStart = startIndex + 2 * kProngSegmentCount;
    //основания разбиваются на треугольники
    for (int i = 0; i < kProngSegmentCount; ++i)
    {
        const int next = (i + 1) % kProngSegmentCount;
        appendTriangle(faceList, bottomCenterIndex, bottomStart + next, bottomStart + i);
        appendTriangle(faceList, topCenterIndex, topStart + i, topStart + next);
    }
}

//глухая закрепка
void CRingEntity::appendBezelGeometry(
    AcGePoint3dArray& vertices,
    AcArray<Adesk::Int32>& faceList,int index) const
{
    if (gems.empty())
        return;

    const int startIndex = vertices.length();
    const int segments = 48;
    const double minStoneSize = std::max(0.2, std::min(gems[index].stoneLength, gems[index].stoneWidth));
    const double wallThickness = clampValue(std::max(gems[index].prongRadius * 0.78, minStoneSize * 0.045), 0.18, 0.48);
    const double stoneClearance = clampValue(minStoneSize * 0.01, 0.02, 0.06);
    const double visibleTopZ = gems[index].stoneCenter.z + gems[index].stoneHeight * 0.86;
    const double bezelWallHeight = clampValue(gems[index].stoneHeight    * 0.78, 0.8, 3.2);
    const double supportDepth = clampValue(bezelWallHeight * 0.9, 0.45, 1.6);
    const double supportScale = 0.58;
    const double supportZ = gems[index].stoneCenter.z - supportDepth;
    const double bottomZ = gems[index].stoneCenter.z + gems[index].stoneHeight * 0.08;
    const double topZ = std::max(bottomZ + 0.2, visibleTopZ);

    auto pearContourRadius = [&](double angle, double offset) -> double
    {
        struct KeyPoint
        {
            double x;
            double y;
        };

        const double halfWidth = gems[index].stoneWidth * 0.5;
		double sl = gems[index].stoneLength;
        const KeyPoint points[12] = {
            { -sl * 0.40, 0.0 },
            { -sl * 0.30, halfWidth * 0.85 },
            { -sl * 0.10, halfWidth },
            { sl * 0.10, halfWidth * 0.90 },
            { sl * 0.25, halfWidth * 0.65 },
            { sl * 0.38, halfWidth * 0.35 },
            { sl * 0.50, 0.0 },
            { sl * 0.38, -halfWidth * 0.35 },
            { sl * 0.25, -halfWidth * 0.65 },
            { sl * 0.10, -halfWidth * 0.90 },
            { -sl * 0.10, -halfWidth },
            { -sl * 0.30, -halfWidth * 0.85 }
        };

        const double dx = std::cos(angle);
        const double dy = std::sin(angle);
        double bestT = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const KeyPoint& p = points[i];
            const KeyPoint& q = points[(i + 1) % 12];
            const double sx = q.x - p.x;
            const double sy = q.y - p.y;
            const double det = sx * dy - sy * dx;
            if (std::abs(det) <= 1.0e-8)
                continue;

            const double segmentT = -(p.x * dy - p.y * dx) / det;
            const double rayT = -(p.x * sy - p.y * sx) / det;
            if (segmentT >= -1.0e-6 && segmentT <= 1.0 + 1.0e-6 && rayT > bestT)
                bestT = rayT;
        }

        if (bestT <= 1.0e-6)
        {
            const double rx = std::max(0.2, gems[index].stoneLength * 0.5);
            const double ry = std::max(0.2, gems[index].stoneWidth * 0.5);
            const double denom = std::sqrt((dx * dx) / (rx * rx) + (dy * dy) / (ry * ry));
            bestT = denom > 1.0e-6 ? 1.0 / denom : std::max(rx, ry);
        }

        return std::max(0.2, bestT + offset);
    };

    auto contourPoint = [&](bool outer, double scale, double angle, double& x, double& y)
    {
        const double offset = (outer ? wallThickness : stoneClearance);
        if (gems[index].stoneShapeType == CJewelryGemstone::kOutlineRect)
        {
            const double c = std::cos(angle);
            const double s = std::sin(angle);
            const double halfL = std::max(0.2, gems[index].stoneLength * 0.5 + offset);
            const double halfW = std::max(0.2, gems[index].stoneWidth * 0.5 + offset);
            const double tx = std::abs(c) > 1.0e-6 ? halfL / std::abs(c) : 1.0e9;
            const double ty = std::abs(s) > 1.0e-6 ? halfW / std::abs(s) : 1.0e9;
            const double radius = std::min(tx, ty) * scale;
            x = radius * c;
            y = radius * s;
        }
        else if (gems[index].stoneShapeType == CJewelryGemstone::kOutlinePear)
        {
            const double radius = pearContourRadius(angle, offset) * scale;
            x = radius * std::cos(angle);
            y = radius * std::sin(angle);
        }
        else if (gems[index].stoneShapeType == CJewelryGemstone::kOutlineOval)
        {
            const double rx = (gems[index].stoneLength * 0.5 + offset) * scale;
            const double ry = (gems[index].stoneWidth * 0.5 + offset) * scale;
            x = rx * std::cos(angle);
            y = ry * std::sin(angle);
        }
        else
        {
            const double radius = (std::max(gems[index].stoneSeatRadius, minStoneSize * 0.5) + offset) * scale;
            x = radius * std::cos(angle);
            y = radius * std::sin(angle);
        }
    };

    for (int i = 0; i < segments; ++i)
    {
        const double angle = (2.0 * M_PI * i) / segments;
        double x = 0.0;
        double y = 0.0;
        contourPoint(true, supportScale, angle, x, y);
        vertices.append(AcGePoint3d(
            gems[index].stoneCenter.x + x,
            gems[index].stoneCenter.y + y,
            supportZ));
    }

    for (int ring = 0; ring < 4; ++ring)
    {
        const bool outer = (ring == 0 || ring == 2);
        const double z = ring < 2 ? bottomZ : topZ;
        for (int i = 0; i < segments; ++i)
        {
            const double angle = (2.0 * M_PI * i) / segments;
            double x = 0.0;
            double y = 0.0;
            contourPoint(outer, 1.0, angle, x, y);
            /////////////////////////////
            vertices.append(AcGePoint3d(
                gems[index].stoneCenter.x + x,
                gems[index].stoneCenter.y + y,
                z));
        }
    }

    const int supportStart = startIndex;
    const int outerBottomStart = startIndex + segments;
    const int innerBottomStart = startIndex + segments * 2;
    const int outerTopStart = startIndex + segments * 3;
    const int innerTopStart = startIndex + segments * 4;

    for (int i = 0; i < segments; ++i)
    {
        const int next = (i + 1) % segments;
        appendQuad(faceList, supportStart + i, supportStart + next, outerBottomStart + next, outerBottomStart + i);
    }

    for (int i = 0; i < segments; ++i)
    {
        const int next = (i + 1) % segments;
        appendQuad(faceList, outerBottomStart + i, outerBottomStart + next, outerTopStart + next, outerTopStart + i);
        appendQuad(faceList, innerBottomStart + i, innerTopStart + i, innerTopStart + next, innerBottomStart + next);
        appendQuad(faceList, outerTopStart + i, outerTopStart + next, innerTopStart + next, innerTopStart + i);
    }

    AcGePoint3d newPos = getGemPosition(gems[index].angle);
    AcGeVector3d vec = newPos - gems[index].stoneCenter;
    AcGeMatrix3d rotatemat;

    rotatemat.setToRotation((gems[index].angle-90.0)* M_PI / 180.0, AcGeVector3d::kYAxis, newPos);

    for (int i = startIndex; i < vertices.length(); ++i)
    {
        vertices[i].transformBy(AcGeMatrix3d::translation(vec));
        vertices[i].transformBy(rotatemat);
    }
}

void CRingEntity::updateSeatCenterFromCurrentRing(double clickAngleDeg, int index)
{
    if (gems.empty() || ProfOfRing.empty())
        return;

    double radAngle = clickAngleDeg * M_PI / 180.0;

    double thickness = getThicknessAtAngle(radAngle);

    AcGeVector3d radial(std::cos(radAngle), 0.0, std::sin(radAngle));

    double liftY = thickness * 0.5;

    gems[index].stoneCenter = m_center + radial * (m_innerRadius + thickness) + AcGeVector3d(0.0, liftY, 0.0);
}

void CRingEntity::transformLinkedStone(const AcGeMatrix3d& xform,int index)
{
    if (gems[index].stoneId.isNull())
        return;

    CJewelryGemstone* pGemstone = nullptr;
    if (acdbOpenObject(pGemstone, gems[index].stoneId, AcDb::kForWrite) != Acad::eOk || pGemstone == nullptr)
        return;

    pGemstone->transformBy(xform);
    pGemstone->close();
}

void CRingEntity::syncLinkedStoneToSeat(int index)
{
    if (gems[index].stoneId.isNull()) return;

    CJewelryGemstone* pGemstone = nullptr;
    if (acdbOpenObject(pGemstone, gems[index].stoneId, AcDb::kForWrite) == Acad::eOk && pGemstone != nullptr)
    {
        AcGeVector3d offset = gems[index].stoneCenter - pGemstone->center();
        pGemstone->transformBy(AcGeMatrix3d::translation(offset));
        pGemstone->close();
    }
}

void CRingEntity::appendProngsGeometry(
    AcGePoint3dArray& vertices,
    AcArray<Adesk::Int32>& faceList,int index) const
{
    if (gems.empty() || gems[index].prongCount <= 0)
        return;
    const int startIndex = vertices.length();
    const double minStoneSize = std::max(0.2, std::min(gems[index].stoneLength, gems[index].stoneWidth));
    const double prongClearance = clampValue(minStoneSize * 0.012, 0.025, 0.08);
    const double prongThickness = clampValue(std::max(gems[index].prongRadius * 1.15, minStoneSize * 0.075), 0.34, 0.85);
    const double lipOverhang = clampValue(prongThickness * 0.28, 0.08, 0.22);

    auto contourRadius = [&](double angle, double offset) -> double
    {
        const double c = std::cos(angle);
        const double s = std::sin(angle);
        if (gems[index].stoneShapeType == CJewelryGemstone::kOutlineRect)
        {
            const double halfL = std::max(0.2, gems[index].stoneLength * 0.5 + offset);
            const double halfW = std::max(0.2, gems[index].stoneWidth * 0.5 + offset);
            const double tx = std::abs(c) > 1.0e-6 ? halfL / std::abs(c) : 1.0e9;
            const double ty = std::abs(s) > 1.0e-6 ? halfW / std::abs(s) : 1.0e9;
            return std::min(tx, ty);
        }
        if (gems[index].stoneShapeType == CJewelryGemstone::kOutlinePear)
        {
            struct KeyPoint
            {
                double x;
                double y;
            };

			double sl = gems[index].stoneLength;
            const double halfWidth = gems[index].stoneWidth * 0.5;
            const KeyPoint points[12] = {
                { -sl * 0.40, 0.0 },
                { -sl * 0.30, halfWidth * 0.85 },
                { -sl * 0.10, halfWidth },
                { sl * 0.10, halfWidth * 0.90 },
                { sl * 0.25, halfWidth * 0.65 },
                { sl * 0.38, halfWidth * 0.35 },
                { sl * 0.50, 0.0 },
                { sl * 0.38, -halfWidth * 0.35 },
                { sl * 0.25, -halfWidth * 0.65 },
                { sl * 0.10, -halfWidth * 0.90 },
                { -sl * 0.10, -halfWidth },
                { -sl * 0.30, -halfWidth * 0.85 }
            };

            double bestT = 0.0;
            for (int i = 0; i < 12; ++i)
            {
                const KeyPoint& p = points[i];
                const KeyPoint& q = points[(i + 1) % 12];
                const double sx = q.x - p.x;
                const double sy = q.y - p.y;
                const double det = sx * s - sy * c;
                if (std::abs(det) <= 1.0e-8)
                    continue;

                const double segmentT = -(p.x * s - p.y * c) / det;
                const double rayT = -(p.x * sy - p.y * sx) / det;
                if (segmentT >= -1.0e-6 && segmentT <= 1.0 + 1.0e-6 && rayT > bestT)
                    bestT = rayT;
            }

            if (bestT <= 1.0e-6)
            {
                const double rx = std::max(0.2, gems[index].stoneLength * 0.5);
                const double ry = std::max(0.2, gems[index].stoneWidth * 0.5);
                const double denom = std::sqrt((c * c) / (rx * rx) + (s * s) / (ry * ry));
                bestT = denom > 1.0e-6 ? 1.0 / denom : std::max(rx, ry);
            }

            return std::max(0.2, bestT + offset);
        }
        if (gems[index].stoneShapeType == CJewelryGemstone::kOutlineOval)
        {
            const double rx = std::max(0.2, gems[index].stoneLength * 0.5 + offset);
            const double ry = std::max(0.2, gems[index].stoneWidth * 0.5 + offset);
            const double denom = std::sqrt((c * c) / (rx * rx) + (s * s) / (ry * ry));
            return denom > 1.0e-6 ? 1.0 / denom : std::max(rx, ry);
        }
        const double stoneRadius = std::max(gems[index].stoneSeatRadius, minStoneSize * 0.5);
        return std::max(0.2, stoneRadius + offset);
    };

    const int kSamplesPerProng = 5;
    const int kLevelCount = 5;
    const double bridgeHalfStep = M_PI / static_cast<double>(gems[index].prongCount) * 0.42;
  
    double stoneAngle = std::atan2(gems[index].stoneCenter.z - m_center.z, gems[index].stoneCenter.x - m_center.x);
    double dynamicBandWidth = getWidthAtAngle(stoneAngle);

    const double supportBaseRadius = clampValue(
        dynamicBandWidth * 0.36,
        minStoneSize * 0.22,
        minStoneSize * 0.42);
    const double zLevels[kLevelCount] = {
        gems[index].stoneCenter.z - gems[index].prongHeight * 0.62,
        gems[index].stoneCenter.z + gems[index].stoneHeight * 0.18,
        gems[index].stoneCenter.z + gems[index].stoneHeight * 0.54,
        gems[index].stoneCenter.z + gems[index].stoneHeight * 0.68,
        gems[index].stoneCenter.z + gems[index].stoneHeight * 0.76
    };
    const double halfStepScale[kLevelCount] = { 0.46, 0.82, 1.0, 0.9, 0.58 };
    const double extraOuter[kLevelCount] = {
        prongThickness * 0.72,
        prongThickness * 1.12,
        prongThickness,
        prongThickness * 0.82,
        prongThickness * 0.62
    };

    for (int i = 0; i < gems[index].prongCount; ++i)
    {
        const double centerAngle = (2.0 * M_PI * i) / static_cast<double>(gems[index].prongCount);
        const int levelStart = vertices.length();

        for (int level = 0; level < kLevelCount; ++level)
        {
            const double halfStep = bridgeHalfStep * halfStepScale[level];
            for (int sample = 0; sample < kSamplesPerProng; ++sample)
            {
                const double t = static_cast<double>(sample) / static_cast<double>(kSamplesPerProng - 1);
                const double angle = centerAngle - halfStep + 2.0 * halfStep * t;
                double innerRadius = supportBaseRadius;
                if (level > 0)
                {
                    double offset = prongClearance;
                    if (level == kLevelCount - 1)
                    {
                        offset = -lipOverhang;
                        if (gems[index].stoneShapeType == CJewelryGemstone::kOutlinePear)
                            offset -= prongClearance * 1.5;
                    }
                    innerRadius = contourRadius(angle, offset);
                }

                const double outerRadius = innerRadius + extraOuter[level];
                vertices.append(AcGePoint3d(
                    gems[index].stoneCenter.x + innerRadius * std::cos(angle),//gems[index].stoneCenter.x +
                    gems[index].stoneCenter.y + innerRadius * std::sin(angle), // 
                    zLevels[level]));
                vertices.append(AcGePoint3d(
                    gems[index].stoneCenter.x + outerRadius * std::cos(angle),
                    gems[index].stoneCenter.y + outerRadius * std::sin(angle),
                    zLevels[level]));
              
            }
        }

        const int pointsPerLevel = kSamplesPerProng * 2;
        for (int level = 0; level < kLevelCount - 1; ++level)
        {
            const int current = levelStart + level * pointsPerLevel;
            const int next = current + pointsPerLevel;
            for (int sample = 0; sample < kSamplesPerProng - 1; ++sample)
            {
                const int inner0 = current + sample * 2;
                const int outer0 = inner0 + 1;
                const int inner1 = inner0 + 2;
                const int outer1 = inner1 + 1;
                const int nextInner0 = next + sample * 2;
                const int nextOuter0 = nextInner0 + 1;
                const int nextInner1 = nextInner0 + 2;
                const int nextOuter1 = nextInner1 + 1;

                appendQuad(faceList, inner0, inner1, nextInner1, nextInner0);
                appendQuad(faceList, outer0, nextOuter0, nextOuter1, outer1);
                appendQuad(faceList, inner0, nextInner0, nextOuter0, outer0);
                appendQuad(faceList, inner1, outer1, nextOuter1, nextInner1);
            }
        }

        const int baseStart = levelStart;
        const int topStart = levelStart + (kLevelCount - 1) * pointsPerLevel;
        for (int sample = 0; sample < kSamplesPerProng - 1; ++sample)
        {
            const int baseInner0 = baseStart + sample * 2;
            const int baseOuter0 = baseInner0 + 1;
            const int baseInner1 = baseInner0 + 2;
            const int baseOuter1 = baseInner1 + 1;
            const int topInner0 = topStart + sample * 2;
            const int topOuter0 = topInner0 + 1;
            const int topInner1 = topInner0 + 2;
            const int topOuter1 = topInner1 + 1;

            appendQuad(faceList, baseInner0, baseOuter0, baseOuter1, baseInner1);
            appendQuad(faceList, topInner0, topInner1, topOuter1, topOuter0);
        }
    }
    AcGePoint3d newPos = getGemPosition(gems[index].angle);
    AcGeVector3d vec = newPos - gems[index].stoneCenter;
    AcGeMatrix3d rotatemat;

    rotatemat.setToRotation((gems[index].angle-90.0) * M_PI / 180.0, AcGeVector3d::kYAxis, newPos);
   
    for (int i = startIndex; i < vertices.length(); ++i)
    {
        vertices[i].transformBy(AcGeMatrix3d::translation(vec));
        vertices[i].transformBy(rotatemat);
    }
}

void  CRingEntity::resampleByRays(const AcGePoint3dArray& src, int n, std::vector<AcGePoint2d>& out)
{
    const int m = src.length();
    double minX = src[0].x, maxX = minX, minY = src[0].y, maxY = minY;
    for (int i = 1; i < m; ++i)
    {
        minX = (std::min)(minX, src[i].x); maxX = (std::max)(maxX, src[i].x);
        minY = (std::min)(minY, src[i].y); maxY = (std::max)(maxY, src[i].y);
    }
    const double cx = 0.5 * (minX + maxX), cy = 0.5 * (minY + maxY);

    out.resize(n);
    for (int k = 0; k < n; ++k)
    {
        const double th = -M_PI * 0.5 + 2.0 * M_PI * k / n;     // начало снизу
        const double dx = std::cos(th), dy = std::sin(th);
        double bestS = -1.0;
        AcGePoint2d best(cx, cy);
        for (int i = 0; i < m; ++i)
        {
            const AcGePoint3d& a = src[i];
            const AcGePoint3d& b = src[(i + 1) % m];
            const double ex = b.x - a.x, ey = b.y - a.y;
            const double wx = a.x - cx, wy = a.y - cy;
            const double den = dx * ey - dy * ex;
            if (std::fabs(den) < 1e-12) continue;
            const double s = (wx * ey - wy * ex) / den;
            const double u = (wx * dy - wy * dx) / den;
            if (s > bestS && u >= -1e-9 && u <= 1.0 + 1e-9)
            {
                bestS = s;
                best = AcGePoint2d(cx + dx * s, cy + dy * s);
            }
        }
        out[k] = best;
    }
}

 void CRingEntity::buildRingGeometry( AcGePoint3dArray& vertices, AcArray<Adesk::Int32>& faceList) const
 {
     assertReadEnabled();
     vertices.setLogicalLength(0);
     faceList.setLogicalLength(0);

     if (ProfOfRing.empty()) return; 

     const int N = 48;
     const double kTwoPi = 2.0 * M_PI;

     struct Section 
     { 
         double ang; 
         std::vector<AcGePoint2d> pts; 
         double thickScale;
     };

     std::vector<Section> secs;

     for (size_t k = 0; k < ProfOfRing.size(); ++k)
     {
         AcGePoint3dArray c;
         lib->ReturnProfileGeometry(ProfOfRing[k].type, ProfOfRing[k].widthScale, ProfOfRing[k].thickScale, c);

         if (c.length() < 3) continue;

         Section s;
         s.thickScale = ProfOfRing[k].thickScale;
         s.ang = std::fmod(ProfOfRing[k].angle * M_PI / 180.0, kTwoPi);
         if (s.ang < 0) s.ang += kTwoPi;
         resampleByRays(c, N, s.pts);
         secs.push_back(s);
     }
     if (secs.empty()) return;

     std::sort(secs.begin(), secs.end(), [](const Section& a, const Section& b) { return a.ang < b.ang; });

     const int ns = (int)secs.size();

     for (int i = 0; i < kRingSegmentCount; ++i)
     {
         const double phi = kTwoPi * i / kRingSegmentCount;

         int a = ns - 1;
         for (int k = 0; k < ns; ++k)
             if (secs[k].ang <= phi) a = k;
         const int b = (a + 1) % ns;

         const double a0 = secs[a].ang;
         double a1 = secs[b].ang, p = phi;
         if (b <= a) a1 += kTwoPi;
         if (p < a0) p += kTwoPi;
         const double t = (a1 > a0 + 1e-9) ? (p - a0) / (a1 - a0) : 0.0;

         double thickA = ProfOfRing[a].thickScale;
         double thickB = ProfOfRing[b].thickScale;
         double currentThickness = thickA * (1.0 - t) + thickB * t;

         double currentSweepRadius = m_innerRadius + currentThickness * 0.5;

         for (int j = 0; j < N; ++j)
         {
             const double x = secs[a].pts[j].x + (secs[b].pts[j].x - secs[a].pts[j].x) * t;
             const double y = secs[a].pts[j].y + (secs[b].pts[j].y - secs[a].pts[j].y) * t;

             vertices.append(sweepProfilePoint(currentSweepRadius,  x,y, phi));
         }
     }

     for (int i = 0; i < kRingSegmentCount; ++i)
     {
         const int ringStart = i * N;
         const int nextRingStart = ((i + 1) % kRingSegmentCount) * N;
         for (int j = 0; j < N; ++j)
         {
             const int nj = (j + 1) % N;
             appendQuad(faceList, ringStart + j, ringStart + nj,
                 nextRingStart + nj, nextRingStart + j);
         }
     }
     for (int i = 0; i < gems.size(); ++i)
     {
         if (gems[i].attachtype == kSettingProng) {
             appendProngsGeometry(vertices, faceList, i);
         }
         if (gems[i].attachtype == kSettingBezel) {
             appendBezelGeometry(vertices, faceList, i);
         }
     }
}

 Adesk::Boolean CRingEntity::subWorldDraw(AcGiWorldDraw* pWd)
 {
     assertReadEnabled();

     AcGePoint3dArray vertices;
     AcArray<Adesk::Int32> faceList;

     // 1. Строим геометрию кольца (с уже встроенными камнями, если они есть)
     buildRingGeometry( vertices, faceList);

     if (vertices.length() != 0 && faceList.length() != 0)
     {
         pWd->geometry().shell(
             vertices.length(),
             vertices.asArrayPtr(),
             faceList.length(),
             faceList.asArrayPtr());
     }

     if (!gems.empty())
     {
         for (size_t i = 0; i < gems.size(); ++i)
         {
             if (gems[i].stoneSeatRadius > 0.0)
             {
                 AcGePoint3d seatCircle[kRingSegmentCount + 1];

                 AcGePoint3d gemCenter = gems[i].stoneCenter;
                

                 for (int j = 0; j <= kRingSegmentCount; ++j)
                 {
                     const double angle = (2.0 * M_PI * j) / kRingSegmentCount;
                     seatCircle[j] = AcGePoint3d(
                         gemCenter.x + gems[i].stoneSeatRadius * std::cos(angle),
                         gemCenter.y + gems[i].stoneSeatRadius * std::sin(angle),
                         gemCenter.z);
                 }
                 pWd->geometry().polyline(kRingSegmentCount + 1, seatCircle);
             }
         }
     }

     return Adesk::kTrue; 
 }

Acad::ErrorStatus CRingEntity::subTransformBy(const AcGeMatrix3d& xform)
{
    assertWriteEnabled();
    
     std::vector<AcGePoint3d> oldSeatCenter;
    oldSeatCenter.clear();
    for(int i=0;i<gems.size();i++)
    {
        oldSeatCenter.push_back(gems[i].stoneCenter);
	}
   
    const AcGePoint3d oldCenter = m_center;
    const double oldInnerRadius = m_innerRadius;

    m_center.transformBy(xform);
    for(int i=0;i<gems.size();i++)
    {
        gems[i].stoneCenter.transformBy(xform);
	}
  
    AcGePoint3d transformedInner = oldCenter + AcGeVector3d(oldInnerRadius, 0.0, 0.0);
    transformedInner.transformBy(xform);
    const double newInnerRadius = m_center.distanceTo(transformedInner);

    double scaleFactor = 1.0;
    if (oldInnerRadius > 1.0e-6) {
        scaleFactor = newInnerRadius / oldInnerRadius;
        m_innerRadius = newInnerRadius;
    }

    if (std::abs(scaleFactor - 1.0) > 1.0e-6) {
        for (auto& prof : ProfOfRing) {
            prof.widthScale *= scaleFactor;
            prof.thickScale *= scaleFactor;
        }
    }

    if (!gems.empty()) {
       
        for (int i = 0; i < gems.size(); i++)
        {
            transformLinkedStone(AcGeMatrix3d::translation(gems[i].stoneCenter - oldSeatCenter[i]),i);
            syncLinkedStoneToSeat(i);

        }
       
    }


    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::subGetGeomExtents(AcDbExtents& extents) const
{
    assertReadEnabled();

    AcGePoint3dArray vertices;
    AcArray<Adesk::Int32> faceList;
    
        buildRingGeometry(vertices, faceList);
  
    if (vertices.isEmpty())
        return Acad::eInvalidExtents;

    AcGePoint3d minPt = vertices[0];
    AcGePoint3d maxPt = vertices[0];

    for (int i = 1; i < vertices.length(); ++i)
    {
        minPt.x = std::min(minPt.x, vertices[i].x);
        minPt.y = std::min(minPt.y, vertices[i].y);
        minPt.z = std::min(minPt.z, vertices[i].z);
        maxPt.x = std::max(maxPt.x, vertices[i].x);
        maxPt.y = std::max(maxPt.y, vertices[i].y);
        maxPt.z = std::max(maxPt.z, vertices[i].z);
    }

    extents.set(minPt, maxPt);
    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::subGetGripPoints(
    AcGePoint3dArray& gripPoints,
    AcDbIntArray& osnapModes,
    AcDbIntArray& geomIds) const
{
    assertReadEnabled();

    // 0: Центр кольца
    gripPoints.append(m_center);

    // 1: Внешний радиус (на угле 0)
    double h_at_zero = getThicknessAtAngle(0.0);
    double outerRadius = m_innerRadius + h_at_zero;
    gripPoints.append(m_center + AcGeVector3d(outerRadius, 0.0, 0.0));

    // 2: Внутренний радиус (на угле 0)
    gripPoints.append(m_center + AcGeVector3d(m_innerRadius, 0.0, 0.0));

    // 3: Центр камня
    //gripPoints.append(m_stoneCenter);

    // 4: Край камня
    //gripPoints.append(m_stoneCenter + AcGeVector3d(m_stoneSeatRadius, 0.0, 0.0));

    // 3(5) и далее: Профили кольца
    for (size_t i = 0; i < ProfOfRing.size(); ++i) {
        const auto& seg = ProfOfRing[i];

        double rad = seg.angle * M_PI / 180.0;
        double dirX = std::cos(rad);
        double dirZ = std::sin(rad);

        double currentRadius = m_innerRadius + seg.thickScale;

        AcGePoint3d pt;
        pt.x = m_center.x + dirX * currentRadius;
        pt.y = m_center.y;
        pt.z = m_center.z + dirZ * currentRadius;

        gripPoints.append(pt);
    }

    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::subMoveGripPointsAt(
    const AcDbIntArray& indices,
    const AcGeVector3d& offset)
{
    assertWriteEnabled();

    bool ringGeometryChanged = false;
    bool seatChangedExplicitly = false;

    for (int i = 0; i < indices.length(); ++i)
    {
        switch (indices[i])
        {
        case 0: // Центр кольца
        {
            m_center += offset;
            for(int i=0;i<gems.size();i++)
            {
                gems[i].stoneCenter += offset;
            }
           
            ringGeometryChanged = true;
            seatChangedExplicitly = true;
            break;
        }
        case 1: // Внешний радиус (на угле 0)
        {
            double h_at_zero = getThicknessAtAngle(0.0);
            const AcGePoint3d currentGrip = m_center + AcGeVector3d(m_innerRadius + h_at_zero, 0.0, 0.0);
            const AcGePoint3d movedGrip = currentGrip + offset;
            const AcGeVector3d radial = movedGrip - m_center;
            const double newOuterRadius = std::sqrt(radial.x * radial.x + radial.z * radial.z);

            double deltaH = newOuterRadius - (m_innerRadius + h_at_zero);

            for (auto& prof : ProfOfRing) {
                prof.thickScale += deltaH;
                if (prof.thickScale < 0.2) prof.thickScale = 0.2; 
            }
            ringGeometryChanged = true;
            break;
        }
        case 2: // Внутренний радиус (на угле 0)
        {
            const AcGePoint3d currentGrip = m_center + AcGeVector3d(m_innerRadius, 0.0, 0.0);
            const AcGePoint3d movedGrip = currentGrip + offset;
            const AcGeVector3d radial = movedGrip - m_center;
            const double newInnerRadius = std::sqrt(radial.x * radial.x + radial.z * radial.z);

            if (newInnerRadius > 0.2) {
                m_innerRadius = newInnerRadius;
                ringGeometryChanged = true;
            }
            break;
        }
        //case 3: // Камень
        //{
        //    m_stoneCenter += offset;
        //    seatChangedExplicitly = true;
        //    break;
        //}
        //case 4: // Размер камня
        //{
        //    const AcGePoint3d currentGrip = m_stoneCenter + AcGeVector3d(m_stoneSeatRadius, 0.0, 0.0);
        //    const AcGePoint3d movedGrip = currentGrip + offset;
        //    const AcGeVector3d radial = movedGrip - m_stoneCenter;
        //    const double newSeatRadius = std::sqrt(radial.x * radial.x + radial.y * radial.y + radial.z * radial.z);
        //    if (newSeatRadius > 0.1) {
        //        m_stoneSeatRadius = newSeatRadius;
        //        seatChangedExplicitly = true;
        //    }
        //    break;
        //}
        default: 
        {
            int profileIdx = indices[i] - 5;
            if (profileIdx >= 0 && profileIdx < ProfOfRing.size()) {
                auto& prof = ProfOfRing[profileIdx];

                double deltaAngle = offset.length() * 10.0;
                double rad = prof.angle * M_PI / 180.0;
                AcGeVector3d tangent(-std::sin(rad), 0.0, std::cos(rad));

                if (offset.dotProduct(tangent) < 0) {
                    deltaAngle = -deltaAngle;
                }

                prof.angle += deltaAngle;
                if (prof.angle < 0) prof.angle += 360.0;
                if (prof.angle >= 360.0) prof.angle -= 360.0;

                ringGeometryChanged = true;
            }
            break;
        }
        }
    }

    if (!gems.empty())
    {
        if (ringGeometryChanged && !seatChangedExplicitly) {
            for (int i = 0; i < gems.size(); ++i)
            {
                double stoneAngleRad = std::atan2(gems[i].stoneCenter.z - m_center.z, gems[i].stoneCenter.x - m_center.x);

                double stoneAngleDeg = stoneAngleRad * 180.0 / M_PI;

                updateSeatCenterFromCurrentRing(stoneAngleDeg, i);
            }

          
        }

        if (ringGeometryChanged || seatChangedExplicitly)
            for (int i = 0; i < gems.size(); ++i)
            {
                syncLinkedStoneToSeat(i);
            }
    }

    return Acad::eOk;
}

Acad::ErrorStatus CRingEntity::dwgInFields(AcDbDwgFiler* pFiler)
{
    assertWriteEnabled();

    Acad::ErrorStatus es = AcDbEntity::dwgInFields(pFiler);
    if (es != Acad::eOk)
        return es;

    Adesk::UInt32 version = 0;
    if ((es = pFiler->readUInt32(&version)) != Acad::eOk)
        return es;
    if (version > kCurrentVersionNumber)
        return Acad::eMakeMeProxy;

    // 1. Читаем базовые параметры кольца
    if ((es = pFiler->readPoint3d(&m_center)) != Acad::eOk) return es;
    if ((es = pFiler->readDouble(&m_innerRadius)) != Acad::eOk) return es;

    // 2. Читаем массив профилей (как у тебя и было)
    int profCount = 0;
    if ((es = pFiler->readInt32(&profCount)) != Acad::eOk) return es;
    ProfOfRing.clear();
    for (int i = 0; i < profCount; ++i) {
        RingProfileData p;
        pFiler->readDouble(&p.widthScale);
        pFiler->readDouble(&p.thickScale);
        pFiler->readInt32(&p.type);
        pFiler->readDouble(&p.angle);
        pFiler->readInt32(&p.id);
        ProfOfRing.push_back(p);
    }

    // 3. Читаем массив камней (новый блок)
    int gemCount = 0;
    if ((es = pFiler->readInt32(&gemCount)) != Acad::eOk) return es;

    gems.clear();
    for (int i = 0; i < gemCount; ++i) {
        GemData gem;

        // Читаем ID камня (SoftPointerId)
        if ((es = pFiler->readSoftPointerId(&gem.stoneId)) != Acad::eOk) return es;

        // Читаем угол
        if ((es = pFiler->readDouble(&gem.angle)) != Acad::eOk) return es;

        // Читаем тип закрепки и кол-во крапанов
        Adesk::Int32 attachtypeVal = 0;
        if ((es = pFiler->readInt32(&attachtypeVal)) != Acad::eOk) return es;
        gem.attachtype = static_cast<int>(attachtypeVal);

        if ((es = pFiler->readInt32(&gem.prongCount)) != Acad::eOk) return es;

        // Читаем размеры посадки и самого камня
        if ((es = pFiler->readDouble(&gem.stoneSeatRadius)) != Acad::eOk) return es;
        if ((es = pFiler->readDouble(&gem.stoneLength)) != Acad::eOk) return es;
        if ((es = pFiler->readDouble(&gem.stoneWidth)) != Acad::eOk) return es;
        if ((es = pFiler->readDouble(&gem.stoneHeight)) != Acad::eOk) return es;

        // Читаем форму камня
        Adesk::Int16 shapeVal = 0;
        if ((es = pFiler->readInt16(&shapeVal)) != Acad::eOk) return es;
        gem.stoneShapeType = static_cast<StoneShapeType>(shapeVal);
        updateSeatCenterFromCurrentRing(gem.angle, i);
       
        gems.push_back(gem);
    }

    // 4. Читаем дополнительные параметры (если они остались глобальными)
    if (version >= 2)
    {
        // Читаем railStoneCount, если он еще нужен
        if ((es = pFiler->readInt32(&m_railStoneCount)) != Acad::eOk) return es;
    }

    return pFiler->filerStatus();
}

Acad::ErrorStatus CRingEntity::dwgOutFields(AcDbDwgFiler* pFiler) const
{
    assertReadEnabled();

    Acad::ErrorStatus es = AcDbEntity::dwgOutFields(pFiler);
    if (es != Acad::eOk)
        return es;

    // 1. Версия и базовые параметры
    if ((es = pFiler->writeUInt32(kCurrentVersionNumber)) != Acad::eOk) return es;
    if ((es = pFiler->writePoint3d(m_center)) != Acad::eOk) return es;
    if ((es = pFiler->writeDouble(m_innerRadius)) != Acad::eOk) return es;

    // 2. Массив профилей
    pFiler->writeInt32(ProfOfRing.size());
    for (const auto& p : ProfOfRing) {
        pFiler->writeDouble(p.widthScale);
        pFiler->writeDouble(p.thickScale);
        pFiler->writeInt32(p.type);
        pFiler->writeDouble(p.angle);
        pFiler->writeInt32(p.id);
    }

    // 3. Массив камней (НОВЫЙ БЛОК)
    pFiler->writeInt32(gems.size()); // Записываем количество камней
    for (const auto& gem : gems) {
        pFiler->writeSoftPointerId(gem.stoneId);
        pFiler->writeDouble(gem.angle);
        pFiler->writeInt32(gem.attachtype);
        pFiler->writeInt32(gem.prongCount);
        pFiler->writeDouble(gem.stoneSeatRadius);
        pFiler->writeDouble(gem.stoneLength);
        pFiler->writeDouble(gem.stoneWidth);
        pFiler->writeDouble(gem.stoneHeight);
        pFiler->writeInt16(static_cast<Adesk::Int16>(gem.stoneShapeType));
    }

    // 4. Дополнительные общие параметры (если они еще нужны)
    if ((es = pFiler->writeInt32(m_railStoneCount)) != Acad::eOk) return es;
    if ((es = pFiler->writeInt32(m_linkedRailStoneIds.length())) != Acad::eOk) return es;
    for (int i = 0; i < m_linkedRailStoneIds.length(); ++i)
    {
        if ((es = pFiler->writeSoftPointerId(m_linkedRailStoneIds[i])) != Acad::eOk) return es;
    }

    return pFiler->filerStatus();
}

Acad::ErrorStatus CRingEntity::dxfOutFields(AcDbDxfFiler* pFiler) const
{
    assertReadEnabled();
    Acad::ErrorStatus es = AcDbEntity::dxfOutFields(pFiler);
    if (es != Acad::eOk) return es;

    pFiler->writeItem(AcDb::kDxfSubclass, L"CRingEntity");
    pFiler->writeUInt32(AcDb::kDxfInt32, kCurrentVersionNumber);
    pFiler->writePoint3d(AcDb::kDxfXCoord, m_center);
    pFiler->writeDouble(AcDb::kDxfReal, m_innerRadius);

    // 1. Профили
    pFiler->writeInt32(AcDb::kDxfInt32, (Adesk::Int32)ProfOfRing.size());
    for (const auto& prof : ProfOfRing) {
        pFiler->writeInt32(AcDb::kDxfInt32, prof.id);
        pFiler->writeInt32(AcDb::kDxfInt32, prof.type);
        pFiler->writeDouble(AcDb::kDxfReal, prof.angle);
        pFiler->writeDouble(AcDb::kDxfReal, prof.widthScale);
        pFiler->writeDouble(AcDb::kDxfReal, prof.thickScale);
    }

    // 2. Камни
    pFiler->writeInt32(AcDb::kDxfInt32, (Adesk::Int32)gems.size());
    for (const auto& gem : gems) {
        // SoftPointerId в DXF пишется как строка (handle)
        pFiler->writeInt32(AcDb::kDxfInt32, gem.stoneId.asOldId());
        pFiler->writeDouble(AcDb::kDxfReal, gem.angle);
        pFiler->writeInt32(AcDb::kDxfInt32, gem.attachtype);
        pFiler->writeInt32(AcDb::kDxfInt32, gem.prongCount);
        pFiler->writeDouble(AcDb::kDxfReal, gem.stoneSeatRadius);
        pFiler->writeDouble(AcDb::kDxfReal, gem.stoneLength);
        pFiler->writeDouble(AcDb::kDxfReal, gem.stoneWidth);
        pFiler->writeDouble(AcDb::kDxfReal, gem.stoneHeight);
        pFiler->writeInt16(AcDb::kDxfInt16, (Adesk::Int16)gem.stoneShapeType);
    }
    return pFiler->filerStatus();
}

Acad::ErrorStatus CRingEntity::dxfInFields(AcDbDxfFiler* pFiler)
{
    assertWriteEnabled();
    Acad::ErrorStatus es = AcDbEntity::dxfInFields(pFiler);
    if (es != Acad::eOk) return es;

    resbuf rb;
    ProfOfRing.clear();
    gems.clear();

    // 1. Читаем базовые поля до первого Int32 (это будет количество профилей)
    while ((es = pFiler->readResBuf(&rb)) == Acad::eOk)
    {
        if (rb.restype == AcDb::kDxfXCoord) {
            m_center = asPnt3d(rb.resval.rpoint);
        }
        else if (rb.restype == AcDb::kDxfReal) {
            m_innerRadius = rb.resval.rreal;
        }
        else if (rb.restype == AcDb::kDxfInt32) {
            // Нашли количество профилей
            int profCount = rb.resval.rlong;
            for (int i = 0; i < profCount; ++i) {
                RingProfileData p;
                pFiler->readResBuf(&rb); p.id = rb.resval.rlong;
                pFiler->readResBuf(&rb); p.type = rb.resval.rlong;
                pFiler->readResBuf(&rb); p.angle = rb.resval.rreal;
                pFiler->readResBuf(&rb); p.widthScale = rb.resval.rreal;
                pFiler->readResBuf(&rb); p.thickScale = rb.resval.rreal;
                ProfOfRing.push_back(p);
            }
            break; // Выходим из while, профили прочитаны
        }
        else {
            pFiler->pushBackItem();
            break;
        }
    }

    // 2. Читаем камни (следом за профилями)
    if (pFiler->readResBuf(&rb) == Acad::eOk && rb.restype == AcDb::kDxfInt32) {
        int gemCount = rb.resval.rlong;
        for (int i = 0; i < gemCount; ++i) {
            GemData gem;
            pFiler->readResBuf(&rb); gem.stoneId.setFromOldId(rb.resval.rlong);
            pFiler->readResBuf(&rb); gem.angle = rb.resval.rreal;
            pFiler->readResBuf(&rb); gem.attachtype = rb.resval.rlong;
            pFiler->readResBuf(&rb); gem.prongCount = rb.resval.rlong;
            pFiler->readResBuf(&rb); gem.stoneSeatRadius = rb.resval.rreal;
            pFiler->readResBuf(&rb); gem.stoneLength = rb.resval.rreal;
            pFiler->readResBuf(&rb); gem.stoneWidth = rb.resval.rreal;
            pFiler->readResBuf(&rb); gem.stoneHeight = rb.resval.rreal;
            pFiler->readResBuf(&rb); gem.stoneShapeType = (StoneShapeType)rb.resval.rint;
            gems.push_back(gem);
        }
    }

    return pFiler->filerStatus();
}
