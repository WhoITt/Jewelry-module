#pragma once

// JSON профиля. Один и тот же формат используется в файлах библиотеки (*.vkrprofile)
// и внутри чертежа (XRecord). JSON описания кольца — в Ring/RingJson.h.
//
// Формат не менялся: контур записан сегментами p0 / p1 / bulge. В памяти он хранится
// вершинами полилинии (p0 каждого сегмента), поэтому при чтении проверяется, что
// конец сегмента совпадает с началом следующего.

#include "Profiles/ProfileModel.h"

#include <QByteArray>
#include <string>

namespace vkr {
namespace profile {

const int kProfileSchemaVersion = 1;

QByteArray profileToJson(const Profile& p, bool compact = false);

// Возвращает false и текст ошибки, если JSON не разобран, версия формата новее
// или контур в файле разорван. Хеш геометрии всегда пересчитывается; если
// записанный в файле не совпал — в warning пояснение (файл правили вручную?).
bool profileFromJson(const QByteArray& json, Profile& out, std::wstring* error = nullptr,
    std::wstring* warning = nullptr);

// SHA-256 геометрии (контуры, базовая точка), чтобы находить дубли и изменения.
std::string computeContentHash(const Profile& p);

} // namespace profile
} // namespace vkr
