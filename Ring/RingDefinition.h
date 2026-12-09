#pragma once

// Описание кольца — источник истины. Тело в чертеже строится из него.
// Уже сейчас это «компоненты -> сечения вдоль траектории»: в первой версии
// по одному элементу, кольца из нескольких профилей потом добавят элементы.

#include "Profiles/ProfileModel.h"

#include <string>
#include <vector>

namespace vkr {
namespace ring {

struct Vec3
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    Vec3() = default;
    Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
};

// Система координат кольца в мировых координатах.
// В JSON хранится положение на момент построения. Актуальное положение лежит
// в XData тела (мировые точка и направления) — nanoCAD пересчитывает его
// при MOVE / ROTATE / COPY / MIRROR, см. Cad/DrawingStorage.
struct RingFrame
{
    Vec3 origin;                 // центр кольца
    Vec3 axis{ 0.0, 1.0, 0.0 };  // ось пальца
    Vec3 up{ 0.0, 0.0, 1.0 };    // «верх» кольца, где ставится камень
};

// Траектория, по которой идёт якорь профиля.
// Ноль траектории (at = 0) — точка в направлении frame.up; at растёт против
// часовой стрелки, если смотреть с конца frame.axis. Одинаково для всех стратегий.
struct PathDef
{
    enum class Kind
    {
        Circle,                  // окружность внутреннего диаметра кольца
        Curve                    // кривая чертежа (позже)
    };

    Kind kind = Kind::Circle;
    std::string curveHandle;     // для Curve: handle кривой в чертеже
};

// Какой профиль в какой точке траектории.
struct SectionStation
{
    double at = 0.0;             // 0..1 вдоль траектории
    profile::ProfileRef profile;
    double width = 0.0;          // нужная ширина, 0 — номинал профиля
    double thickness = 0.0;      // нужная толщина, 0 — номинал профиля
    double twistDeg = 0.0;
};

enum class BodyOp
{
    Union,                       // слить с основным телом
    Subtract,                    // вычесть из основного тела
    Separate                     // отдельное тело (другой металл и т. п.)
};

struct RingComponent
{
    std::string id = "shank";
    std::string role = "shank";
    std::string material;
    PathDef path;
    std::vector<SectionStation> sections;
    std::string strategy = "auto";   // auto | revolve | sweep | loft
    BodyOp op = BodyOp::Union;
};

struct RingDefinition
{
    int schemaVersion = 1;
    RingFrame frame;
    double innerDiameter = 17.0;
    std::vector<RingComponent> components;

    double innerRadius() const { return innerDiameter * 0.5; }
};

} // namespace ring
} // namespace vkr
