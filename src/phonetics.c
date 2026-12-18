#include "phonetics.h"

static int in(wchar_t ch, const wchar_t *set) {
    return ch && wcschr(set, ch) != NULL;
}

static int vowel(wchar_t ch) {
    return in(ch, L"аеёиоуыэюя");
}

// School-style Cyrillic transcription. Index exceptions by spelling and stress.
static const struct {
    const wchar_t *word;
    int stress;
    const wchar_t *sounds;
} exceptions[] = {
    {L"что", 2, L"[што́]"}, {L"его", 2, L"[й’иво́]"},
    {L"солнце", 1, L"[со́нцэ]"}, {L"чтобы", 2, L"[што́бы]"},
    {L"сегодня", 3, L"[с’иво́дн’а]"}, {L"конечно", 3, L"[кан’э́шна]"},
    {L"людьми", 5, L"[л’уд’м’и́]"}, {L"детьми", 5, L"[д’ит’м’и́]"},
    {L"мне", 2, L"[мн’э́]"}, {L"сердце", 1, L"[с’э́рцэ]"},
    {L"лестница", 1, L"[л’э́сн’ица]"}, {L"здравствуй", 3, L"[здра́ствуй’]"},
    {L"здравствуйте", 3, L"[здра́ствуй’т’и]"}, {NULL, 0, NULL}
};

void transcribe(const wchar_t *form, wchar_t out[TRANSCRIPTION_SIZE]) {
    wchar_t word[258] = {0}, sound[258] = {0};
    int n = 0, stress = -1, yo = -1, count = 0, last = -1;
    out[0] = 0;
    for (; *form; ++form) {
        wchar_t ch = *form;
        if (ch == 0x301) {
            if (!n || !vowel(word[n - 1]) || stress >= 0)
                return;
            stress = n - 1;
            continue;
        }
        if (ch >= L'А' && ch <= L'Я')
            ch += L'а' - L'А';
        if (ch == L'Ё')
            ch = L'ё';
        if (n >= 256 || ((ch < L'а' || ch > L'я') && ch != L'ё'))
            return;
        if (ch == L'ё') {
            if (yo >= 0)
                return;
            yo = n;
        }
        if (vowel(ch)) {
            ++count;
            last = n;
        }
        word[n++] = ch;
    }
    if (stress < 0)
        stress = count == 1 ? last : yo;
    if (stress < 0 || (yo >= 0 && yo != stress))
        return;
    for (int i = 0; exceptions[i].word; ++i)
        if (stress == exceptions[i].stress && !wcscmp(word, exceptions[i].word)) {
            wcscpy(out, exceptions[i].sounds);
            return;
        }

    // Work backwards so voicing propagates through consonant clusters.
    const wchar_t *pairs = L"бвгджзпфктшс";
    for (int i = n - 1; i >= 0; --i) {
        wchar_t ch = word[i], next = sound[i + 1];
        const wchar_t *pair = wcschr(pairs, ch);
        if (pair) {
            int index = (int)(pair - pairs) % 6;
            if (!next || in(next, pairs + 6) || in(next, L"хцчщ"))
                ch = pairs[index + 6];
            else if (in(next, L"бгджз"))
                ch = pairs[index];
        }
        sound[i] = in(ch, L"ьъ") ? next : ch;
    }
    // Final unstressed -тся and -ться share a long affricate.
    int ending = n;
    if (n >= 4 && !wcscmp(word + n - 4, L"ться"))
        ending -= 4;
    else if (n >= 3 && !wcscmp(word + n - 3, L"тся"))
        ending -= 3;
    wchar_t *p = out;
    *p++ = L'[';
    for (int i = 0; i < n; ++i) {
        if (i == ending && stress < i) {
            *p++ = L'ц';
            *p++ = L':';
            *p++ = L'а';
            break;
        }
        wchar_t ch = word[i], prev = i ? word[i - 1] : 0;
        if (in(ch, L"ьъ"))
            continue;
        if (!vowel(ch)) {
            *p++ = sound[i];
            if (in(ch, L"йчщ") || (!in(ch, L"жшц") && in(word[i + 1], L"ьеёиюя")))
                *p++ = L'’';
            continue;
        }
        if ((in(ch, L"еёюя") && (!i || vowel(prev) || in(prev, L"ьъ"))) ||
            (prev == L'ь' && ch == L'и')) {
            *p++ = L'й';
            *p++ = L'’';
        }
        int hard = in(prev, L"жшц");
        if (ch == L'а' && i < stress && in(prev, L"чщ"))
            ch = L'и';
        else if (ch == L'о' && i != stress)
            ch = L'а';
        else if (ch == L'я')
            ch = i < stress ? L'и' : L'а';
        else if (ch == L'е')
            ch = i == stress || (hard && i > stress && i == n - 1) ? L'э' : hard ? L'ы' : L'и';
        else if (ch == L'и' && hard)
            ch = L'ы';
        else if (ch == L'ё')
            ch = L'о';
        else if (ch == L'ю')
            ch = L'у';
        *p++ = ch;
        if (i == stress)
            *p++ = 0x301;
    }
    *p++ = L']';
    *p = 0;
}
