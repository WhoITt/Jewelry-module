#pragma once

// JSON описания кольца (хранится в XRecord тела).

#include "Ring/RingDefinition.h"

#include <QByteArray>
#include <string>

namespace vkr {
namespace ring {

const int kRingSchemaVersion = 1;

QByteArray ringToJson(const RingDefinition& r, bool compact = true);
bool ringFromJson(const QByteArray& json, RingDefinition& out, std::wstring* error = nullptr);

} // namespace ring
} // namespace vkr
