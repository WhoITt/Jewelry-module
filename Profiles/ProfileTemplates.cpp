#include "pch.h"
#include "Profiles/ProfileTemplates.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace vkr {
namespace profile {

const char* const kParamWidth = "width";
const char* const kParamThickness = "thickness";

namespace {

double readParam(const std::map<std::string, double>& params, const ParamDef& def)
{
    double value = def.defaultValue;
    auto it = params.find(def.key);
    if (it != params.end())
        value = it->second;
    return (std::max)(def.minValue, (std::min)(def.maxValue, value));
}

// Вершина контура: точка и bulge сегмента до следующей вершины (0 — отрезок).
void add(Contour& c, double u, double v, double bulge = 0.0)
{
    c.vertices.push_back(Vertex(u, v, bulge));
}

class TemplateBase : public IProfileTemplate
{
public:
    std::vector<ParamDef> parameters() const override
    {
        return {
            { kParamWidth, L"Ширина (вдоль пальца), мм", 3.0, 1.0, 12.0 },
            { kParamThickness, L"Толщина (радиально), мм", 1.8, 0.8, 6.0 }
        };
    }

    Profile generate(const std::map<std::string, double>& params) const override
    {
        const std::vector<ParamDef> defs = parameters();
        std::map<std::string, double> actual;
        for (const ParamDef& d : defs)
            actual[d.key] = readParam(params, d);

        Profile p;
        p.id = builtinProfileId(id());
        p.name = displayName();
        p.category = "shank";
        p.author = L"VKR_NRX";
        p.source.kind = "template";
        p.source.templateId = id();
        p.source.templateVersion = version();
        p.source.params = actual;

        Contour outer;
        outer.role = ContourRole::Outer;
        build(actual[kParamWidth], actual[kParamThickness], outer, p);
        p.contours.push_back(outer);
        p.anchor = AcGePoint2d(0.0, 0.0);
        return p;
    }

protected:
    // Строит внешний контур (против часовой стрелки) с базовой точкой в (0,0).
    virtual void build(double width, double thickness, Contour& c, Profile& p) const = 0;
};

// Полукруглая шинка: плоская внутренняя сторона, снаружи дуга окружности.
// Если толщина больше половины ширины — прямые бока и полуокружность сверху.
class HalfRoundTemplate : public TemplateBase
{
public:
    std::string id() const override { return "half-round"; }
    std::wstring displayName() const override { return L"Полукруглый"; }

protected:
    void build(double W, double T, Contour& c, Profile& p) const override
    {
        const double h = W * 0.5;
        if (T <= h + 1.0e-9)
        {
            add(c, 0.0, -h, 2.0 * T / W);
            add(c, 0.0, h);
        }
        else
        {
            const double s = T - h;
            add(c, 0.0, -h);
            add(c, s, -h, 1.0);
            add(c, s, h);
            add(c, 0.0, h);
        }
        p.description = L"Плоская внутренняя сторона, снаружи дуга окружности.";
        p.namedPoints["seatTop"] = AcGePoint2d(T, 0.0);
    }
};

// Плоская шинка: прямоугольник со скруглёнными углами.
class FlatTemplate : public TemplateBase
{
public:
    std::string id() const override { return "flat"; }
    std::wstring displayName() const override { return L"Плоский"; }

protected:
    void build(double W, double T, Contour& c, Profile& p) const override
    {
        const double h = W * 0.5;
        double r = (std::max)(0.04, (std::min)(0.18, (std::min)(W, T) * 0.08));
        r = (std::min)(r, (std::min)(W, T) * 0.45);
        const double q = std::tan(kPi / 8.0);  // скругление на 90 градусов

        add(c, r, -h);
        add(c, T - r, -h, q);
        add(c, T, -h + r);
        add(c, T, h - r, q);
        add(c, T - r, h);
        add(c, r, h, q);
        add(c, 0.0, h - r);
        add(c, 0.0, -h + r, q);
        p.description = L"Прямоугольное сечение со скруглёнными углами.";
        p.namedPoints["seatTop"] = AcGePoint2d(T, 0.0);
    }
};

// Овальная шинка: овал из четырёх дуг (касательные друг к другу), близкий к эллипсу.
class ComfortTemplate : public TemplateBase
{
public:
    std::string id() const override { return "comfort"; }
    std::wstring displayName() const override { return L"Овальный"; }

protected:
    void build(double W, double T, Contour& c, Profile& p) const override
    {
        const double a = T * 0.5;   // полуось вдоль U
        const double b = W * 0.5;   // полуось вдоль V
        const double centerU = a;
        const double centerV = 0.0;

        if (std::fabs(a - b) <= 1.0e-9 * (std::max)(a, b))
        {
            add(c, a, -a, 1.0);
            add(c, a, a, 1.0);
        }
        else
        {
            const bool majorU = a > b;
            const double M = (std::max)(a, b);
            const double m = (std::min)(a, b);
            const double r1 = m * m / M;
            const double r2 = ((M - r1) * (M - r1) + m * m - r1 * r1) / (2.0 * (m - r1));

            // Локальные координаты: x — вдоль большой оси. Центры малой (c1) и большой (c2)
            // дуг, точка их касания t1 лежит на линии центров.
            const double c1x = M - r1;
            const double c1y = 0.0;
            const double c2x = 0.0;
            const double c2y = -(r2 - m);
            double dx = c1x - c2x;
            double dy = c1y - c2y;
            const double inv = 1.0 / std::sqrt(dx * dx + dy * dy);
            dx = dx * inv;
            dy = dy * inv;
            const double t1x = c1x + dx * r1;
            const double t1y = c1y + dy * r1;
            const double thetaSmall = 2.0 * std::atan2(dy, dx);
            const double thetaLarge = kPi - thetaSmall;
            const double bs = std::tan(thetaSmall / 4.0);
            const double bl = std::tan(thetaLarge / 4.0);

            auto vertexAt = [&](double x, double y, double bulge)
            {
                if (majorU)
                    add(c, centerU + x, centerV + y, bulge);
                else
                    add(c, centerU - y, centerV + x, bulge);
            };
            vertexAt(t1x, -t1y, bs);    // q4 -> q1, малая дуга
            vertexAt(t1x, t1y, bl);     // q1 -> q2, большая дуга
            vertexAt(-t1x, t1y, bs);    // q2 -> q3
            vertexAt(-t1x, -t1y, bl);   // q3 -> q4
        }
        p.description = L"Скругление внутри и снаружи, удобная посадка на палец.";
        p.namedPoints["seatTop"] = AcGePoint2d(T, 0.0);
    }
};

// Вогнутая шинка: наружная сторона вогнута дугой (глубина 28% толщины, как в RING).
class ConcaveTemplate : public TemplateBase
{
public:
    std::string id() const override { return "concave"; }
    std::wstring displayName() const override { return L"Вогнутый"; }

protected:
    void build(double W, double T, Contour& c, Profile& p) const override
    {
        const double h = W * 0.5;
        const double depth = T * 0.28;
        add(c, 0.0, -h);
        add(c, T, -h, -2.0 * depth / W);
        add(c, T, h);
        add(c, 0.0, h);
        p.description = L"Наружная сторона вогнута. Камень сверху не ставится.";
        p.features.allowsSetting = false;
    }
};

} // namespace

const std::vector<std::unique_ptr<IProfileTemplate>>& builtinTemplates()
{
    static const std::vector<std::unique_ptr<IProfileTemplate>> templates = []()
    {
        std::vector<std::unique_ptr<IProfileTemplate>> list;
        list.emplace_back(new HalfRoundTemplate());
        list.emplace_back(new FlatTemplate());
        list.emplace_back(new ComfortTemplate());
        list.emplace_back(new ConcaveTemplate());
        return list;
    }();
    return templates;
}

const IProfileTemplate* findTemplate(const std::string& id)
{
    for (const auto& t : builtinTemplates())
    {
        if (t->id() == id)
            return t.get();
    }
    return nullptr;
}

std::string builtinProfileId(const std::string& templateId)
{
    return "builtin:" + templateId;
}

bool regenerateFromTemplate(const Profile& source, double width, double thickness, Profile& out)
{
    if (source.source.kind != "template")
        return false;
    const IProfileTemplate* t = findTemplate(source.source.templateId);
    if (t == nullptr)
        return false;
    // 0 — профиль сохранён до появления версий шаблонов: считаем текущей.
    if (source.source.templateVersion != 0 && source.source.templateVersion != t->version())
        return false;

    std::map<std::string, double> params = source.source.params;
    if (width > 0.0)
        params[kParamWidth] = width;
    if (thickness > 0.0)
        params[kParamThickness] = thickness;

    out = t->generate(params);
    out.id = source.id;
    out.name = source.name;
    out.revision = source.revision;
    out.tags = source.tags;
    return true;
}

Profile sizeProfile(const Profile& source, double width, double thickness, std::wstring* note)
{
    Profile out;
    if (!regenerateFromTemplate(source, width, thickness, out))
    {
        if (note != nullptr && source.source.kind == "template")
        {
            *note = L"Шаблон профиля изменился с момента сохранения — профиль масштабирован "
                    L"равномерно по сохранённой геометрии.";
        }
        out = source;

        // Габарит считает nanoCAD (полилиния внешнего контура).
        AcGePoint2d low;
        AcGePoint2d high;
        double k = 1.0;
        if (geometry::extents(source, low, high))
        {
            const double w = high.y - low.y;
            const double t = high.x - low.x;
            if (width > 0.0 && w > 0.0)
                k = width / w;
            else if (thickness > 0.0 && t > 0.0)
                k = thickness / t;

            if (note != nullptr && width > 0.0 && thickness > 0.0 && std::fabs(t * k - thickness) > 1.0e-6)
            {
                wchar_t buf[160] = {};
                swprintf(buf, 160, L"Нарисованный профиль масштабируется равномерно: толщина будет %.2f мм.",
                    t * k);
                *note = buf;
            }
        }
        geometry::scaleUniform(out, k);
    }
    geometry::moveAnchorToOrigin(out);
    return out;
}

} // namespace profile
} // namespace vkr
