#include "pch.h"
#include "Profiles/ProfileValidator.h"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <memory>
#include <vector>

namespace vkr {
namespace profile {

namespace {

// Точки пересечения, которые nanoCAD вернул ближе этого к общей вершине соседних
// сегментов, считаются самой вершиной (касательные дуги считаются с погрешностью).
const double kVertexTolerance = 1.0e-5;   // мм

std::wstring fmt(double value, int digits = 3)
{
    wchar_t buf[64] = {};
    swprintf(buf, 64, L"%.*f", digits, value);
    return buf;
}

std::wstring number(size_t index)
{
    return std::to_wstring(index + 1);
}

// Числа приходят и из файлов: NaN и бесконечности в nanoCAD передавать нельзя.
bool checkNumbers(const Profile& p, ValidationReport& r)
{
    bool ok = true;
    auto finite = [](const AcGePoint2d& v) { return std::isfinite(v.x) && std::isfinite(v.y); };
    if (!finite(p.anchor))
    {
        r.error("NOT_FINITE", L"Координаты базовой точки заданы неверно (NaN или бесконечность).");
        ok = false;
    }

    for (size_t ci = 0; ci < p.contours.size(); ++ci)
    {
        const Contour& c = p.contours[ci];
        for (size_t si = 0; si < c.vertices.size(); ++si)
        {
            const Vertex& v = c.vertices[si];
            if (!finite(v.pt) || !std::isfinite(v.bulge))
            {
                r.error("NOT_FINITE",
                    L"В сегменте " + number(si) + L" есть неверные числа (NaN или бесконечность).",
                    static_cast<int>(ci), static_cast<int>(si));
                ok = false;
                break;
            }
            // |bulge| > 1000 — дуга почти в полный круг с почти нулевой хордой.
            if (std::fabs(v.bulge) > 1000.0)
            {
                r.error("BAD_ARC", L"Дуга в сегменте " + number(si) + L" вырождена.",
                    static_cast<int>(ci), static_cast<int>(si));
                ok = false;
            }
        }
    }
    return ok;
}

// Один внешний контур, в каждом контуре не меньше двух сегментов ненулевой длины.
bool checkStructure(const Profile& p, const ValidationContext& ctx, ValidationReport& r)
{
    bool ok = true;
    int outerCount = 0;
    for (size_t ci = 0; ci < p.contours.size(); ++ci)
    {
        const Contour& c = p.contours[ci];
        if (c.role == ContourRole::Outer)
            ++outerCount;
        const size_t n = c.vertices.size();
        if (n < 2)
        {
            r.error("TOO_FEW_SEGMENTS", L"Контур должен состоять минимум из двух сегментов.", static_cast<int>(ci));
            ok = false;
            continue;
        }
        for (size_t si = 0; si < n; ++si)
        {
            if (c.vertices[si].pt.distanceTo(c.vertices[(si + 1) % n].pt) <= ctx.tolerance)
            {
                r.error("DEGENERATE_SEGMENT", L"Сегмент " + number(si) + L" нулевой длины.",
                    static_cast<int>(ci), static_cast<int>(si));
                ok = false;
            }
        }
    }
    if (outerCount == 0)
    {
        r.error("NO_OUTER", L"В профиле нет внешнего контура.");
        ok = false;
    }
    else if (outerCount > 1)
    {
        r.error("MULTIPLE_OUTER", L"Поддерживается только один внешний контур.");
        ok = false;
    }
    return ok;
}

// Самопересечения ищет nanoCAD: полилиния разбивается на отрезки и дуги (explode),
// для каждой пары считаются точки пересечения (intersectWith). Сегменты могут
// встречаться только в общей вершине, и каждая вершина — ровно у двух сегментов.
void checkSelfIntersection(const Contour& c, int ci, ValidationReport& r)
{
    std::unique_ptr<AcDbPolyline> pl = geometry::makePolyline(c);
    AcDbVoidPtrArray pieces;
    if (pl->explode(pieces) != Acad::eOk)
        return;   // ошибку покажет построение области

    std::vector<const AcDbCurve*> curves;
    std::vector<AcGePoint3d> ends;   // по два конца на сегмент: [2i] — начало, [2i+1] — конец
    for (int i = 0; i < pieces.length(); ++i)
    {
        const AcDbCurve* curve = AcDbCurve::cast(static_cast<AcDbEntity*>(pieces[i]));
        AcGePoint3d a;
        AcGePoint3d b;
        if (curve == nullptr || curve->getStartPoint(a) != Acad::eOk || curve->getEndPoint(b) != Acad::eOk)
            continue;
        curves.push_back(curve);
        ends.push_back(a);
        ends.push_back(b);
    }

    auto coincide = [](const AcGePoint3d& a, const AcGePoint3d& b) { return a.distanceTo(b) <= kVertexTolerance; };
    auto isEndOf = [&](const AcGePoint3d& q, size_t i) { return coincide(q, ends[2 * i]) || coincide(q, ends[2 * i + 1]); };

    bool found = false;
    for (size_t i = 0; i < curves.size() && !found; ++i)
    {
        for (size_t j = i + 1; j < curves.size() && !found; ++j)
        {
            AcGePoint3dArray points;
            if (curves[i]->intersectWith(curves[j], AcDb::kOnBothOperands, points) != Acad::eOk)
                continue;
            for (int k = 0; k < points.length(); ++k)
            {
                const AcGePoint3d& q = points[k];
                if (isEndOf(q, i) && isEndOf(q, j))
                    continue;   // общая вершина соседних сегментов
                r.error("SELF_INTERSECTION",
                    L"Контур пересекает сам себя около точки (" + fmt(q.x) + L"; " + fmt(q.y) + L").", ci);
                found = true;
                break;
            }
        }
    }

    // Контур дважды проходит через одну вершину (касается сам себя).
    for (size_t e = 0; e < ends.size() && !found; ++e)
    {
        int count = 0;
        for (const AcGePoint3d& other : ends)
        {
            if (coincide(ends[e], other))
                ++count;
        }
        if (count > 2)
        {
            r.error("SELF_INTERSECTION",
                L"Контур касается сам себя в точке (" + fmt(ends[e].x) + L"; " + fmt(ends[e].y) + L").", ci);
            found = true;
        }
    }

    for (int i = 0; i < pieces.length(); ++i)
        delete static_cast<AcDbEntity*>(pieces[i]);
}

// Размер профиля: слишком маленький или большой — скорее всего, не те единицы чертежа.
void checkSize(const Profile& p, const SectionProps& s, const ValidationContext& ctx, ValidationReport& r)
{
    const double w = s.width() * ctx.scale;
    const double t = s.thickness() * ctx.scale;
    const double maxDim = (std::max)(w, t);
    if (maxDim < ctx.minSize || maxDim > ctx.maxSize)
    {
        r.warning("SIZE_SUSPICIOUS",
            L"Размер профиля " + fmt(w, 2) + L" × " + fmt(t, 2) +
                L" мм выглядит необычно. Проверьте единицы чертежа.");
    }
    if (p.features.minWall > 0.0 && (std::min)(w, t) < p.features.minWall)
    {
        r.warning("THIN_WALL",
            L"Профиль тоньше минимальной стенки " + fmt(p.features.minWall, 2) + L" мм.");
    }
}

// Базовая точка и ось кольца.
void checkAnchor(const Profile& p, const SectionProps& s, const ValidationContext& ctx, ValidationReport& r)
{
    const double margin = 1.0;
    if (p.anchor.x < s.low.x - margin || p.anchor.x > s.high.x + margin ||
        p.anchor.y < s.low.y - margin || p.anchor.y > s.high.y + margin)
    {
        r.warning("ANCHOR_FAR", L"Базовая точка далеко от контура профиля.");
    }

    // Базовая точка должна лежать на внутренней стороне, иначе диаметр кольца
    // разойдётся с заданным.
    const double offset = (p.anchor.x - s.low.x) * ctx.scale;
    if (std::fabs(offset) > 0.01)
    {
        const std::wstring where = offset > 0.0 ? L"выше" : L"ниже";
        std::wstring text = L"Базовая точка " + where + L" внутренней стороны профиля на " +
                            fmt(std::fabs(offset), 2) + L" мм: ";
        if (ctx.axisDistance > 0.0)
        {
            text += L"внутренний диаметр будет " + fmt(2.0 * (ctx.axisDistance - offset), 2) +
                    L" мм вместо " + fmt(2.0 * ctx.axisDistance, 2) + L" мм.";
        }
        else
        {
            text += offset > 0.0 ? L"кольцо получится меньше заданного размера."
                                 : L"кольцо получится больше заданного размера.";
        }
        r.warning("ANCHOR_NOT_INNER", text);
    }

    if (ctx.axisDistance > 0.0)
    {
        // Ближайшая к оси точка профиля после размещения.
        const double nearest = ctx.axisDistance + (s.low.x - p.anchor.x) * ctx.scale;
        if (nearest <= ctx.minFeature)
        {
            r.error("CROSSES_AXIS",
                L"Профиль заходит за ось вращения: уменьшите профиль или увеличьте размер кольца.");
        }
    }
}

} // namespace

bool ValidationReport::ok() const
{
    for (const Issue& i : issues)
    {
        if (i.severity == Severity::Error)
            return false;
    }
    return true;
}

bool ValidationReport::hasCode(const std::string& code) const
{
    for (const Issue& i : issues)
    {
        if (i.code == code)
            return true;
    }
    return false;
}

void ValidationReport::error(const std::string& code, const std::wstring& message, int contour, int segment)
{
    Issue i;
    i.severity = Severity::Error;
    i.code = code;
    i.message = message;
    i.contour = contour;
    i.segment = segment;
    issues.push_back(i);
}

void ValidationReport::warning(const std::string& code, const std::wstring& message, int contour, int segment)
{
    Issue i;
    i.severity = Severity::Warning;
    i.code = code;
    i.message = message;
    i.contour = contour;
    i.segment = segment;
    issues.push_back(i);
}

void ValidationReport::merge(const ValidationReport& other)
{
    issues.insert(issues.end(), other.issues.begin(), other.issues.end());
}

ValidationReport validateProfile(const Profile& p, const ValidationContext& ctx, SectionProps* props)
{
    ValidationReport r;
    // Без корректных чисел и структуры объекты nanoCAD строить нельзя.
    const bool numbersOk = checkNumbers(p, r);
    if (!numbersOk || !checkStructure(p, ctx, r))
        return r;

    // Каждый контур отдельно: так понятно, какой из них не годится.
    double outerArea = 0.0;
    double holesArea = 0.0;
    for (size_t ci = 0; ci < p.contours.size(); ++ci)
    {
        const Contour& c = p.contours[ci];
        const size_t before = r.issues.size();
        checkSelfIntersection(c, static_cast<int>(ci), r);
        if (r.issues.size() != before)
            continue;   // причина уже названа

        std::wstring error;
        std::unique_ptr<AcDbRegion> region = geometry::makeContourRegion(c, error);
        double area = 0.0;
        if (!region || region->getArea(area) != Acad::eOk)
        {
            const std::wstring prefix = p.contours.size() > 1 ? L"Контур " + number(ci) + L": " : L"";
            r.error("REGION_FAILED", prefix + error, static_cast<int>(ci));
            continue;
        }
        (c.role == ContourRole::Outer ? outerArea : holesArea) += area;
    }
    if (!r.ok())
        return r;

    // Вся область: внешний контур минус отверстия. Если отверстие выходит наружу
    // или задевает другое, площадь не сойдётся с суммой площадей контуров.
    SectionProps s;
    std::wstring error;
    if (!geometry::measure(p, s, &error))
    {
        r.error("REGION_FAILED", error);
        return r;
    }
    if (holesArea > 0.0 && std::fabs(s.area - (outerArea - holesArea)) > 1.0e-6 * outerArea + 1.0e-9)
        r.error("HOLES_INVALID", L"Отверстие выходит за внешний контур или пересекает другое отверстие.");
    if (s.area <= 1.0e-8)
        r.error("ZERO_AREA", L"Площадь профиля равна нулю.");
    if (props != nullptr)
        *props = s;

    checkSize(p, s, ctx, r);
    checkAnchor(p, s, ctx, r);
    return r;
}

} // namespace profile
} // namespace vkr
