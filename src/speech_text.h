#pragma once
#include <wchar.h>

static inline int skip_stress(wchar_t current, wchar_t previous) {
    return (current == 0x301 || current == 0x341) && previous &&
           wcschr(L"аеёиоуыэюяАЕЁИОУЫЭЮЯ", previous);
}

// Index the original UTF-16 text without altering spelling or line endings.
static inline unsigned reading_text(const wchar_t *src, unsigned *positions) {
    unsigned i = 0, spoken = 0;
    wchar_t previous = 0;
    for (; src[i]; ++i) {
        if (!skip_stress(src[i], previous)) {
            positions[spoken++] = i;
            previous = src[i];
        }
    }
    positions[spoken] = i;
    return spoken;
}

static inline int reading_space(wchar_t c) {
    return c && wcschr(L" \t\r\n\xa0", c);
}
static inline int reading_letter(wchar_t c) {
    return (c >= L'А' && c <= L'я') || c == L'Ё' || c == L'ё' ||
           (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
           (c >= L'0' && c <= L'9') || (c >= 0x300 && c <= 0x36f);
}
static inline int word_part(const wchar_t *s, unsigned i) {
    return reading_letter(s[i]) || (i && (s[i] == '-' || s[i] == 0x2010 || s[i] == 0x2011) &&
                                    reading_letter(s[i-1]) && reading_letter(s[i+1]));
}
// Sentence starts plus one end sentinel. Keep decimals and closing quotes intact.
static inline unsigned sentence_starts(const wchar_t *s, unsigned *starts) {
    unsigned count = 0, i = 0;
    while (s[i]) {
        while (reading_space(s[i])) ++i;
        if (!s[i]) break;
        starts[count++] = i;
        while (s[i]) {
            wchar_t c = s[i++];
            if (c == '\r' || c == '\n') break;
            if (!wcschr(L".!?…", c)) continue;
            if (c == '.' && i > 1 && s[i-2] >= '0' && s[i-2] <= '9' &&
                s[i] >= '0' && s[i] <= '9') continue;
            while (s[i] && wcschr(L".!?…»”\")]", s[i])) ++i;
            break;
        }
    }
    if (!count) starts[count++] = 0;
    starts[count] = i;
    return count;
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
