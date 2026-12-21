#pragma once
#include <windows.h>
enum { FORM, LEMMA, GLOSS, GRAMMAR, EXAMPLE, TRANSLATION, FA_GLOSS, FA_GRAMMAR, FA_TRANSLATION, FIELDS };
typedef struct {
    WCHAR field[FIELDS][512];
} Analysis;
typedef struct {
    int count;
    BOOL more, multilingual;
    Analysis entries[24];
} Results;
LPCWSTR dictionary_lookup(LPCWSTR path, LPCWSTR input, Results *results);
