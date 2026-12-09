#include "pch.h"
#include "Ring/RingJson.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QString>

namespace vkr {
namespace ring {

namespace {

QString qs(const std::string& s) { return QString::fromStdString(s); }
std::string us(const QJsonValue& v) { return v.toString().toStdString(); }

QJsonArray toArray(const Vec3& p)
{
    return QJsonArray{ p.x, p.y, p.z };
}

Vec3 readVec3(const QJsonValue& v, const Vec3& fallback)
{
    const QJsonArray a = v.toArray();
    if (a.size() < 3)
        return fallback;
    return Vec3(a.at(0).toDouble(), a.at(1).toDouble(), a.at(2).toDouble());
}

const char* opName(BodyOp op)
{
    switch (op)
    {
    case BodyOp::Subtract: return "subtract";
    case BodyOp::Separate: return "separate";
    case BodyOp::Union:
    default: return "union";
    }
}

BodyOp opFromName(const QString& s)
{
    if (s == "subtract") return BodyOp::Subtract;
    if (s == "separate") return BodyOp::Separate;
    return BodyOp::Union;
}

void setError(std::wstring* error, const std::wstring& text)
{
    if (error != nullptr)
        *error = text;
}

} // namespace

QByteArray ringToJson(const RingDefinition& r, bool compact)
{
    QJsonObject o;
    o["format"] = "vkr.ring";
    o["schemaVersion"] = kRingSchemaVersion;
    o["innerDiameter"] = r.innerDiameter;

    QJsonObject frame;
    frame["origin"] = toArray(r.frame.origin);
    frame["axis"] = toArray(r.frame.axis);
    frame["up"] = toArray(r.frame.up);
    o["frame"] = frame;

    QJsonArray comps;
    for (const RingComponent& c : r.components)
    {
        QJsonObject co;
        co["id"] = qs(c.id);
        co["role"] = qs(c.role);
        if (!c.material.empty())
            co["material"] = qs(c.material);
        co["strategy"] = qs(c.strategy);
        co["op"] = opName(c.op);

        QJsonObject path;
        path["kind"] = (c.path.kind == PathDef::Kind::Circle) ? "circle" : "curve";
        if (!c.path.curveHandle.empty())
            path["curveHandle"] = qs(c.path.curveHandle);
        co["path"] = path;

        QJsonArray sections;
        for (const SectionStation& s : c.sections)
        {
            QJsonObject so;
            so["at"] = s.at;
            QJsonObject ref;
            ref["id"] = qs(s.profile.id);
            ref["revision"] = s.profile.revision;
            if (!s.profile.contentHash.empty())
                ref["contentHash"] = qs(s.profile.contentHash);
            so["profile"] = ref;
            so["width"] = s.width;
            so["thickness"] = s.thickness;
            so["twist"] = s.twistDeg;
            sections.append(so);
        }
        co["sections"] = sections;
        comps.append(co);
    }
    o["components"] = comps;

    return QJsonDocument(o).toJson(compact ? QJsonDocument::Compact : QJsonDocument::Indented);
}

bool ringFromJson(const QByteArray& json, RingDefinition& out, std::wstring* error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject())
    {
        setError(error, L"Не удалось разобрать JSON кольца: " + pe.errorString().toStdWString());
        return false;
    }
    const QJsonObject o = doc.object();
    if (o["format"].toString() != "vkr.ring")
    {
        setError(error, L"Это не описание кольца VKR.");
        return false;
    }
    const int version = o["schemaVersion"].toInt(1);
    if (version > kRingSchemaVersion)
    {
        setError(error, L"Кольцо сохранено более новой версией плагина.");
        return false;
    }

    RingDefinition r;
    r.innerDiameter = o["innerDiameter"].toDouble(17.0);
    const QJsonObject frame = o["frame"].toObject();
    r.frame.origin = readVec3(frame["origin"], Vec3());
    r.frame.axis = readVec3(frame["axis"], Vec3(0.0, 1.0, 0.0));
    r.frame.up = readVec3(frame["up"], Vec3(0.0, 0.0, 1.0));

    for (const QJsonValue& cv : o["components"].toArray())
    {
        const QJsonObject co = cv.toObject();
        RingComponent c;
        c.id = co["id"].toString("shank").toStdString();
        c.role = co["role"].toString("shank").toStdString();
        c.material = us(co["material"]);
        c.strategy = co["strategy"].toString("auto").toStdString();
        c.op = opFromName(co["op"].toString());

        const QJsonObject path = co["path"].toObject();
        c.path.kind = (path["kind"].toString() == "curve") ? PathDef::Kind::Curve : PathDef::Kind::Circle;
        c.path.curveHandle = us(path["curveHandle"]);

        for (const QJsonValue& sv : co["sections"].toArray())
        {
            const QJsonObject so = sv.toObject();
            SectionStation s;
            s.at = so["at"].toDouble(0.0);
            const QJsonObject ref = so["profile"].toObject();
            s.profile.id = us(ref["id"]);
            s.profile.revision = ref["revision"].toInt(0);
            s.profile.contentHash = us(ref["contentHash"]);
            s.width = so["width"].toDouble(0.0);
            s.thickness = so["thickness"].toDouble(0.0);
            s.twistDeg = so["twist"].toDouble(0.0);
            c.sections.push_back(s);
        }
        r.components.push_back(c);
    }

    out = r;
    return true;
}

} // namespace ring
} // namespace vkr
