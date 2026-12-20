#include "../src/speech_text.h"
#include <stdio.h>
#include <assert.h>

int main(void) {
    static const struct { const wchar_t *input, *expected; } cases[] = {
        {L"уро́к", L"урок"}, {L"у́рка", L"урка"},
        {L"Язы́к", L"Язык"}, {L"У́рок и ещё оди́н уро́к.", L"Урок и ещё один урок."},
        {L"за́мок замо́к", L"замок замок"}, {L"Ёж, мой чай!", L"Ёж, мой чай!"},
        {L"cafe\u0301", L"cafe\u0301"}, {L"у\u0341рка", L"урка"}, {L"", L""}
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        wchar_t copy[128];
        wcscpy(copy, cases[i].input);
        for (int pass = 0; pass < 2; ++pass) {
            prepare_speech_text(copy);
            if (wcscmp(copy, cases[i].expected)) {
                fprintf(stderr, "Speech text case %zu failed\n", i);
                return 1;
            }
        }
    }
    wchar_t display[64];
    unsigned positions[32];
    reading_text(L"да́ да́\nдом\r\nя", display, positions);
    assert(!wcscmp(display, L"да́ да́\r\nдом\r\nя"));
    assert(positions[2] == 3 && positions[3] == 4 && positions[5] == 7);
    assert(positions[6] == 9 && positions[11] == 14 && positions[12] == 15);
    puts("Speech text checks passed");
    return 0;
}
