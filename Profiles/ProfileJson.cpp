#include "pch.h"
#include "Profiles/ProfileJson.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QString>

#include <cmath>
#include <cstdio>
#include <cwchar>

namespace vkr {
namespace profile {

namespace {

// Разрыв между концом сегмента и началом следующего, больше которого файл считается испорченным.
const double kGapTolerance = 1.0e-4;   // мм

QString qs(const std::wstring& s) { return QString::fromStdWString(s); }
QString qs(const std::string& s) { return QString::fromStdString(s); }
std::wstring ws(const QJsonValue& v) { return v.toString().toStdWString(); }
std::string us(const QJsonValue& v) { return v.toString().toStdString(); }

QJsonArray toArray(const AcGePoint2d& p)
{
    return QJsonArray{ p.x, p.y };
}

bool readPoint(const QJsonValue& v, AcGePoint2d& out)
{
    const QJsonArray a = v.toArray();
    if (a.size() < 2)
        return false;
    out = AcGePoint2d(a.at(0).toDouble(), a.at(1).toDouble());
    return true;
}

void setText(std::wstring* target, const std::wstring& text)
{
    if (target != nullptr)
        *target = text;
}

// Конец сегмента i — начало следующего (контур замкнут).
const AcGePoint2d& segmentEnd(const Contour& c, size_t i)
{
    return c.vertices[(i + 1) % c.vertices.size()].pt;
}

} // namespace

QByteArray profileToJson(const Profile& p, bool compact)
{
    QJsonObject o;
    o["format"] = "vkr.profile";
    o["schemaVersion"] = kProfileSchemaVersion;
    o["id"] = qs(p.id);
    o["revision"] = p.revision;
    o["name"] = qs(p.name);
    if (!p.description.empty())
        o["description"] = qs(p.description);
    o["category"] = qs(p.category);
    if (!p.author.empty())
        o["author"] = qs(p.author);

    QJsonArray tags;
    for (const std::wstring& t : p.tags)
        tags.append(qs(t));
    o["tags"] = tags;
    if (!p.createdUtc.empty())
        o["created"] = qs(p.createdUtc);
    if (!p.modifiedUtc.empty())
        o["modified"] = qs(p.modifiedUtc);
    o["units"] = "mm";

    QJsonObject source;
    source["kind"] = qs(p.source.kind);
    if (!p.source.templateId.empty())
    {
        source["templateId"] = qs(p.source.templateId);
        source["templateVersion"] = p.source.templateVersion;
    }
    if (!p.source.params.empty())
    {
        QJsonObject params;
        for (const auto& kv : p.source.params)
            params[qs(kv.first)] = kv.second;
        source["params"] = params;
    }
    o["source"] = source;

    o["anchor"] = toArray(p.anchor);

    QJsonObject features;
    features["allowsSetting"] = p.features.allowsSetting;
    features["symmetricV"] = p.features.symmetricV;
    features["minWall"] = p.features.minWall;
    o["features"] = features;

    QJsonObject named;
    for (const auto& kv : p.namedPoints)
        named[qs(kv.first)] = toArray(kv.second);
    o["namedPoints"] = named;

    QJsonArray contours;
    for (const Contour& c : p.contours)
    {
        QJsonObject co;
        co["role"] = (c.role == ContourRole::Outer) ? "outer" : "hole";
        QJsonArray segs;
        for (size_t i = 0; i < c.vertices.size(); ++i)
        {
            const Vertex& v = c.vertices[i];
            QJsonObject so;
            so["type"] = v.isArc() ? "arc" : "line";
            so["p0"] = toArray(v.pt);
            so["p1"] = toArray(segmentEnd(c, i));
            if (v.isArc())
                so["bulge"] = v.bulge;
            segs.append(so);
        }
        co["segments"] = segs;
        contours.append(co);
    }
    o["contours"] = contours;

    // Хеш всегда считается заново по текущей геометрии.
    o["contentHash"] = qs(computeContentHash(p));

    return QJsonDocument(o).toJson(compact ? QJsonDocument::Compact : QJsonDocument::Indented);
}

bool profileFromJson(const QByteArray& json, Profile& out, std::wstring* error, std::wstring* warning)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject())
    {
        setText(error, L"Не удалось разобрать JSON: " + pe.errorString().toStdWString());
        return false;
    }
    const QJsonObject o = doc.object();

    if (o.contains("format") && o["format"].toString() != "vkr.profile")
    {
        setText(error, L"Это не файл профиля VKR (поле format).");
        return false;
    }
    const int version = o["schemaVersion"].toInt(1);
    if (version > kProfileSchemaVersion)
    {
        setText(error, L"Профиль сохранён более новой версией плагина (формат " +
                           std::to_wstring(version) + L").");
        return false;
    }
    // Здесь будут миграции со старых версий формата: v1 -> v2 -> ...

    const QString units = o["units"].toString("mm");
    if (units != "mm")
    {
        setText(error, L"Поддерживаются только профили в миллиметрах.");
        return false;
    }

    Profile p;
    p.schemaVersion = kProfileSchemaVersion;
    p.id = us(o["id"]);
    p.revision = o["revision"].toInt(1);
    p.name = ws(o["name"]);
    p.description = ws(o["description"]);
    p.category = o["category"].toString("shank").toStdString();
    p.author = ws(o["author"]);
    for (const QJsonValue& t : o["tags"].toArray())
        p.tags.push_back(ws(t));
    p.createdUtc = us(o["created"]);
    p.modifiedUtc = us(o["modified"]);

    const QJsonObject source = o["source"].toObject();
    p.source.kind = source["kind"].toString("drawn").toStdString();
    p.source.templateId = us(source["templateId"]);
    p.source.templateVersion = source["templateVersion"].toInt(0);
    const QJsonObject params = source["params"].toObject();
    for (auto it = params.begin(); it != params.end(); ++it)
        p.source.params[it.key().toStdString()] = it.value().toDouble();

    readPoint(o["anchor"], p.anchor);

    const QJsonObject features = o["features"].toObject();
    p.features.allowsSetting = features["allowsSetting"].toBool(true);
    p.features.symmetricV = features["symmetricV"].toBool(true);
    p.features.minWall = features["minWall"].toDouble(0.0);

    const QJsonObject named = o["namedPoints"].toObject();
    for (auto it = named.begin(); it != named.end(); ++it)
    {
        AcGePoint2d v;
        if (readPoint(it.value(), v))
            p.namedPoints[it.key().toStdString()] = v;
    }

    for (const QJsonValue& cv : o["contours"].toArray())
    {
        const QJsonObject co = cv.toObject();
        Contour c;
        c.role = (co["role"].toString() == "hole") ? ContourRole::Hole : ContourRole::Outer;
        std::vector<AcGePoint2d> ends;
        for (const QJsonValue& sv : co["segments"].toArray())
        {
            const QJsonObject so = sv.toObject();
            AcGePoint2d a;
            AcGePoint2d b;
            if (!readPoint(so["p0"], a) || !readPoint(so["p1"], b))
            {
                setText(error, L"У сегмента нет координат p0/p1.");
                return false;
            }
            const QString type = so["type"].toString("line");
            if (type == "arc")
                c.vertices.push_back(Vertex(a.x, a.y, so["bulge"].toDouble(0.0)));
            else if (type == "line")
                c.vertices.push_back(Vertex(a.x, a.y));
            else
            {
                setText(error, L"Неизвестный тип сегмента: " + type.toStdWString());
                return false;
            }
            ends.push_back(b);
        }

        // В памяти контур — вершины полилинии: конец сегмента должен быть началом следующего.
        for (size_t i = 0; i < ends.size(); ++i)
        {
            const double gap = ends[i].distanceTo(segmentEnd(c, i));
            if (gap > kGapTolerance)
            {
                wchar_t buf[160] = {};
                swprintf(buf, 160, L"Контур в файле не замкнут: разрыв %.4f мм после сегмента %d.", gap,
                    static_cast<int>(i + 1));
                setText(error, buf);
                return false;
            }
        }
        p.contours.push_back(c);
    }

    // Хешу из файла не доверяем: пересчитываем по геометрии.
    p.contentHash = computeContentHash(p);
    const std::string stored = us(o["contentHash"]);
    if (!stored.empty() && stored != p.contentHash)
        setText(warning, L"Геометрия профиля не совпадает с сохранённым хешем (файл правили вручную?).");

    out = p;
    return true;
}

std::string computeContentHash(const Profile& p)
{
    // Каноническая строка геометрии с округлением до 1e-6 мм. Сегмент — это вершина и
    // следующая за ней: строка та же, что у профилей, сохранённых сегментами p0/p1.
    QByteArray canon;
    auto num = [&canon](double v)
    {
        char buf[64];
        const double rounded = std::round(v * 1.0e6) / 1.0e6;
        std::snprintf(buf, sizeof(buf), "%.6f;", rounded == 0.0 ? 0.0 : rounded);
        canon.append(buf);
    };
    num(p.anchor.x);
    num(p.anchor.y);
    for (const Contour& c : p.contours)
    {
        canon.append(c.role == ContourRole::Outer ? "O|" : "H|");
        for (size_t i = 0; i < c.vertices.size(); ++i)
        {
            const Vertex& v = c.vertices[i];
            const AcGePoint2d& end = segmentEnd(c, i);
            canon.append(v.isArc() ? "A:" : "L:");
            num(v.pt.x);
            num(v.pt.y);
            num(end.x);
            num(end.y);
            if (v.isArc())
                num(v.bulge);
        }
    }
    const QByteArray digest = QCryptographicHash::hash(canon, QCryptographicHash::Sha256).toHex();
    return "sha256:" + digest.toStdString();
}

} // namespace profile
} // namespace vkr
