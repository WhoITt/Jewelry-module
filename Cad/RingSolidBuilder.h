#pragma once

// Построение тел кольца встроенными операциями nanoCAD.
// Кольцо — список компонентов; каждый компонент — сечения вдоль траектории.
// Компоненты сливаются в основное тело (union / subtract) или остаются отдельными (separate).
// Стратегии стоят за одним интерфейсом; позже добавятся траектория по кривой и лофт.

#include "arxHeaders.h"
#include "dbsol3d.h"

#include "Profiles/ProfileModel.h"
#include "Profiles/ProfileResolver.h"
#include "Profiles/ProfileValidator.h"
#include "Ring/RingDefinition.h"

#include <memory>
#include <string>
#include <vector>

namespace vkr {
    namespace cad {

        // Сечение, готовое к построению: станция из описания + подогнанный профиль
        // (базовая точка в 0,0).
        struct PlacedSection
        {
            const ring::SectionStation* station = nullptr;
            profile::Profile sized;
        };

        struct SweepInput
        {
            const ring::RingDefinition& ring;
            const ring::RingComponent& component;
            const std::vector<PlacedSection>& sections;
        };

        class ISweepStrategy
        {
        public:
            virtual ~ISweepStrategy() = default;

            virtual std::string id() const = 0;
            virtual std::wstring displayName() const = 0;
            virtual bool canBuild(const ring::RingComponent& component) const = 0;

            // Новое тело (вне базы) или nullptr — тогда причина в report.
            virtual std::unique_ptr<AcDb3dSolid> build(const SweepInput& input, profile::ValidationReport& report) const = 0;
        };

        // Тело вращения сечения вокруг оси пальца. Для круглого кольца — точная геометрия.
        class RevolveStrategy : public ISweepStrategy
        {
        public:
            std::string id() const override { return "revolve"; }
            std::wstring displayName() const override;
            bool canBuild(const ring::RingComponent& component) const override;
            std::unique_ptr<AcDb3dSolid> build(const SweepInput& input, profile::ValidationReport& report) const override;
        };

        // Выдавливание сечения по окружности (createSweptSolid).
        class CircleSweepStrategy : public ISweepStrategy
        {
        public:
            std::string id() const override { return "sweep"; }
            std::wstring displayName() const override;
            bool canBuild(const ring::RingComponent& component) const override;
            std::unique_ptr<AcDb3dSolid> build(const SweepInput& input, profile::ValidationReport& report) const override;
        };

        struct ComponentReport
        {
            std::string componentId;
            std::wstring strategyName;
            std::vector<profile::ResolvedProfile> profiles;  // как нашли (для копии в чертеже)
            std::vector<profile::Profile> sizedProfiles;     // по чему строили
            double volume = 0.0;                             // мм³, объём металла (getMassProp), для отчёта
        };

        struct BuiltBody
        {
            std::vector<std::string> componentIds;
            std::unique_ptr<AcDb3dSolid> solid;
        };

        struct BuildResult
        {
            profile::ValidationReport report;
            std::vector<ComponentReport> components;
            std::vector<BuiltBody> bodies;   // сначала основное тело, затем отдельные (separate)

            bool ok() const { return report.ok() && !bodies.empty(); }
        };

        class RingSolidBuilder
        {
        public:
            explicit RingSolidBuilder(const profile::ProfileResolver& resolver);

            BuildResult build(const ring::RingDefinition& ring) const;

        private:
            const ISweepStrategy* pick(const ring::RingComponent& component) const;

            const profile::ProfileResolver& m_resolver;
            std::vector<std::unique_ptr<ISweepStrategy>> m_strategies;
        };

    } // namespace cad
} // namespace vkr
