// Exercise actual Win32 windows without accessing another application's text.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include "../src/popup.c"

static int pauses, stops, replays, speed;
void playback_speed(int rate) {
    speed = rate;
}
const Palette *palette(void) {
    static const Palette colors = {L"White", 0xffffff, 0x645346, 0xded4cd,
                                   0xf9f3ee, 0xfeeabd, 0xa25615};
    return &colors;
}
UINT window_dpi(HWND h) {
    return 96;
}
void shape(HWND h) {
}
void pronounce(LPCWSTR text) {
    assert(!wcscmp(text, L"Привет"));
    replays++;
}
void playback_pause(void) {
    pauses++;
}
void playback_stop(void) {
    stops++;
}
void playback_closed(void) {
}

static void word(BOOL example) {
    Results *r = calloc(1, sizeof(*r));
    assert(r);
    r->count = 1;
    wcscpy(r->entries[0].field[FORM], L"друзья́ми");
    wcscpy(r->entries[0].field[LEMMA], L"друг");
    wcscpy(r->entries[0].field[GLOSS], L"friend");
    if (example)
        wcscpy(r->entries[0].field[EXAMPLE], L"Я гуля́ю с друзья́ми.");
    popup_result(r, L"друзьями", (POINT){50, GetSystemMetrics(SM_CYSCREEN) - 40}, 100,
                 (Display){TRUE, TRUE, TRUE, FALSE, FALSE, TRUE});
    assert(lookups && lookups->h);
    UpdateWindow(lookups->h);
}
static void press_button(Card *c, int id) {
    UpdateWindow(c->h);
    RECT r = c->button[id];
    assert(!IsRectEmpty(&r));
    LPARAM p = MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2);
    SendMessageW(c->h, WM_LBUTTONDOWN, MK_LBUTTON, p);
    SendMessageW(c->h, WM_LBUTTONUP, 0, p);
}
int main(void) {
    word(TRUE);
    Card *first = lookups;
    RECT before, after;
    GetWindowRect(first->h, &before);
    RECT button = first->button[DETAILS];
    press_button(first, DETAILS);
    UpdateWindow(first->h);
    GetWindowRect(first->h, &after);
    assert(after.left == before.left && after.top == before.top && after.bottom > before.bottom);
    assert(EqualRect(&button, &first->button[DETAILS]));
    press_button(first, PIN);
    word(FALSE);
    Card *second = lookups;
    assert(IsRectEmpty(&second->button[DETAILS]) && second->next == first && first->expanded);
    press_button(second, PIN);
    word(FALSE);
    word(FALSE);
    assert(lookups->next == second && second->next == first && first->next == NULL);
    popup_settings(TRUE, (Display){.grammar = TRUE});
    assert(lookups == second && second->next == first && !first->expanded);
    press_button(second, CLOSE);
    assert(lookups == first);
    popup_player(L"Привет", PLAYER_SPEAKING, 1, 3);
    press_button(&player, REPLAY);
    popup_player(NULL, PLAYER_PAUSED, 1, 3);
    press_button(&player, REPLAY);
    press_button(&player, STOP);
    popup_player(NULL, PLAYER_STOPPED, 0, 0);
    press_button(&player, REPLAY);
    assert(pauses == 2 && stops == 1 && replays == 1);
    popup_options(TRUE, 0);
    popup_player(L"да́ да́", PLAYER_SPEAKING, 1, 1);
    assert(reading.edit && GetWindowTextLengthW(reading.edit) == 7);
    popup_word(L"да да", 0, 2);
    assert(SendMessageW(reading.edit, EM_GETSEL, 0, 0) == MAKELONG(0, 3));
    popup_word(L"да да", 3, 2);
    assert(SendMessageW(reading.edit, EM_GETSEL, 0, 0) == MAKELONG(4, 7));
    press_button(&player, FASTER);
    assert(speed == 1);
    press_button(&player, SLOWER);
    assert(speed == 0);
    MSLLHOOKSTRUCT outside = {.pt = {-10000, -10000}};
    outside_click(HC_ACTION, WM_LBUTTONDOWN, (LPARAM)&outside);
    MSG close;
    assert(PeekMessageW(&close, player.h, WM_CLOSE, WM_CLOSE, PM_REMOVE));
    DispatchMessageW(&close);
    assert(!player.h && stops == 2 && !reading.mouse);
    popup_close();
    assert(!lookups && !player.h && !replay[0]);
    puts("Card and player checks passed.");
    return 0;
}
