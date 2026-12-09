#pragma once

// Параметрические шаблоны профилей. Шаблон по параметрам выдаёт обычный Profile
// (вершины и bulge полилинии), дальше он проходит тот же путь, что и нарисованный.

#include "Profiles/ProfileModel.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace vkr {
namespace profile {

struct ParamDef
{
    std::string key;
    std::wstring label;
    double defaultValue = 0.0;
    double minValue = 0.0;
    double maxValue = 0.0;
};

class IProfileTemplate
{
public:
    virtual ~IProfileTemplate() = default;

    virtual std::string id() const = 0;             // "half-round", "flat", "comfort", "concave"
    virtual std::wstring displayName() const = 0;

    // Увеличивается при каждом изменении геометрии шаблона. Профиль, сохранённый
    // с другой версией, не пересоздаётся по новому коду, а масштабируется как есть.
    virtual int version() const { return 1; }
    virtual std::vector<ParamDef> parameters() const = 0;

    // Строит профиль с базовой точкой (0,0) на внутренней стороне.
    // Отсутствующие параметры берутся по умолчанию, выходящие за пределы — обрезаются.
    virtual Profile generate(const std::map<std::string, double>& params) const = 0;
};

// Общие параметры всех встроенных шаблонов.
extern const char* const kParamWidth;      // ширина вдоль пальца (V), мм
extern const char* const kParamThickness;  // толщина радиально (U), мм

const std::vector<std::unique_ptr<IProfileTemplate>>& builtinTemplates();
const IProfileTemplate* findTemplate(const std::string& id);

// Id встроенного профиля в библиотеке: "builtin:<id шаблона>".
std::string builtinProfileId(const std::string& templateId);

// Пересоздаёт профиль из его шаблона с новыми шириной и толщиной.
// Возвращает false, если профиль сделан не из шаблона.
bool regenerateFromTemplate(const Profile& source, double width, double thickness, Profile& out);

// Подгоняет профиль под нужные ширину и толщину (0 — оставить номинал).
// Профили из шаблонов пересоздаются точно. Нарисованные масштабируются равномерно:
// по ширине, а если она не задана — по толщине (иначе дуги стали бы эллипсами).
// Базовая точка переносится в (0,0). В note — пояснение, если толщину пришлось изменить.
Profile sizeProfile(const Profile& source, double width, double thickness, std::wstring* note = nullptr);

} // namespace profile
} // namespace vkr
