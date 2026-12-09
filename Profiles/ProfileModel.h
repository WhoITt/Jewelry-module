#pragma once

// Профиль сечения шинки кольца.
//
// Контур хранится так же, как его хранит сам nanoCAD в LWPOLYLINE: вершины и bulge.
// Вся геометрия считается штатными объектами SDK, собственных формул для дуг,
// площадей и пересечений здесь нет:
//   контур           -> AcDbPolyline                 (makePolyline);
//   область профиля  -> AcDbRegion                   (makeRegion: внешний контур минус отверстия);
//   площадь, центр тяжести, периметр -> AcDbRegion::getAreaProp;
//   габарит          -> AcDbPolyline::getGeomExtents (точный и для дуг);
//   сдвиг и масштаб  -> AcGeMatrix3d.
//
// Система координат профиля — плоскость XY:
//   X (U) — радиально наружу от пальца (толщина шинки), мм;
//   Y (V) — вдоль оси пальца (ширина шинки), мм.
// Базовая точка (anchor) ложится на траекторию. По умолчанию это середина внутренней
// стороны, тогда траектория — окружность внутреннего диаметра кольца.

#include "arxHeaders.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace vkr {
namespace profile {

const double kPi = 3.14159265358979323846;

// Вершина LWPOLYLINE: точка и bulge сегмента, который из неё выходит.
// bulge = tan(угол дуги / 4): 0 — отрезок, > 0 — дуга против часовой стрелки.
struct Vertex
{
    AcGePoint2d pt;
    double bulge = 0.0;

    Vertex() = default;
    Vertex(double x, double y, double b = 0.0) : pt(x, y), bulge(b) {}

    bool isArc() const;
};

enum class ContourRole
{
    Outer,
    Hole
};

// Замкнутый контур: данные одной замкнутой полилинии.
struct Contour
{
    ContourRole role = ContourRole::Outer;
    std::vector<Vertex> vertices;
};

struct ProfileFeatures
{
    bool allowsSetting = true;  // можно ли ставить камень сверху
    bool symmetricV = true;
    double minWall = 0.0;       // мм, 0 — не проверять
};

// Откуда профиль: шаблон с параметрами или нарисованный вручную.
struct ProfileSource
{
    std::string kind = "drawn";         // "template" | "drawn" | "import"
    std::string templateId;             // для kind == "template"
    int templateVersion = 0;            // версия кода шаблона; другая — пересоздавать нельзя
    std::map<std::string, double> params;
};

struct Profile
{
    std::string id;                     // UUID или "builtin:<шаблон>"
    int schemaVersion = 1;
    int revision = 1;
    std::wstring name;
    std::wstring description;
    std::string category = "shank";
    std::wstring author;
    std::vector<std::wstring> tags;
    std::string createdUtc;             // ISO 8601
    std::string modifiedUtc;

    std::vector<Contour> contours;      // один внешний, остальные — отверстия
    AcGePoint2d anchor;
    ProfileSource source;
    ProfileFeatures features;
    std::map<std::string, AcGePoint2d> namedPoints;  // например, "seatTop"
    std::string contentHash;            // заполняет библиотека при сохранении

    const Contour* outer() const;
    bool isBuiltin() const;
};

// Ссылка на профиль из описания кольца. По хешу находится именно та геометрия,
// по которой кольцо строили, даже если в библиотеке профиль уже изменился.
struct ProfileRef
{
    std::string id;
    int revision = 0;
    std::string contentHash;
};

// Что nanoCAD посчитал по области профиля, в осях профиля, мм.
struct SectionProps
{
    double area = 0.0;          // мм², внешний контур минус отверстия
    double perimeter = 0.0;     // мм
    AcGePoint2d centroid;       // центр тяжести сечения
    AcGePoint2d low;            // габарит: минимум
    AcGePoint2d high;           //          максимум

    double thickness() const { return high.x - low.x; }   // вдоль U
    double width() const { return high.y - low.y; }       // вдоль V
};

namespace geometry {

// Замкнутая полилиния контура в плоскости XY (объект вне базы).
std::unique_ptr<AcDbPolyline> makePolyline(const Contour& c);

// Контур по полилинии, уже переведённой в оси профиля. Нормаль полилинии должна
// смотреть по ±Z; при -Z дуги читаются так, как их видно со стороны +Z.
// Последняя вершина, совпавшая с первой, считается замыканием.
bool contourFromPolyline(const AcDbPolyline& pl, Contour& out, std::wstring& error);

// Область одного контура и всего профиля (объекты вне базы). nullptr — ошибка в error.
std::unique_ptr<AcDbRegion> makeContourRegion(const Contour& c, std::wstring& error);
std::unique_ptr<AcDbRegion> makeRegion(const Profile& p, std::wstring& error);

// Площадь, периметр и центр тяжести области в осях XY (AcDbRegion::getAreaProp).
bool regionProps(const AcDbRegion& region, SectionProps& out);

// Габарит профиля по внешнему контуру (AcDbPolyline::getGeomExtents).
bool extents(const Profile& p, AcGePoint2d& low, AcGePoint2d& high);

// Все свойства сечения сразу. false — nanoCAD не построил область (причина в error).
bool measure(const Profile& p, SectionProps& out, std::wstring* error = nullptr);

// Применяет к профилю преобразование плоскости XY (сдвиг, поворот, равномерный
// масштаб, зеркало): контуры, базовую точку и именованные точки.
void transform(Profile& p, const AcGeMatrix3d& m);
void scaleUniform(Profile& p, double k);        // относительно начала координат
void moveAnchorToOrigin(Profile& p);            // базовая точка -> (0, 0)

// Базовая точка по умолчанию: середина внутренней стороны габарита.
AcGePoint2d defaultAnchor(const AcGePoint2d& low, const AcGePoint2d& high);

// Совпадают ли контуры двух профилей относительно их базовых точек: те же вершины
// и bulge в том же порядке. Порядок отверстий не важен. tolerance — мм.
bool sameShape(const Profile& a, const Profile& b, double tolerance = 1.0e-6);

} // namespace geometry

} // namespace profile
} // namespace vkr
