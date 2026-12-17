// Fixed US scan positions and hints. Only the letters can move.
enum { STANDARD, PHONETIC, CUSTOM, LETTER_COUNT = 33 };
typedef struct { WCHAR letters[LETTER_COUNT + 1]; } Arrangement;
static const Arrangement presets[] = {
    {L"ёйцукенгшщзхъ" L"фывапролджэ" L"ячсмитьбю"},
    {L"ёявертыуиопшщ" L"асдфгчйклъэ" L"зхцжбнмью"}
};
static const int rowStart[] = {0, 13, 24, LETTER_COUNT};
static const WCHAR *hints[] = {L"`QWERTYUIOP[]", L"ASDFGHJKL;'", L"ZXCVBNM,."};
static const BYTE scans[3][14] = {{41, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27},
                                  {30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40},
                                  {44, 45, 46, 47, 48, 49, 50, 51, 52}};
typedef struct {
    int selected;
    BOOL hasCustom;
    Arrangement custom;
} LayoutState;
static LayoutState mapping, savedMapping;
static BOOL damagedLayout;
static const Arrangement *activeLayout(void) {
    return mapping.selected == CUSTOM ? &mapping.custom : &presets[mapping.selected];
}
static const WCHAR digits[] = L"0123456789ABCDEF";
static BOOL decodeLayout(LPCWSTR value, Arrangement *out) {
    if (lstrlenW(value) != LETTER_COUNT * 2)
        return FALSE;
    ULONGLONG used = 0;
    Arrangement result = {0};
    for (int i = 0; i < LETTER_COUNT; i++) {
        const WCHAR *hi = wcschr(digits, value[2 * i]);
        const WCHAR *lo = wcschr(digits, value[2 * i + 1]);
        if (!hi || !lo)
            return FALSE;
        int n = (int)((hi - digits) * 16 + (lo - digits));
        if (n >= LETTER_COUNT || (used & (1ULL << n)))
            return FALSE;
        used |= 1ULL << n;
        result.letters[i] = presets[STANDARD].letters[n];
    }
    *out = result;
    return TRUE;
}
static void loadLayout(void) {
    WCHAR value[LETTER_COUNT * 2 + 2];
    GetPrivateProfileStringW(L"Keyboard", L"CustomV1", L"", value, ARRAYSIZE(value), ini);
    BOOL useCustom = readInt(L"UseCustom", 0) == 1;
    mapping.hasCustom = decodeLayout(value, &mapping.custom);
    damagedLayout = !mapping.hasCustom && (useCustom || *value);
    mapping.selected = useCustom ? (mapping.hasCustom ? CUSTOM : STANDARD)
                                 : readInt(L"Phonetic", 0) ? PHONETIC : STANDARD;
}
static BOOL customChanged(void) {
    return mapping.hasCustom && (!savedMapping.hasCustom ||
        lstrcmpW(mapping.custom.letters, savedMapping.custom.letters));
}
static BOOL saveLayout(LPCWSTR path) {
    if (customChanged()) {
        WCHAR value[LETTER_COUNT * 2 + 1] = {0}, check[LETTER_COUNT * 2 + 2];
        for (int i = 0; i < LETTER_COUNT; i++) {
            const WCHAR *p = wcschr(presets[STANDARD].letters, mapping.custom.letters[i]);
            if (!p)
                return FALSE;
            int n = (int)(p - presets[STANDARD].letters);
            value[i * 2] = digits[n / 16];
            value[i * 2 + 1] = digits[n % 16];
        }
        Arrangement validated;
        if (!decodeLayout(value, &validated) ||
            !WritePrivateProfileStringW(L"Keyboard", L"CustomV1", value, path))
            return FALSE;
        GetPrivateProfileStringW(L"Keyboard", L"CustomV1", L"", check, ARRAYSIZE(check), path);
        if (lstrcmpW(value, check))
            return FALSE;
    }
    return WritePrivateProfileStringW(L"Keyboard", L"Phonetic",
                                      mapping.selected == PHONETIC ? L"1" : L"0", path) &&
           WritePrivateProfileStringW(L"Keyboard", L"UseCustom",
                                      mapping.selected == CUSTOM ? L"1" : L"0", path);
}
