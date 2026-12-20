#pragma once
#include <wchar.h>

static inline int skip_stress(wchar_t current, wchar_t previous) {
    return (current == 0x301 || current == 0x341) && previous &&
           wcschr(L"аеёиоуыэюяАЕЁИОУЫЭЮЯ", previous);
}

// Map each speech boundary to the original text in a multiline Windows edit.
// The destination needs room for two code units per input unit plus NUL.
static inline void reading_text(const wchar_t *src, wchar_t *dest, unsigned *positions) {
    unsigned out = 0, spoken = 0;
    wchar_t previous = 0;
    for (; *src; ++src) {
        if (!skip_stress(*src, previous)) {
            positions[spoken++] = out;
            previous = *src;
        }
        if (*src == L'\n' && out && src[-1] == L'\r')
            continue;
        if (*src == L'\r' || *src == L'\n')
            dest[out++] = L'\r';
        dest[out++] = *src == L'\r' ? L'\n' : *src;
    }
    positions[spoken] = out;
    dest[out] = 0;
}

// Some voices tokenize combining stress marks as word boundaries.
// Only edit the speech worker's private copy. Preserve ё, й and foreign accents.
static inline void prepare_speech_text(wchar_t *text) {
    wchar_t *out = text;
    for (const wchar_t *p = text; *p; ++p) {
        if (out != text && skip_stress(*p, out[-1]))
            continue;
        *out++ = *p;
    }
    *out = 0;
}
