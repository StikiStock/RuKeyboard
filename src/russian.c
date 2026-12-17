#include "russian.h"
static BOOL letter(WCHAR c) {
    return (c >= L'А' && c <= L'я') || c == L'Ё' || c == L'ё';
}
BOOL russian_text(LPCWSTR t) {
    for (; *t; t++)
        if (letter(*t))
            return TRUE;
    return FALSE;
}
void unstress(WCHAR *s) {
    WCHAR *out = s;
    for (; *s; s++)
        if (*s != 0x301)
            *out++ = *s;
    *out = 0;
}
static BOOL edge(WCHAR c) {
    return c && wcschr(L" \t\r\n\x00a0.,!?…:;«»“”„()[]{}\"'—–", c);
}
BOOL russian_word(LPCWSTR t, WCHAR word[128], char key[384]) {
    WCHAR folded[128];
    int n = 0;
    while (edge(*t))
        t++;
    while (*t && !edge(*t)) {
        WCHAR c = *t++;
        if (n >= 127)
            return FALSE;
        if (c == 0x308 && n && word[n - 1] == L'е') {
            word[n - 1] = L'ё';
            continue;
        }
        if (c == 0x306 && n && word[n - 1] == L'и') {
            word[n - 1] = L'й';
            continue;
        }
        if (c == 0x301) {
            if (!n || !wcschr(L"аеёиоуыэюя", word[n - 1]))
                return FALSE;
        } else if (c == L'-' || c == 0x2010 || c == 0x2011) {
            if (!n || !letter(*t))
                return FALSE;
            c = L'-';
        } else if (!letter(c))
            return FALSE;
        if (c >= L'А' && c <= L'Я')
            c += 32;
        if (c == L'Ё')
            c = L'ё';
        word[n++] = c;
    }
    while (edge(*t))
        t++;
    if (*t || !n)
        return FALSE;
    word[n] = 0;
    wcscpy(folded, word);
    unstress(folded);
    for (int i = 0; folded[i]; i++)
        if (folded[i] == L'ё')
            folded[i] = L'е';
    return WideCharToMultiByte(CP_UTF8, 0, folded, -1, key, 384, NULL, NULL) > 0;
}
