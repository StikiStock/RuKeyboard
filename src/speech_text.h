#pragma once
#include <wchar.h>

// Some voices tokenize combining stress marks as word boundaries.
// Only edit the speech worker's private copy. Preserve ё, й and foreign accents.
static inline void prepare_speech_text(wchar_t *text) {
    wchar_t *out = text;
    for (const wchar_t *p = text; *p; ++p) {
        if ((*p == 0x301 || *p == 0x341) && out != text &&
            wcschr(L"аеёиоуыэюяАЕЁИОУЫЭЮЯ", out[-1]))
            continue;
        *out++ = *p;
    }
    *out = 0;
}
