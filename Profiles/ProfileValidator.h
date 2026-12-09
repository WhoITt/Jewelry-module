#pragma once

// Проверки профиля. Геометрию проверяет сам nanoCAD: контур превращается в
// AcDbPolyline и AcDbRegion, пересечения ищет AcDbEntity::intersectWith,
// площадь и габарит даёт область. Здесь остаются прикладные правила:
// размеры профиля, положение базовой точки и оси кольца.
// Результат — отчёт с ошибками и предупреждениями, у каждой проблемы есть код.

#include "Profiles/ProfileModel.h"

#include <string>
#include <vector>

namespace vkr {
namespace profile {

enum class Severity
{
    Error,
    Warning
};

struct Issue
{
    Severity severity = Severity::Error;
    std::string code;           // "REGION_FAILED", "SELF_INTERSECTION", ...
    std::wstring message;
    int contour = -1;
    int segment = -1;
};

struct ValidationReport
{
    std::vector<Issue> issues;

    bool ok() const;            // нет ошибок (предупреждения допустимы)
    bool hasCode(const std::string& code) const;
    void error(const std::string& code, const std::wstring& message, int contour = -1, int segment = -1);
    void warning(const std::string& code, const std::wstring& message, int contour = -1, int segment = -1);
    void merge(const ValidationReport& other);
};

struct ValidationContext
{
    double tolerance = 1.0e-4;  // мм: короче — сегмент нулевой длины
    double minFeature = 0.05;   // мм
    double scale = 1.0;         // масштаб, с которым профиль будет построен
    double minSize = 0.3;       // мм, меньше — подозрение на неверные единицы
    double maxSize = 30.0;      // мм

    // Расстояние от базовой точки до оси вращения (радиус траектории). <= 0 — не проверять.
    double axisDistance = 0.0;
};

// Все проверки по порядку. Если область построилась, её свойства (площадь, центр
// тяжести, габарит) возвращаются в props — повторно их считать не нужно.
ValidationReport validateProfile(const Profile& p, const ValidationContext& ctx = ValidationContext(),
    SectionProps* props = nullptr);

} // namespace profile
} // namespace vkr
