#include "dictionary.h"
#include "russian.h"
#include <stdint.h>

typedef struct {
    const DWORD *rows;
    DWORD columns;
    const char *pool;
    DWORD size;
} Table;
static LPCSTR field(const Table *t, DWORD i, int column) {
    DWORD pos = t->rows[i * t->columns + column];
    if (pos >= t->size)
        return NULL;
    LPCSTR s = t->pool + pos;
    return memchr(s, 0, min(2048, t->size - pos)) ? s : NULL;
}
static LPCWSTR search(const BYTE *data, DWORD size, LPCWSTR word, LPCSTR key, Results *out) {
    LPCWSTR invalid = L"Invalid or unsupported dictionary.";
    if (size < 12) return invalid;
    out->multilingual = !memcmp(data, "RUKDICT2", 8);
    DWORD columns = out->multilingual ? 10 : 7;
    if (!out->multilingual && memcmp(data, "RUKDICT1", 8))
        return invalid;
    DWORD count;
    memcpy(&count, data + 8, 4);
    if (!count || count > (size - 12) / (columns * sizeof(DWORD)))
        return invalid;
    DWORD start = 12 + count * (columns * sizeof(DWORD));
    Table t = {(const DWORD *)(data + 12), columns, (const char *)data + start, size - start};
    DWORD lo = 0, hi = count;
    while (lo < hi) {
        DWORD mid = lo + (hi - lo) / 2;
        LPCSTR k = field(&t, mid, 0);
        if (!k)
            return invalid;
        if (strcmp(k, key) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    // Keep spelling and stress matches first. Retain alternatives for omitted ё.
    int exact = 0;
    for (DWORD i = lo; i < count; i++) {
        LPCSTR k = field(&t, i, 0);
        if (!k)
            return invalid;
        if (strcmp(k, key))
            break;
        if (out->count == ARRAYSIZE(out->entries)) {
            out->more = TRUE;
            break;
        }
        Analysis a = {0};
        for (int j = 0; j < (int)columns - 1; j++) {
            LPCSTR s = field(&t, i, j + 1);
            if (!s || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, a.field[j], 512))
                return invalid;
        }
        WCHAR test[512];
        wcscpy(test, a.field[FORM]);
        if (!wcschr(word, 0x301))
            unstress(test);
        int pos = out->count;
        if (!lstrcmpiW(test, word))
            pos = exact++;
        memmove(out->entries + pos + 1, out->entries + pos, (out->count - pos) * sizeof(a));
        out->entries[pos] = a;
        out->count++;
    }
    return out->count ? NULL : L"No entry in this dictionary.";
}
LPCWSTR dictionary_lookup(LPCWSTR path, LPCWSTR input, Results *out) {
    WCHAR word[128];
    char key[384];
    out->count = 0;
    out->more = FALSE;
    if (!russian_word(input, word, key))
        return L"Select one Russian word.";
    if (!path[0] || path[1] != L':' || path[2] != L'\\')
        return L"Choose a local dictionary file.";
    WCHAR drive[] = {path[0], L':', L'\\', 0};
    UINT type = GetDriveTypeW(drive);
    if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE && type != DRIVE_RAMDISK)
        return L"Choose a local dictionary file.";
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return L"Dictionary missing. Choose RuKeyboard.dict in Settings.";
    LARGE_INTEGER size;
    HANDLE map = NULL;
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart <= 512 * 1024 * 1024)
        map = CreateFileMappingW(f, NULL, PAGE_READONLY, 0, 0, NULL);
    CloseHandle(f);
    if (!map)
        return L"Cannot open this dictionary.";
    const BYTE *data = MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(map);
    if (!data)
        return L"Cannot map this dictionary.";
    LPCWSTR error = search(data, size.LowPart, word, key, out);
    UnmapViewOfFile(data);
    return error;
}
