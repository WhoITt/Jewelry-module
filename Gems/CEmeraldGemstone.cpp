#include "pch.h"
#include "CEmeraldGemstone.h"

#include <cmath>

Adesk::UInt32 CEmeraldGemstone::kCurrentVersionNumber = 1;

ACRX_DXF_DEFINE_MEMBERS(
    CEmeraldGemstone,
    CJewelryGemstone,
    AcDb::kDHL_CURRENT,
    AcDb::kMReleaseCurrent,
    AcDbProxyEntity::kAllAllowedBits,
    EMERALDGEMSTONE,
    L"VKR_NRX"
);

CEmeraldGemstone::CEmeraldGemstone()
    : CJewelryGemstone()
    , m_length(7.0)
    , m_width(5.0)
    , m_totalDepth(3.5)
    , m_crownHeight(0.0)
    , m_pavilionDepth(0.0)
    , m_girdleThickness(0.0)
    , m_cornerCutPercent(DEFAULT_CORNER_CUT)
    , m_tablePercent(DEFAULT_TABLE_PERCENT)
    , m_crownSteps(3)
    , m_pavilionSteps(3)
{
    calculateDerivedParameters();
}

CEmeraldGemstone::CEmeraldGemstone(
    const AcGePoint3d& center,
    double length,
    double width,
    double totalDepth)
    : CJewelryGemstone(center)
    , m_length(length)
    , m_width(width)
    , m_totalDepth(totalDepth)
    , m_crownHeight(0.0)
    , m_pavilionDepth(0.0)
    , m_girdleThickness(0.0)
    , m_cornerCutPercent(DEFAULT_CORNER_CUT)
    , m_tablePercent(DEFAULT_TABLE_PERCENT)
    , m_crownSteps(3)
    , m_pavilionSteps(3)
{
    calculateDerivedParameters();
}

CEmeraldGemstone::~CEmeraldGemstone()
{
}

Acad::ErrorStatus CEmeraldGemstone::setLength(double length)
{
    assertWriteEnabled();

    if (length <= 0.0)
        return Acad::eInvalidInput;

    m_length = length;
    calculateDerivedParameters();
    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::setWidth(double width)
{
    assertWriteEnabled();

    if (width <= 0.0)
        return Acad::eInvalidInput;

    m_width = width;
    calculateDerivedParameters();
    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::setTotalDepth(double depth)
{
    assertWriteEnabled();

    if (depth <= 0.0)
        return Acad::eInvalidInput;

    m_totalDepth = depth;
    calculateDerivedParameters();
    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::setCornerCut(double percent)
{
    assertWriteEnabled();

    if (percent < 10.0 || percent > 40.0)
        return Acad::eInvalidInput;

    m_cornerCutPercent = percent;
    return Acad::eOk;
}

Nano::ErrorStatus CEmeraldGemstone::setTablePercent(double percent)
{
    assertWriteEnabled();

    if (percent < MIN_TABLE_PERCENT || percent > MAX_TABLE_PERCENT)
        return Nano::eInvalidInput;

    m_tablePercent = percent;
    return Nano::eOk;
}

void CEmeraldGemstone::setTablePercentClamped(double percent)
{
    if (percent < MIN_TABLE_PERCENT)
        percent = MIN_TABLE_PERCENT;
    else if (percent > MAX_TABLE_PERCENT)
        percent = MAX_TABLE_PERCENT;

    m_tablePercent = percent;
}

void CEmeraldGemstone::calculateDerivedParameters()
{
    m_crownHeight = m_totalDepth * (CROWN_HEIGHT_PERCENT / 100.0);
    m_pavilionDepth = m_totalDepth * (PAVILION_DEPTH_PERCENT / 100.0);
    m_girdleThickness = m_totalDepth * (GIRDLE_PERCENT / 100.0);
}

double CEmeraldGemstone::lengthToWidthRatio() const
{
    return (m_width > 0.0) ? (m_length / m_width) : 0.0;
}

double CEmeraldGemstone::depthPercentage() const
{
    return (m_width > 0.0) ? (m_totalDepth / m_width) * 100.0 : 0.0;
}

bool CEmeraldGemstone::isProportionIdeal() const
{
    const double lwRatio = lengthToWidthRatio();
    const double depthPercent = depthPercentage();

    const bool ratioOK = (lwRatio >= 1.30 && lwRatio <= 1.50);
    const bool depthOK = (depthPercent >= 60.0 && depthPercent <= 70.0);

    return ratioOK && depthOK;
}

int CEmeraldGemstone::facetCount() const
{
    assertReadEnabled();
    return 50;
}

double CEmeraldGemstone::volume() const
{
    assertReadEnabled();
    return m_length * m_width * m_totalDepth * 0.82;
}

double CEmeraldGemstone::caratWeight() const
{
    assertReadEnabled();
    return m_length * m_width * m_totalDepth * 0.0092;
}

AcString CEmeraldGemstone::cutName() const
{
    assertReadEnabled();
    return L"Emerald";
}

const wchar_t* CEmeraldGemstone::typeId() const
{
    return L"emerald";
}

CJewelryGemstone::OutlineShape CEmeraldGemstone::outlineShape() const
{
    return kOutlineRect;
}

AcCmColor CEmeraldGemstone::defaultColor() const
{
    AcCmColor color;
    color.setRGB(80, 200, 120);
    return color;
}

void CEmeraldGemstone::getDimensions(double& length, double& width, double& height) const
{
    assertReadEnabled();
    length = m_length;
    width = m_width;
    height = m_totalDepth;
}

Acad::ErrorStatus CEmeraldGemstone::setDimensions(double length, double width, double height)
{
    Acad::ErrorStatus es = setLength(length);
    if (es == Acad::eOk)
        es = setWidth(width);
    if (es == Acad::eOk)
        es = setTotalDepth(height);
    return es;
}

void CEmeraldGemstone::createEmeraldProfile(
    AcGePoint3dArray& points,
    double width,
    double length,
    double z) const
{
    points.setLogicalLength(0);

    const double halfWidth = width / 2.0;
    const double halfLength = length / 2.0;
    const double cornerSize = halfWidth * (m_cornerCutPercent / 100.0);

    // m_center больше не прибавляется — профиль строится вокруг нуля
    points.append(AcGePoint3d(halfLength - cornerSize, halfWidth, z));
    points.append(AcGePoint3d(halfLength, halfWidth - cornerSize, z));
    points.append(AcGePoint3d(halfLength, -halfWidth + cornerSize, z));
    points.append(AcGePoint3d(halfLength - cornerSize, -halfWidth, z));
    points.append(AcGePoint3d(-halfLength + cornerSize, -halfWidth, z));
    points.append(AcGePoint3d(-halfLength, -halfWidth + cornerSize, z));
    points.append(AcGePoint3d(-halfLength, halfWidth - cornerSize, z));
    points.append(AcGePoint3d(-halfLength + cornerSize, halfWidth, z));
}

void CEmeraldGemstone::createTableProfile(AcGePoint3dArray& points) const
{
    const double tableWidth = m_width * (m_tablePercent / 100.0);
    const double tableLength = m_length * (m_tablePercent / 100.0);
    const double tableZ = m_crownHeight; // было m_center.z + m_crownHeight

    createEmeraldProfile(points, tableWidth, tableLength, tableZ);
}

void CEmeraldGemstone::createGirdleProfile(AcGePoint3dArray& points) const
{
    createEmeraldProfile(points, m_width, m_length, 0.0); // было m_center.z
}

void CEmeraldGemstone::buildGemGeometry(
    AcGePoint3dArray& vertices,
    AcGeVector3dArray& normals,
    AcArray<Adesk::Int32>& faceList) const
{
    assertReadEnabled();

    vertices.setLogicalLength(0);
    normals.setLogicalLength(0);
    faceList.setLogicalLength(0);

    const double girdleZ = 0.0;                    // было m_center.z
    const double culetZ = -m_pavilionDepth;        // было m_center.z - m_pavilionDepth

    AcGePoint3dArray tablePoints;
    createTableProfile(tablePoints);

    const int tableStart = vertices.length();
    for (int i = 0; i < tablePoints.length(); ++i)
    {
        vertices.append(tablePoints[i]);
        normals.append(AcGeVector3d(0, 0, 1));
    }

    AcGePoint3dArray girdlePoints;
    createGirdleProfile(girdlePoints);

    const int girdleStart = vertices.length();
    for (int i = 0; i < girdlePoints.length(); ++i)
    {
        vertices.append(girdlePoints[i]);

        AcGeVector3d normal(girdlePoints[i].x, girdlePoints[i].y, 0.0); // от нуля, не от m_center
        normal.normalize();
        normals.append(normal);
    }

    faceList.append(8);
    for (int i = 0; i < 8; ++i)
        faceList.append(tableStart + i);

    for (int i = 0; i < 8; ++i)
    {
        int next = (i + 1) % 8;

        faceList.append(4);
        faceList.append(tableStart + i);
        faceList.append(tableStart + next);
        faceList.append(girdleStart + next);
        faceList.append(girdleStart + i);
    }

    const int culetStart = vertices.length();

    const double culetSize = m_width * 0.05;
    AcGePoint3dArray culetPoints;
    createEmeraldProfile(culetPoints, culetSize, culetSize * (m_length / m_width), culetZ);

    for (int i = 0; i < culetPoints.length(); ++i)
    {
        vertices.append(culetPoints[i]);
        normals.append(AcGeVector3d(0, 0, -1));
    }

    for (int i = 0; i < 8; ++i)
    {
        int next = (i + 1) % 8;

        faceList.append(4);
        faceList.append(girdleStart + i);
        faceList.append(girdleStart + next);
        faceList.append(culetStart + next);
        faceList.append(culetStart + i);
    }

    faceList.append(8);
    for (int i = 0; i < 8; ++i)
        faceList.append(culetStart + i);

    // Тот же доворот ориентации, что у круглого камня
    AcGeMatrix3d align;
    align.setToRotation(-90.0 * M_PI / 180.0, AcGeVector3d::kYAxis, AcGePoint3d::kOrigin);
    for (int i = 0; i < vertices.length(); ++i)
        vertices[i].transformBy(align);
    for (int i = 0; i < normals.length(); ++i)
        normals[i].transformBy(align);
}

Acad::ErrorStatus CEmeraldGemstone::subGetGripPoints(
    AcGePoint3dArray& gripPoints,
    AcDbIntArray& osnapModes,
    AcDbIntArray& geomIds) const
{
    assertReadEnabled();

    const double halfLength = m_length / 2.0;
    const double halfWidth = m_width / 2.0;
    const double tableScale = m_tablePercent / 100.0;

    // локальное смещение -> мировая точка
    auto toWorld = [&](const AcGeVector3d& local) {
        AcGeVector3d v = local;
        v.transformBy(m_xform);   // повернёт линейной частью матрицы
        return m_center + v;
        };

    gripPoints.append(m_center);
    gripPoints.append(toWorld(AcGeVector3d(halfLength, 0.0, 0.0)));
    gripPoints.append(toWorld(AcGeVector3d(0.0, halfWidth, 0.0)));
    gripPoints.append(toWorld(AcGeVector3d(0.0, 0.0, m_crownHeight)));
    gripPoints.append(toWorld(AcGeVector3d(0.0, 0.0, -m_pavilionDepth)));
    gripPoints.append(toWorld(AcGeVector3d(-halfLength, 0.0, 0.0)));
    gripPoints.append(toWorld(AcGeVector3d(0.0, -halfWidth, 0.0)));
    gripPoints.append(toWorld(AcGeVector3d(-halfLength * tableScale, 0.0, m_crownHeight)));
    gripPoints.append(toWorld(AcGeVector3d(halfLength * tableScale, 0.0, m_crownHeight)));
    gripPoints.append(toWorld(AcGeVector3d(0.0, -halfWidth * tableScale, m_crownHeight)));
    gripPoints.append(toWorld(AcGeVector3d(0.0, halfWidth * tableScale, m_crownHeight)));

    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::subMoveGripPointsAt(
    const AcDbIntArray& indices,
    const AcGeVector3d& offset)
{
    assertWriteEnabled();

    // мировой сдвиг -> локальный
    AcGeMatrix3d inv = m_xform;
    if (fabs(inv.det()) < 1e-12)
        return Acad::eInvalidInput;
    inv.invert();

    AcGeVector3d localOffset = offset;
    localOffset.transformBy(inv);

    for (int i = 0; i < indices.length(); ++i)
    {
        switch (indices[i])
        {
        case kGripCenter:
            m_center += offset; // центр — в мировых координатах
            break;

        case kGripLengthPos:
        case kGripLengthNeg:
        {
            const double newLength =
                m_length + (indices[i] == kGripLengthPos ? 2.0 : -2.0) * localOffset.x;
            if (newLength > 1.0)
                m_length = newLength;
            break;
        }

        case kGripWidthPos:
        case kGripWidthNeg:
        {
            const double newWidth =
                m_width + (indices[i] == kGripWidthPos ? 2.0 : -2.0) * localOffset.y;
            if (newWidth > 0.5)
                m_width = newWidth;
            break;
        }

        case kGripCrownTop:
        {
            const double newCrownHeight = m_crownHeight + localOffset.z;
            if (newCrownHeight > 0.1)
            {
                m_totalDepth += newCrownHeight - m_crownHeight;
                m_crownHeight = newCrownHeight;
            }
            break;
        }

        case kGripCulet:
        {
            const double newPavilionDepth = m_pavilionDepth - localOffset.z;
            if (newPavilionDepth > 0.1)
            {
                m_totalDepth += newPavilionDepth - m_pavilionDepth;
                m_pavilionDepth = newPavilionDepth;
            }
            break;
        }

        case kGripTableLengthNeg:
            setTablePercentClamped(m_tablePercent - localOffset.x / m_length * 200.0);
            break;

        case kGripTableLengthPos:
            setTablePercentClamped(m_tablePercent + localOffset.x / m_length * 200.0);
            break;

        case kGripTableWidthNeg:
            setTablePercentClamped(m_tablePercent - localOffset.y / m_width * 200.0);
            break;

        case kGripTableWidthPos:
            setTablePercentClamped(m_tablePercent + localOffset.y / m_width * 200.0);
            break;

        default:
            break;
        }
    }

    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::subGetGeomExtents(AcDbExtents& extents) const
{
    assertReadEnabled();

    AcGePoint3d minPt(
        m_center.x - m_length / 2.0,
        m_center.y - m_width / 2.0,
        m_center.z - m_pavilionDepth);

    AcGePoint3d maxPt(
        m_center.x + m_length / 2.0,
        m_center.y + m_width / 2.0,
        m_center.z + m_crownHeight);

    extents.set(minPt, maxPt);
    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::dwgOutFields(AcDbDwgFiler* pFiler) const
{
    assertReadEnabled();

    Acad::ErrorStatus es = CJewelryGemstone::dwgOutFields(pFiler);
    if (es != Acad::eOk)
        return es;

    pFiler->writeUInt32(kCurrentVersionNumber);
    pFiler->writeDouble(m_length);
    pFiler->writeDouble(m_width);
    pFiler->writeDouble(m_totalDepth);
    pFiler->writeDouble(m_crownHeight);
    pFiler->writeDouble(m_pavilionDepth);
    pFiler->writeDouble(m_cornerCutPercent);
    pFiler->writeDouble(m_tablePercent);

    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::dwgInFields(AcDbDwgFiler* pFiler)
{
    assertWriteEnabled();

    Acad::ErrorStatus es = CJewelryGemstone::dwgInFields(pFiler);
    if (es != Acad::eOk)
        return es;

    Adesk::UInt32 version = 0;
    pFiler->readUInt32(&version);
    if (version > kCurrentVersionNumber)
        return Acad::eMakeMeProxy;

    pFiler->readDouble(&m_length);
    pFiler->readDouble(&m_width);
    pFiler->readDouble(&m_totalDepth);
    pFiler->readDouble(&m_crownHeight);
    pFiler->readDouble(&m_pavilionDepth);
    pFiler->readDouble(&m_cornerCutPercent);
    pFiler->readDouble(&m_tablePercent);

    // Crown height and pavilion depth are kept as stored: the grips change them independently.
    m_girdleThickness = m_totalDepth * (GIRDLE_PERCENT / 100.0);

    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::dxfOutFields(AcDbDxfFiler* pFiler) const
{
    assertReadEnabled();

    Acad::ErrorStatus es = CJewelryGemstone::dxfOutFields(pFiler);
    if (es != Acad::eOk)
        return es;

    pFiler->writeItem(AcDb::kDxfSubclass, L"CEmeraldGemstone");
    pFiler->writeDouble(40, m_length);
    pFiler->writeDouble(41, m_width);
    pFiler->writeDouble(42, m_totalDepth);
    pFiler->writeDouble(43, m_crownHeight);
    pFiler->writeDouble(44, m_pavilionDepth);
    pFiler->writeDouble(45, m_cornerCutPercent);
    pFiler->writeDouble(46, m_tablePercent);

    return Acad::eOk;
}

Acad::ErrorStatus CEmeraldGemstone::dxfInFields(AcDbDxfFiler* pFiler)
{
    assertWriteEnabled();

    Acad::ErrorStatus es = CJewelryGemstone::dxfInFields(pFiler);
    if (es != Acad::eOk)
        return es;

    struct resbuf rb;
    while ((es = pFiler->readResBuf(&rb)) == Acad::eOk)
    {
        switch (rb.restype)
        {
        case AcDb::kDxfSubclass:
            if (wcscmp(rb.resval.rstring, L"CEmeraldGemstone") == 0)
                continue;
            break;
        case 40: m_length = rb.resval.rreal; break;
        case 41: m_width = rb.resval.rreal; break;
        case 42: m_totalDepth = rb.resval.rreal; break;
        case 43: m_crownHeight = rb.resval.rreal; break;
        case 44: m_pavilionDepth = rb.resval.rreal; break;
        case 45: m_cornerCutPercent = rb.resval.rreal; break;
        case 46: m_tablePercent = rb.resval.rreal; break;
        default:
            pFiler->pushBackItem();
            es = Acad::eEndOfFile;
            break;
        }

        if (es == Acad::eEndOfFile)
            break;
    }

    if (es != Acad::eEndOfFile)
        return Acad::eInvalidResBuf;

    calculateDerivedParameters();

    return pFiler->filerStatus();
}
