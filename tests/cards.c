// Exercise actual Win32 windows without accessing another application's text.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <windows.h>
static int escapeDown;
#define GetAsyncKeyState(key) ((key) == VK_ESCAPE && escapeDown ? 0x8000 : 0)
// Inspect the exact Unicode payload without touching the desktop clipboard.
static WCHAR copied[3200];
static HANDLE capture_text(UINT format, HANDLE data) {
    assert(format == CF_UNICODETEXT);
    LPCWSTR text = GlobalLock(data);
    assert(text && wcslen(text) < ARRAYSIZE(copied));
    wcscpy(copied, text);
    GlobalUnlock(data);
    GlobalFree(data);
    return (HANDLE)1;
}
#define OpenClipboard(owner) TRUE
#define EmptyClipboard() TRUE
#define SetClipboardData(format, data) capture_text(format, data)
#define CloseClipboard() ((void)0)
#include "../src/popup.c"

static int pauses, stops, replays, speed;
static UINT beginRead, endRead;
static int left;
void playback_seek(LPCWSTR text, UINT begin, UINT end) {
    assert(text == replay && begin < end && end <= wcslen(text));
    beginRead = begin;
    endRead = end;
}
void playback_leave(void) { ++left; }
BOOL playback_lookup(LPCWSTR word) { return TRUE; }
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
                 (Display){TRUE, TRUE, TRUE, FALSE, TRUE});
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
static void check_snap(void) {
    RECT target = {100, 100, 320, 300};
    const struct { RECT moving; int threshold, x, y; } cases[] = {
        {{330,105,500,280},10,-10,-5}, {{331,105,500,280},10,0,0},
        {{331,105,500,280},15,-11,-5}, {{0,121,96,260},10,4,0},
        {{110,293,360,450},10,-10,7}, {{80,2,311,92},10,9,8},
        {{325,400,480,510},10,0,0}, {{100,100,320,300},10,0,0}
    };
    for (size_t i = 0; i < ARRAYSIZE(cases); ++i) {
        POINT delta = {0};
        int best = INT_MAX;
        snap_pair(cases[i].moving, target, cases[i].threshold, &best, &delta);
        assert(delta.x == cases[i].x && delta.y == cases[i].y);
    }
}
int main(void) {
    check_snap();
    WCHAR dir[MAX_PATH], ini[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,dir) && GetTempFileNameW(dir,L"rkw",0,ini));
    words_init(NULL,ini);
    assert(!remember && !wordCount && !damagedWords);
    word(TRUE);
    Card *first = lookups;
    WCHAR (*f)[512] = first->data->entries[0].field;
    first->options.language = LANG_FA;
    measure_entry(first);
    assert(!wcscmp(first->meaning, L"ترجمهٔ فارسی موجود نیست"));
    first->options.fallback = TRUE;
    measure_entry(first);
    assert(!wcscmp(first->meaning, L"friend"));
    wcscpy(f[FA_GLOSS], L"دوست");
    first->options.language = LANG_BOTH;
    measure_entry(first);
    position(first);
    assert(direction(first->meaning) && !direction(first->other) && first->secondGloss);
    assert(!wordCount);
    press_button(first, STAR);
    assert(wordCount==1 && words[0].saved && !words[0].recent);
    words_init(NULL,ini);
    assert(starred(&first->data->entries[0]));
    assert(!IsRectEmpty(&first->button[WORDS]));
    assert(contains_term(&words[0].entry,L"друзьями"));
    assert(contains_term(&words[0].entry,L"دوست"));
    assert(!contains_term(&words[0].entry,L"замок"));
    assert(!wcscmp(words[0].entry.field[FA_GLOSS],L"دوست"));
    remember=TRUE;
    note_word(&first->data->entries[0],FALSE);
    assert(wordCount==1 && words[0].recent && words[0].saved);
    Analysis other=first->data->entries[0];
    wcscpy(other.field[FORM],L"замо́к");
    note_word(&other,FALSE);
    assert(wordCount==2 && !words[0].saved);
    trim_words(TRUE);
    save_words();
    words_init(NULL,ini);
    assert(wordCount==1 && words[0].saved && !words[0].recent);
    press_button(first,STAR);
    assert(!wordCount);
    DeleteFileW(notebook);
    DeleteFileW(ini);
    press_button(first, COPY_FA);
    assert(!wcscmp(copied, L"دوست"));
    press_button(first, COPY);
    assert(wcsstr(copied, L"دوست") && wcsstr(copied, L"friend"));
    first->options.language = LANG_EN;
    assert(IsRectEmpty(&first->button[COPY_TRANSCRIPTION]));
    first->options.transcription = TRUE;
    first->options.stress = FALSE;
    measure_entry(first);
    position(first);
    press_button(first, COPY_TRANSCRIPTION);
    assert(!wcscmp(copied, L"[друз’й’а́м’и]") && first->copiedReading);
    SendMessageW(first->h, WM_TIMER, 5, 0);
    assert(!first->copiedReading);
    press_button(first, COPY);
    assert(wcsstr(copied, L"друзьями") && wcsstr(copied, L"friend") && !wcschr(copied, L'['));
    first->options.transcription = FALSE;
    first->options.stress = TRUE;
    measure_entry(first);
    position(first);
    UpdateWindow(first->h);
    assert(IsRectEmpty(&first->button[COPY_TRANSCRIPTION]));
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
    // A pinned card at the same anchor must not displace a new lookup.
    assert(second->anchor.x == first->anchor.x && second->anchor.y == first->anchor.y);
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
    UpdateWindow(player.h);
    assert(grip(&player, (POINT){reading.width-3, 5}));
    assert(!grip(&player, (POINT){150, 65}));
    RECT pause = player.button[REPLAY];
    LPARAM press = MAKELPARAM(pause.left+10, pause.top+10);
    SendMessageW(player.h, WM_LBUTTONDOWN, MK_LBUTTON, press);
    assert(player.dragPending && !player.dragging);
    SendMessageW(player.h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(pause.left+40, pause.top+10));
    assert(player.dragging && !player.down);
    SendMessageW(player.h, WM_LBUTTONUP, 0, press);
    assert(!pauses && !player.dragging);
    press_button(&player, REPLAY);
    popup_player(NULL, PLAYER_PAUSED, 1, 3);
    press_button(&player, REPLAY);
    press_button(&player, STOP);
    popup_player(NULL, PLAYER_STOPPING, 0, 0);
    UpdateWindow(player.h);
    assert(IsRectEmpty(&player.button[REPLAY]));
    popup_player(NULL, PLAYER_STOPPED, 0, 0);
    press_button(&player, REPLAY);
    assert(pauses == 2 && stops == 1 && replays == 1);
    popup_options(TRUE, 0);
    popup_player(L"да́ да́", PLAYER_SPEAKING, 1, 1);
    assert(reading.rows == 1 && reading.height < 170);
    assert(word_at((POINT){15,100}) == 0);
    popup_word(L"да да", 0, 2);
    assert(reading.offset == 0 && reading.length == 3);
    popup_word(L"да да", 3, 2);
    assert(reading.offset == 4 && reading.length == 3);
    press_button(&player, FASTER);
    assert(speed == 1);
    press_button(&player, SLOWER);
    assert(speed == 0);
    press_button(&player, SLOWER);
    press_button(&player, NORMAL);
    assert(speed == 0);
    popup_player(L"да́. Нет! Ещё?", PLAYER_SPEAKING, 1, 1);
    assert(reading.sentences == 3);
    press_button(&player, FORWARD_SENTENCE);
    assert(beginRead == 5 && endRead == 14 && reading.sentence == 1);
    popup_word(L"Нет! Ещё?", 0, 3);
    assert(reading.offset == 5 && reading.length == 3);
    press_button(&player, AGAIN);
    assert(beginRead == 5 && endRead == 10);
    press_button(&player, BACK_SENTENCE);
    assert(beginRead == 0 && endRead == 14);
    press_button(&player, LARGER);
    assert(reading.size == 20);
    press_button(&player, SMALLER);
    assert(reading.size == 18);
    popup_player(L"да́\nдва\nтри\nчетыре\nпять\nшесть\nсемь\nвосемь\nдевять", PLAYER_SPEAKING, 1, 1);
    assert(reading.rows == 9 && reading.visible == 7);
    SendMessageW(player.h, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
    assert(reading.manual && reading.top == 2);
    popup_word(L"да", 0, 2);
    assert(reading.top == 2);
    press_button(&player, FOLLOW);
    assert(!reading.manual && reading.top == 0);
    LPARAM click = MAKELPARAM(16, 96+reading.lineHeight+4);
    SendMessageW(player.h, WM_LBUTTONDOWN, MK_LBUTTON, click);
    SendMessageW(player.h, WM_LBUTTONUP, 0, click);
    assert(beginRead == 4 && reading.speechBase == 3);
    reading.looking = TRUE;
    Results *entry = calloc(1, sizeof(*entry));
    entry->count = 1;
    wcscpy(entry->entries[0].field[FORM], L"два");
    popup_inline(entry, L"два", (POINT){50,50}, (Display){0});
    assert(definition && definition->h);
    RECT bounds;
    GetWindowRect(definition->h, &bounds);
    assert(!outside_player((POINT){bounds.left+10, bounds.top+10}));
    leave_definition();
    assert(!definition && left);
    press_button(&player, PIN);
    assert(player.pin && !outside_player((POINT){-10000,-10000}));
    press_button(&player, PIN);
    assert(!player.pin);
    MSLLHOOKSTRUCT outside = {.pt = {-10000, -10000}};
    outside_click(HC_ACTION, WM_LBUTTONDOWN, (LPARAM)&outside);
    MSG close;
    assert(PeekMessageW(&close, player.h, WM_CLOSE, WM_CLOSE, PM_REMOVE));
    DispatchMessageW(&close);
    assert(!player.h && stops == 2 && !reading.mouse);
    popup_options(TRUE, 10);
    popup_player(L"Один. Два.", PLAYER_SPEAKING, 1, 1);
    press_button(&player, PIN);
    UpdateWindow(player.h);
    assert(IsRectEmpty(&player.button[FASTER]));
    escapeDown = 1;
    SendMessageW(player.h, WM_TIMER, 4, 0);
    assert(!player.h && stops == 3 && !replay[0]);
    popup_close();
    assert(!lookups && !player.h && !replay[0]);
    puts("Card and player checks passed.");
    return 0;
}
