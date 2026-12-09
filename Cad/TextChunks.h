#pragma once

// Нарезка текста для XRecord. Без зависимостей от nanoCAD, чтобы проверять тестами.

#include <algorithm>
#include <string>
#include <vector>

namespace vkr {
    namespace cad {

        // Режет текст на куски не длиннее maxLen единиц UTF-16, не разрывая суррогатные пары.
        inline std::vector<std::wstring> splitForRecord(const std::wstring& text, size_t maxLen)
        {
            std::vector<std::wstring> parts;
            if (maxLen < 2)
                maxLen = 2;

            size_t pos = 0;
            while (pos < text.size())
            {
                size_t len = (std::min)(maxLen, text.size() - pos);
                if (pos + len < text.size())
                {
                    const wchar_t last = text[pos + len - 1];
                    if (last >= 0xD800 && last <= 0xDBFF)   // старшая половина суррогатной пары
                        --len;
                }
                parts.push_back(text.substr(pos, len));
                pos += len;
            }
            return parts;
        }

    } // namespace cad
} // namespace vkr
