#include "pch.h"
#include "Cad/RingSolidBuilder.h"

#include "Cad/CadUtils.h"
#include "Profiles/ProfileTemplates.h"

#include <cmath>

namespace vkr {
    namespace cad {

        namespace {

            const double kTwoPi = 2.0 * profile::kPi;

            // Область профиля (AcDbRegion), поставленная так: X профиля (U) -> radial,
            // Y (V) -> axis, базовая точка -> anchorPoint. Объект вне базы.
            std::unique_ptr<AcDbRegion> placedRegion(const profile::Profile& p, const AcGePoint3d& anchorPoint,
                const AcGeVector3d& radial, const AcGeVector3d& axis, profile::ValidationReport& report)
            {
                std::wstring error;
                std::unique_ptr<AcDbRegion> region = profile::geometry::makeRegion(p, error);
                if (!region)
                {
                    report.error("REGION_FAILED", error);
                    return nullptr;
                }

                AcGeMatrix3d place;
                place.setCoordSystem(anchorPoint, radial, axis, radial.crossProduct(axis));
                const Acad::ErrorStatus es = region->transformBy(place);
                if (es != Acad::eOk)
                {
                    report.error("REGION_FAILED", L"Не удалось поставить сечение на кольцо: " + errorText(es) + L".");
                    return nullptr;
                }
                return region;
            }

            // Ось пальца и «верх», приведённые к ортонормированным.
            bool ringAxes(const ring::RingFrame& frame, AcGeVector3d& axis, AcGeVector3d& up)
            {
                axis = toVector(frame.axis);
                up = toVector(frame.up);
                if (axis.length() < 1.0e-12)
                    return false;
                axis.normalize();
                up = up - axis * up.dotProduct(axis);
                if (up.length() < 1.0e-12)
                    return false;
                up.normalize();
                return true;
            }

            // Объём металла для отчёта (AcDb3dSolid::getMassProp).
            bool solidVolume(const AcDb3dSolid& solid, double& volume)
            {
                AcGePoint3d centroid;
                double momInertia[3], prodInertia[3], prinMoments[3], radiiGyration[3];
                AcGeVector3d prinAxes[3];
                AcDbExtents extents;
                return solid.getMassProp(volume, centroid, momInertia, prodInertia, prinMoments, prinAxes,
                           radiiGyration, extents) == Acad::eOk;
            }

        } // namespace

        // --- RevolveStrategy --------------------------------------------------------

        std::wstring RevolveStrategy::displayName() const
        {
            return L"вращение (revolve)";
        }

        bool RevolveStrategy::canBuild(const ring::RingComponent& component) const
        {
            return component.path.kind == ring::PathDef::Kind::Circle && component.sections.size() == 1;
        }

        std::unique_ptr<AcDb3dSolid> RevolveStrategy::build(const SweepInput& in, profile::ValidationReport& report) const
        {
            AcGeVector3d axis;
            AcGeVector3d up;
            if (!ringAxes(in.ring.frame, axis, up))
            {
                report.error("BAD_FRAME", L"Ось кольца задана неверно.");
                return nullptr;
            }

            // Ноль траектории — «верх» кольца: туда ставится сечение.
            const AcGePoint3d center = toPoint(in.ring.frame.origin);
            const double radius = in.ring.innerRadius();
            std::unique_ptr<AcDbRegion> region =
                placedRegion(in.sections.front().sized, center + up * radius, up, axis, report);
            if (!region)
                return nullptr;

            // Ось вращения лежит в плоскости региона и не пересекает его (проверено заранее).
            std::unique_ptr<AcDb3dSolid> solid(new AcDb3dSolid());
            const Acad::ErrorStatus es = solid->revolve(region.get(), center, axis, kTwoPi);
            if (es != Acad::eOk)
            {
                report.error("REVOLVE_FAILED", L"nanoCAD не смог построить тело вращения: " + errorText(es) + L".");
                return nullptr;
            }
            return solid;
        }

        // --- CircleSweepStrategy ----------------------------------------------------

        std::wstring CircleSweepStrategy::displayName() const
        {
            return L"выдавливание по траектории (sweep)";
        }

        bool CircleSweepStrategy::canBuild(const ring::RingComponent& component) const
        {
            return component.path.kind == ring::PathDef::Kind::Circle && component.sections.size() == 1;
        }

        std::unique_ptr<AcDb3dSolid> CircleSweepStrategy::build(const SweepInput& in, profile::ValidationReport& report) const
        {
            AcGeVector3d axis;
            AcGeVector3d up;
            if (!ringAxes(in.ring.frame, axis, up))
            {
                report.error("BAD_FRAME", L"Ось кольца задана неверно.");
                return nullptr;
            }

            const AcGePoint3d center = toPoint(in.ring.frame.origin);
            const double radius = in.ring.innerRadius();
            const profile::Profile& sized = in.sections.front().sized;
            const double twist = in.sections.front().station != nullptr ? in.sections.front().station->twistDeg : 0.0;

            // Траектория: окружность внутреннего радиуса. Поворачиваем её так, чтобы начало
            // было в «верхе» кольца — это общий ноль траектории для всех стратегий.
            AcDbCircle path(center, axis, radius);
            AcGePoint3d start;
            if (path.getStartPoint(start) != Acad::eOk)
            {
                report.error("SWEEP_PATH_INVALID", L"Не удалось получить начало траектории.");
                return nullptr;
            }
            const AcGeVector3d startDir = (start - center).normal();
            path.transformBy(AcGeMatrix3d::rotation(startDir.angleTo(up, axis), axis, center));
            AcGePoint3d anchorPoint = center + up * radius;
            if (path.getStartPoint(start) == Acad::eOk && start.distanceTo(anchorPoint) > 1.0e-6 * (1.0 + radius))
            {
                report.warning("SWEEP_PATH_START", L"Начало траектории не совпало с верхом кольца.");
                anchorPoint = start;
            }
            const AcGeVector3d radial = (anchorPoint - center).normal();

            // Предварительная проверка средствами nanoCAD.
            {
                std::unique_ptr<AcDbRegion> probe = placedRegion(sized, anchorPoint, radial, axis, report);
                if (!probe)
                    return nullptr;
                AcDbSweepOptions options;
                AcDb::Planarity planarity;
                AcGePoint3d planePoint;
                AcGeVector3d planeNormal;
                bool closed = false;
                double approxLength = 0.0;
                Acad::ErrorStatus es = options.checkSweepCurve(probe.get(), planarity, planePoint, planeNormal,
                    closed, approxLength, false);
                if (es != Acad::eOk)
                {
                    report.error("SWEEP_PROFILE_INVALID", L"Профиль не подходит для выдавливания: " + errorText(es) + L".");
                    return nullptr;
                }
                es = options.checkPathCurve(&path, false);
                if (es != Acad::eOk)
                {
                    report.error("SWEEP_PATH_INVALID", L"Траектория не подходит для выдавливания: " + errorText(es) + L".");
                    return nullptr;
                }
            }

            // По справке ObjectARX перед createSweptSolid нужно kAlignSweepEntityToPath.
            // Сечение уже стоит в начале траектории, поэтому выравнивание ничего не меняет.
            // Если nanoCAD с выравниванием тело не построил — пробуем без него.
            const AcDbSweepOptions::AlignOption modes[2] = {
                AcDbSweepOptions::kAlignSweepEntityToPath,
                AcDbSweepOptions::kNoAlignment
            };

            Acad::ErrorStatus lastError = Acad::eOk;
            for (int attempt = 0; attempt < 2; ++attempt)
            {
                std::unique_ptr<AcDbRegion> region = placedRegion(sized, anchorPoint, radial, axis, report);
                if (!region)
                    return nullptr;

                AcDbSweepOptions options;
                options.setAlign(modes[attempt]);
                AcGePoint3d basePoint = anchorPoint;
                options.setBasePoint(basePoint);
                options.setBank(false);
                options.setCheckIntersections(true);
                if (std::fabs(twist) > 1.0e-9)
                    options.setTwistAngle(twist * profile::kPi / 180.0);

                std::unique_ptr<AcDb3dSolid> solid(new AcDb3dSolid());
                const Acad::ErrorStatus es = solid->createSweptSolid(region.get(), &path, options);
                if (es != Acad::eOk)
                {
                    lastError = es;
                    continue;
                }
                if (attempt > 0)
                {
                    report.warning("SWEEP_ALIGN_FALLBACK",
                        L"Выдавливание с выравниванием по траектории не удалось — построено без выравнивания.");
                }
                return solid;
            }

            report.error("SWEEP_FAILED", L"nanoCAD не смог выдавить профиль по траектории: " + errorText(lastError) + L".");
            return nullptr;
        }

        // --- RingSolidBuilder -------------------------------------------------------

        RingSolidBuilder::RingSolidBuilder(const profile::ProfileResolver& resolver)
            : m_resolver(resolver)
        {
            m_strategies.emplace_back(new RevolveStrategy());
            m_strategies.emplace_back(new CircleSweepStrategy());
        }

        const ISweepStrategy* RingSolidBuilder::pick(const ring::RingComponent& component) const
        {
            const std::string wanted = component.strategy.empty() ? "auto" : component.strategy;
            for (const auto& s : m_strategies)
            {
                if ((wanted == "auto" || s->id() == wanted) && s->canBuild(component))
                    return s.get();
            }
            return nullptr;
        }

        BuildResult RingSolidBuilder::build(const ring::RingDefinition& ring) const
        {
            BuildResult result;
            if (ring.components.empty())
            {
                result.report.error("NO_COMPONENTS", L"В описании кольца нет ни одного компонента.");
                return result;
            }
            if (ring.innerDiameter <= 0.0)
            {
                result.report.error("BAD_SIZE", L"Размер кольца должен быть больше нуля.");
                return result;
            }
            const double radius = ring.innerRadius();

            std::unique_ptr<AcDb3dSolid> mainBody;
            std::vector<std::string> mainIds;
            std::vector<BuiltBody> separate;

            for (const ring::RingComponent& component : ring.components)
            {
                ComponentReport cr;
                cr.componentId = component.id;

                if (component.sections.empty())
                {
                    result.report.error("NO_SECTIONS", L"У компонента нет ни одного сечения.");
                    return result;
                }
                if (component.path.kind != ring::PathDef::Kind::Circle)
                {
                    result.report.error("PATH_NOT_SUPPORTED", L"Пока поддерживается только круглая траектория.");
                    return result;
                }

                // Профили: поиск по ссылке, подгонка под размер, проверка.
                std::vector<PlacedSection> placed;
                for (const ring::SectionStation& station : component.sections)
                {
                    profile::ResolvedProfile resolved;
                    if (!m_resolver.resolve(station.profile, resolved, result.report))
                        return result;

                    std::wstring note;
                    PlacedSection section;
                    section.station = &station;
                    section.sized = profile::sizeProfile(resolved.profile, station.width, station.thickness, &note);
                    if (!note.empty())
                        result.report.warning("UNIFORM_SCALE", note);

                    profile::ValidationContext ctx;
                    ctx.axisDistance = radius;
                    result.report.merge(profile::validateProfile(section.sized, ctx));

                    cr.profiles.push_back(resolved);
                    cr.sizedProfiles.push_back(section.sized);
                    placed.push_back(section);
                }
                if (!result.report.ok())
                    return result;

                const ISweepStrategy* strategy = pick(component);
                if (strategy == nullptr)
                {
                    result.report.error("NO_STRATEGY",
                        L"Для этого компонента пока нет способа построения (несколько сечений — следующий этап).");
                    return result;
                }
                cr.strategyName = strategy->displayName();

                const SweepInput input{ ring, component, placed };
                std::unique_ptr<AcDb3dSolid> solid = strategy->build(input, result.report);
                if (!solid)
                    return result;

                // Объём металла — только для отчёта. Отдельной сверки нет: тело строит nanoCAD,
                // и если построить не может, revolve / createSweptSolid возвращают ошибку.
                solidVolume(*solid, cr.volume);
                result.components.push_back(cr);

                switch (component.op)
                {
                case ring::BodyOp::Separate:
                {
                    BuiltBody body;
                    body.componentIds.push_back(component.id);
                    body.solid = std::move(solid);
                    separate.push_back(std::move(body));
                    break;
                }
                case ring::BodyOp::Subtract:
                {
                    if (!mainBody)
                    {
                        result.report.error("SUBTRACT_WITHOUT_BASE",
                            L"Вычитаемый компонент должен идти после основного тела.");
                        return result;
                    }
                    const Acad::ErrorStatus es = mainBody->booleanOper(AcDb::kBoolSubtract, solid.get());
                    if (es != Acad::eOk)
                    {
                        result.report.error("BOOLEAN_FAILED", L"Не удалось вычесть компонент: " + errorText(es) + L".");
                        return result;
                    }
                    mainIds.push_back(component.id);
                    break;
                }
                case ring::BodyOp::Union:
                default:
                {
                    if (!mainBody)
                    {
                        mainBody = std::move(solid);
                    }
                    else
                    {
                        const Acad::ErrorStatus es = mainBody->booleanOper(AcDb::kBoolUnite, solid.get());
                        if (es != Acad::eOk)
                        {
                            result.report.error("BOOLEAN_FAILED", L"Не удалось объединить компонент: " + errorText(es) + L".");
                            return result;
                        }
                    }
                    mainIds.push_back(component.id);
                    break;
                }
                }
            }

            if (mainBody)
            {
                BuiltBody body;
                body.componentIds = mainIds;
                body.solid = std::move(mainBody);
                result.bodies.push_back(std::move(body));
            }
            for (BuiltBody& body : separate)
                result.bodies.push_back(std::move(body));
            return result;
        }

    } // namespace cad
} // namespace vkr
