#include "pch.h"
#include "RingProfileLibrary.h"
#include <locale>
#include <codecvt>
#include <string>

RingProfileLibrary::RingProfileLibrary()
{
    m_profiles.clear();
    m_profiles.push_back({ kProfileHalfRound,QStringLiteral("ѕолукруглый"), QStringLiteral(": универсальна€ шинка с м€гкой посадкой и классическим силуэтом.") });
    m_profiles.push_back({ kProfileFlat,      QStringLiteral("ѕлоский"),     QStringLiteral(": строга€ геометри€ дл€ обручальных и минималистичных моделей.") });
    m_profiles.push_back({ kProfileComfort,   QStringLiteral("ќвальный"),    QStringLiteral(": скругление внутри и снаружи, удобна€ посадка на палец.") });
    m_profiles.push_back({ kProfileConcave,   QStringLiteral("¬огнутый"),    QStringLiteral(": декоративна€ форма с более выразительной светотенью.") });
}

RingProfileLibrary::~RingProfileLibrary()
{

}

double  RingProfileLibrary::clampValue(double value, double minValue, double maxValue)
{
    return (std::max)(minValue, (std::min)(maxValue, value));
}

void RingProfileLibrary::appendProfileArc(
    AcGePoint3dArray& profilePoints,
    const AcGePoint3d& center,
    double radius,
    double startAngle,
    double endAngle,
    int segments)
{
    for (int i = 0; i <= segments; ++i)
    {
        const double t = static_cast<double>(i) / segments;
        const double angle = startAngle + (endAngle - startAngle) * t;
        profilePoints.append(AcGePoint3d(
            center.x + radius * std::cos(angle),
            center.y + radius * std::sin(angle),
            0.0));
    }
}


std::vector<RingProfile> RingProfileLibrary::ReturnProfileList()
{
    return m_profiles;
}

void RingProfileLibrary::ReturnProfileGeometry(int profiletype,double bandWidth,double thickness, AcGePoint3dArray& profilePoints)
{
    profilePoints.setLogicalLength(0);

    const double halfWidth = bandWidth * 0.5;
    const double halfHeight = thickness * 0.5;
    const int arcSegments = 10;

    if (profiletype == kProfileFlat)
    {
        const double cornerRadius = clampValue(
            (std::min)(bandWidth, thickness) * 0.08,
            0.04,
            0.18);
        const int cornerSegments = 3;

        appendProfileArc(
            profilePoints,
            AcGePoint3d(halfWidth - cornerRadius, -halfHeight + cornerRadius, 0.0),
            cornerRadius,
            -M_PI * 0.5,
            0.0,
            cornerSegments);
        appendProfileArc(
            profilePoints,
            AcGePoint3d(halfWidth - cornerRadius, halfHeight - cornerRadius, 0.0),
            cornerRadius,
            0.0,
            M_PI * 0.5,
            cornerSegments);
        appendProfileArc(
            profilePoints,
            AcGePoint3d(-halfWidth + cornerRadius, halfHeight - cornerRadius, 0.0),
            cornerRadius,
            M_PI * 0.5,
            M_PI,
            cornerSegments);
        appendProfileArc(
            profilePoints,
            AcGePoint3d(-halfWidth + cornerRadius, -halfHeight + cornerRadius, 0.0),
            cornerRadius,
            M_PI,
            M_PI * 1.5,
            cornerSegments);
        return;
    }

    if (profiletype == kProfileComfort)
    {
        for (int i = 0; i < 20; ++i)
        {
            const double angle = (2.0 * M_PI * i) / 20.0;
            profilePoints.append(AcGePoint3d(
                halfWidth * std::cos(angle),
                halfHeight * std::sin(angle),
                0.0));
        }
        return;
    }

    if (profiletype == kProfileConcave)
    {
        profilePoints.append(AcGePoint3d(-halfWidth, -halfHeight, 0.0));
        profilePoints.append(AcGePoint3d(halfWidth, -halfHeight, 0.0));
        for (int i = 1; i < arcSegments; ++i)
        {
            const double t = static_cast<double>(i) / arcSegments;
            const double z = -halfHeight + 2.0 * halfHeight * t;
            const double curve = std::sin(t * M_PI);
            const double x = halfWidth - bandWidth * 0.28 * curve;
            profilePoints.append(AcGePoint3d(x, z, 0.0));
        }
        profilePoints.append(AcGePoint3d(halfWidth, halfHeight, 0.0));
        profilePoints.append(AcGePoint3d(-halfWidth, halfHeight, 0.0));
        return;
    }

    profilePoints.append(AcGePoint3d(-halfWidth, -halfHeight, 0.0));
    for (int i = 0; i <= arcSegments; ++i)
    {
        const double angle = -M_PI * 0.5 + (M_PI * i / arcSegments);
        const double x = -halfWidth + bandWidth * (0.5 + 0.5 * std::cos(angle));
        const double z = halfHeight * std::sin(angle);
        profilePoints.append(AcGePoint3d(x, z, 0.0));
    }
    profilePoints.append(AcGePoint3d(-halfWidth, halfHeight, 0.0));
}

QString RingProfileLibrary::GetDescription(int type)
{
    for (const auto& p : m_profiles) {
        if (p.type == type) return p.description;
    }
    return QString();
}

QString RingProfileLibrary::GetName(int type)
{
    for (const auto& p : m_profiles) {
        if (p.type == type) return p.name;
    }
    return QString();
}