#include "pch.h"
#include "Profiles/ProfileModel.h"

#include "Cad/CadUtils.h"

#include <cmath>

namespace vkr {
namespace profile {

namespace {

const double kBulgeEps = 1.0e-12;
const double kClosureTolerance = 1.0e-6;   // мм: последняя вершина совпала с первой

void deleteEntities(AcDbVoidPtrArray& objects)
{
    for (int i = 0; i < objects.length(); ++i)
        delete static_cast<AcDbEntity*>(objects[i]);
    objects.setLogicalLength(0);
}

// Ровно одна область из набора кривых (AcDbRegion::createFromCurves).
// Несколько областей или ни одной — контур не замкнут или пересекает сам себя.
Acad::ErrorStatus singleRegion(const AcDbVoidPtrArray& curves, std::unique_ptr<AcDbRegion>& out)
{
    AcDbVoidPtrArray regions;
    const Acad::ErrorStatus es = AcDbRegion::createFromCurves(curves, regions);
    if (es != Acad::eOk || regions.length() != 1)
    {
        deleteEntities(regions);
        return es != Acad::eOk ? es : Acad::eInvalidInput;
    }
    out.reset(static_cast<AcDbRegion*>(regions[0]));
    return Acad::eOk;
}

} // namespace

bool Vertex::isArc() const
{
    return std::fabs(bulge) > kBulgeEps;
}

const Contour* Profile::outer() const
{
    for (const Contour& c : contours)
    {
        if (c.role == ContourRole::Outer)
            return &c;
    }
    return nullptr;
}

bool Profile::isBuiltin() const
{
    return id.compare(0, 8, "builtin:") == 0;
}

namespace geometry {

std::unique_ptr<AcDbPolyline> makePolyline(const Contour& c)
{
    const unsigned int count = static_cast<unsigned int>(c.vertices.size());
    std::unique_ptr<AcDbPolyline> pl(new AcDbPolyline(count));
    for (unsigned int i = 0; i < count; ++i)
    {
        const Vertex& v = c.vertices[i];
        pl->addVertexAt(i, v.pt, v.isArc() ? v.bulge : 0.0);
    }
    pl->setClosed(Adesk::kTrue);
    return pl;
}

bool contourFromPolyline(const AcDbPolyline& pl, Contour& out, std::wstring& error)
{
    AcGeVector3d normal = pl.normal();
    if (normal.length() < 1.0e-12)
    {
        error = L"У полилинии не задана нормаль.";
        return false;
    }
    normal.normalize();
    if (std::fabs(std::fabs(normal.z) - 1.0) > 1.0e-6)
    {
        error = L"Контур не лежит в плоскости профиля (плоскость XY текущей ПСК).";
        return false;
    }
    // Если полилиния смотрит в -Z, её дуги со стороны +Z идут в обратную сторону.
    const double sign = normal.z > 0.0 ? 1.0 : -1.0;

    std::vector<Vertex> vertices;
    const unsigned int count = pl.numVerts();
    for (unsigned int i = 0; i < count; ++i)
    {
        AcGePoint3d pt;
        double bulge = 0.0;
        if (pl.getPointAt(i, pt) != Acad::eOk || pl.getBulgeAt(i, bulge) != Acad::eOk)
        {
            error = L"Не удалось прочитать вершину полилинии.";
            return false;
        }
        vertices.push_back(Vertex(pt.x, pt.y, bulge * sign));
    }

    bool closed = pl.isClosed() == Adesk::kTrue;
    if (!closed && vertices.size() > 2 &&
        vertices.front().pt.distanceTo(vertices.back().pt) <= kClosureTolerance)
    {
        vertices.pop_back();
        closed = true;
    }
    if (!closed)
    {
        error = L"Полилиния не замкнута. Замкните её (свойство «Замкнуто») и повторите.";
        return false;
    }
    if (vertices.size() < 2)
    {
        error = L"В полилинии слишком мало вершин.";
        return false;
    }
    out.vertices = vertices;
    return true;
}

std::unique_ptr<AcDbRegion> makeContourRegion(const Contour& c, std::wstring& error)
{
    std::unique_ptr<AcDbPolyline> pl = makePolyline(c);
    AcDbVoidPtrArray curves;
    curves.append(pl.get());
    std::unique_ptr<AcDbRegion> region;
    Acad::ErrorStatus es = singleRegion(curves, region);
    if (es == Acad::eOk)
        return region;

    // Запасной путь: отрезки и дуги, на которые полилинию разбивает сам nanoCAD.
    AcDbVoidPtrArray pieces;
    if (pl->explode(pieces) == Acad::eOk && pieces.length() > 0)
        es = singleRegion(pieces, region);
    deleteEntities(pieces);
    if (region)
        return region;

    error = L"nanoCAD не смог построить область по контуру: контур не замкнут, вырожден или "
            L"пересекает сам себя (" + cad::errorText(es) + L").";
    return nullptr;
}

std::unique_ptr<AcDbRegion> makeRegion(const Profile& p, std::wstring& error)
{
    const Contour* outer = p.outer();
    if (outer == nullptr)
    {
        error = L"В профиле нет внешнего контура.";
        return nullptr;
    }

    std::unique_ptr<AcDbRegion> result = makeContourRegion(*outer, error);
    if (!result)
        return nullptr;

    for (const Contour& c : p.contours)
    {
        if (c.role != ContourRole::Hole)
            continue;
        std::unique_ptr<AcDbRegion> hole = makeContourRegion(c, error);
        if (!hole)
            return nullptr;
        const Acad::ErrorStatus es = result->booleanOper(AcDb::kBoolSubtract, hole.get());
        if (es != Acad::eOk)
        {
            error = L"Не удалось вырезать отверстие профиля (" + cad::errorText(es) + L").";
            return nullptr;
        }
    }
    return result;
}

bool regionProps(const AcDbRegion& region, SectionProps& out)
{
    double perimeter = 0.0;
    double area = 0.0;
    double momInertia[2] = { 0.0, 0.0 };
    double prodInertia = 0.0;
    double prinMoments[2] = { 0.0, 0.0 };
    double radiiGyration[2] = { 0.0, 0.0 };
    AcGeVector2d prinAxes[2];
    AcGePoint2d centroid;
    AcGePoint2d low;
    AcGePoint2d high;
    const Acad::ErrorStatus es = region.getAreaProp(AcGePoint3d::kOrigin, AcGeVector3d::kXAxis,
        AcGeVector3d::kYAxis, perimeter, area, centroid, momInertia, prodInertia, prinMoments, prinAxes,
        radiiGyration, low, high);
    if (es != Acad::eOk)
        return false;

    out.area = area;
    out.perimeter = perimeter;
    out.centroid = centroid;
    out.low = low;
    out.high = high;
    return true;
}

bool extents(const Profile& p, AcGePoint2d& low, AcGePoint2d& high)
{
    const Contour* outer = p.outer();
    if (outer == nullptr || outer->vertices.empty())
        return false;

    std::unique_ptr<AcDbPolyline> pl = makePolyline(*outer);
    AcDbExtents ext;
    if (pl->getGeomExtents(ext) != Acad::eOk)
        return false;
    const AcGePoint3d mn = ext.minPoint();
    const AcGePoint3d mx = ext.maxPoint();
    low = AcGePoint2d(mn.x, mn.y);
    high = AcGePoint2d(mx.x, mx.y);
    return true;
}

bool measure(const Profile& p, SectionProps& out, std::wstring* error)
{
    std::wstring text;
    std::unique_ptr<AcDbRegion> region = makeRegion(p, text);
    if (!region || !regionProps(*region, out))
    {
        if (error != nullptr)
            *error = text.empty() ? L"nanoCAD не смог посчитать свойства области профиля." : text;
        return false;
    }
    // Габарит берём у полилинии: для дуг он точный. Габарит области — запасной.
    AcGePoint2d low;
    AcGePoint2d high;
    if (extents(p, low, high))
    {
        out.low = low;
        out.high = high;
    }
    return true;
}

void transform(Profile& p, const AcGeMatrix3d& m)
{
    // Зеркало меняет направление обхода, и дуги поворачивают в другую сторону.
    const double det = m.entry[0][0] * m.entry[1][1] - m.entry[0][1] * m.entry[1][0];
    const double bulgeSign = det < 0.0 ? -1.0 : 1.0;
    auto apply = [&m](AcGePoint2d& pt)
    {
        AcGePoint3d q(pt.x, pt.y, 0.0);
        q.transformBy(m);
        pt = AcGePoint2d(q.x, q.y);
    };

    for (Contour& c : p.contours)
    {
        for (Vertex& v : c.vertices)
        {
            apply(v.pt);
            v.bulge *= bulgeSign;
        }
    }
    apply(p.anchor);
    for (auto& kv : p.namedPoints)
        apply(kv.second);
}

void scaleUniform(Profile& p, double k)
{
    if (k > 0.0 && std::fabs(k - 1.0) > 1.0e-12)
        transform(p, AcGeMatrix3d::scaling(k));
}

void moveAnchorToOrigin(Profile& p)
{
    transform(p, AcGeMatrix3d::translation(AcGeVector3d(-p.anchor.x, -p.anchor.y, 0.0)));
    p.anchor = AcGePoint2d(0.0, 0.0);
}

AcGePoint2d defaultAnchor(const AcGePoint2d& low, const AcGePoint2d& high)
{
    return AcGePoint2d(low.x, (low.y + high.y) * 0.5);
}

bool sameShape(const Profile& a, const Profile& b, double tolerance)
{
    if (a.contours.size() != b.contours.size())
        return false;

    Profile pa = a;
    Profile pb = b;
    moveAnchorToOrigin(pa);
    moveAnchorToOrigin(pb);

    auto same = [tolerance](const Contour& x, const Contour& y)
    {
        if (x.role != y.role || x.vertices.size() != y.vertices.size())
            return false;
        for (size_t i = 0; i < x.vertices.size(); ++i)
        {
            if (x.vertices[i].pt.distanceTo(y.vertices[i].pt) > tolerance ||
                std::fabs(x.vertices[i].bulge - y.vertices[i].bulge) > tolerance)
            {
                return false;
            }
        }
        return true;
    };

    std::vector<bool> used(pb.contours.size(), false);
    for (const Contour& ca : pa.contours)
    {
        bool found = false;
        for (size_t j = 0; j < pb.contours.size() && !found; ++j)
        {
            if (!used[j] && same(ca, pb.contours[j]))
            {
                used[j] = true;
                found = true;
            }
        }
        if (!found)
            return false;
    }
    return true;
}

} // namespace geometry

} // namespace profile
} // namespace vkr
