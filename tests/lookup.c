#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/dictionary.h"
#include "../src/russian.h"
#include <stdio.h>
#include <assert.h>

static Results results;
static WCHAR path[MAX_PATH];
static void expect(LPCWSTR word, LPCWSTR lemma, int count) {
    assert(!dictionary_lookup(path, word, &results));
    assert(results.count >= count);
    for (int i = 0; i < results.count; i++)
        if (!wcscmp(results.entries[i].field[LEMMA], lemma))
            return;
    assert(0);
}
int wmain(int argc, WCHAR **argv) {
    assert(argc == 2 || argc == 3);
    DWORD n = GetFullPathNameW(argv[1], MAX_PATH, path, NULL);
    assert(n && n < MAX_PATH);
    DWORD clipboard = GetClipboardSequenceNumber();
    if (argc == 3 && !wcscmp(argv[2], L"fa")) {
        expect(L"мороженое", L"моро́женое", 2);
        assert(!wcscmp(results.entries[0].field[FA_GLOSS], L"بستنی"));
        expect(L"урок", L"уро́к", 1);
        assert(!wcscmp(results.entries[0].field[LEMMA], L"уро́к"));
        expect(L"у́рок", L"у́рка", 1);
        assert(!wcscmp(results.entries[0].field[LEMMA], L"у́рка"));
        expect(L"замо́к", L"замо́к", 2);
        assert(results.multilingual && !wcscmp(results.entries[0].field[FA_GLOSS], L"قفل"));
        expect(L"за́мок", L"за́мок", 2);
        assert(wcsstr(results.entries[0].field[FA_GLOSS], L"قلعه"));
        expect(L"друзьями", L"друг", 1);
        assert(wcsstr(results.entries[0].field[FA_GRAMMAR], L"ابزاری"));
        assert(wcsstr(results.entries[0].field[FA_TRANSLATION], L"دوستانم"));
        expect(L"книгу", L"кни́га", 1);
        assert(wcsstr(results.entries[0].field[FA_GLOSS], L"کتاب"));
        expect(L"плачу́", L"плати́ть", 2);
        assert(wcsstr(results.entries[0].field[FA_GLOSS], L"می‌دهم"));
    }
    if (argc == 3) {
        expect(L"читаю", L"чита́ть", 1);
        expect(L"хорошего", L"хоро́ший", 1);
        expect(L"привет", L"приве́т", 1);
        expect(L"книгу", L"кни́га", 1);
        expect(L"идёшь", L"идти́", 1);
    }
    expect(L"ДРУЗЬЯМИ", L"друг", 1);
    expect(L"«друзья́ми!»", L"друг", 1);
    assert(*results.entries[0].field[EXAMPLE]);
    expect(L"людьми", L"челове́к", 1);
    expect(L"детьми", L"ребёнок", 1);
    expect(L"Книгами", L"кни́га", 1);
    expect(L"мне", L"я", 2);
    expect(L"ШЁЛ", L"идти́", 1);
    expect(L"ше\x0308л", L"идти́", 1);
    expect(L"шел", L"идти́", 1);
    expect(L"кто‑нибудь", L"кто́-нибудь", 1);
    expect(L"замок", L"за́мок", 2);
    expect(L"замо́к", L"замо́к", 2);
    assert(!wcscmp(results.entries[0].field[FORM], L"замо́к"));
    expect(L"мука", L"му́ка", 2);
    expect(L"плачу", L"плати́ть", 2);
    expect(L"плачу", L"пла́кать", 2);
    expect(L"всё", L"весь", 2);
    assert(!wcscmp(results.entries[0].field[FORM], L"всё"));
    assert(dictionary_lookup(path, L"два слова", &results));
    assert(dictionary_lookup(path, L"English слово", &results));
    assert(dictionary_lookup(path, L"", &results));
    assert(dictionary_lookup(path, L"unknown", &results));
    assert(dictionary_lookup(L"C:\\does-not-exist.dict", L"замок", &results));
    assert(dictionary_lookup(L"\\\\invalid\\share", L"замок", &results));
    WCHAR bad[MAX_PATH];
    GetModuleFileNameW(NULL, bad, MAX_PATH);
    assert(dictionary_lookup(bad, L"замок", &results));
    assert(russian_text(L"English и русский."));
    assert(!russian_text(L"123!"));
    LARGE_INTEGER a, b, freq;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 1000; i++)
        expect(i % 2 ? L"плачу" : L"книгами", i % 2 ? L"плати́ть" : L"кни́га", 1);
    QueryPerformanceCounter(&b);
    assert(clipboard == GetClipboardSequenceNumber());
    printf("Passed. 1000 warm lookups incl. mapping: %lld us per call\n",
           (b.QuadPart - a.QuadPart) * 1000 / freq.QuadPart);
    return 0;
}
