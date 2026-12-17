// From the repository root, build and run on Windows:
// zig cc -target x86_64-windows-gnu -Oz tests/layout.c -o layout-test.exe
#include <windows.h>
#include <assert.h>
#include <wchar.h>
#include <stdio.h>

static WCHAR ini[MAX_PATH];
static int readInt(LPCWSTR key, int fallback) {
    return GetPrivateProfileIntW(L"Keyboard", key, fallback, ini);
}
static BOOL writeInt(LPCWSTR key, int n) {
    return WritePrivateProfileStringW(L"Keyboard", key, n ? L"1" : L"0", ini);
}
#include "../src/layout.h"

static void roundTrip(Arrangement layout) {
    mapping = (LayoutState){CUSTOM, TRUE, layout};
    assert(saveLayout(ini));
    ZeroMemory(&mapping, sizeof(mapping));
    loadLayout();
    assert(!damagedLayout && mapping.selected == CUSTOM && mapping.hasCustom);
    assert(!lstrcmpW(activeLayout()->letters, layout.letters));
}
int main(void) {
    WCHAR path[MAX_PATH], value[70], check[70];
    DWORD len = GetTempPathW(MAX_PATH, path);
    assert(len && len < MAX_PATH && GetTempFileNameW(path, L"rkt", 0, ini));
    assert(writeInt(L"Phonetic", 1));
    assert(writeInt(L"Other", 1));
    loadLayout();
    assert(!damagedLayout && !mapping.hasCustom && mapping.selected == PHONETIC);
    roundTrip(presets[PHONETIC]);
    for (int i = 0; i < LETTER_COUNT; i++) {
        Arrangement layout = presets[STANDARD];
        WCHAR c = layout.letters[0];
        layout.letters[0] = layout.letters[i];
        layout.letters[i] = c;
        roundTrip(layout);
    }
    savedMapping = mapping;
    mapping.selected = STANDARD;
    assert(saveLayout(ini));
    loadLayout();
    assert(mapping.selected == STANDARD && mapping.hasCustom);
    assert(!lstrcmpW(mapping.custom.letters, savedMapping.custom.letters));
    assert(GetPrivateProfileStringW(L"Keyboard", L"CustomV1", L"", value,
                                    ARRAYSIZE(value), ini) == 66);
    Arrangement result;
    assert(!decodeLayout(L"", &result));
    assert(!decodeLayout(value + 1, &result));
    lstrcatW(value, L"0");
    assert(!decodeLayout(value, &result));
    value[66] = 0;
    value[0] = L'F';
    assert(!decodeLayout(value, &result));
    value[0] = L'!';
    assert(!decodeLayout(value, &result));
    value[0] = value[2];
    value[1] = value[3];
    assert(!decodeLayout(value, &result));
    assert(WritePrivateProfileStringW(L"Keyboard", L"CustomV1", value, ini));
    assert(writeInt(L"UseCustom", 1));
    loadLayout();
    assert(damagedLayout && !mapping.hasCustom && mapping.selected == STANDARD);
    savedMapping = mapping;
    assert(saveLayout(ini));
    GetPrivateProfileStringW(L"Keyboard", L"CustomV1", L"", check, ARRAYSIZE(check), ini);
    assert(!lstrcmpW(check, value) && readInt(L"Other", 0) == 1);
    assert(DeleteFileW(ini));
    puts("Layout checks passed.");
    return 0;
}
