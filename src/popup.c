#define STRSAFE_NO_DEPRECATE
#include "popup.h"
#include "selection.h"
#include "speech_text.h"
#include "speech.h"
#include "russian.h"
#include "phonetics.h"
#include <windowsx.h>
#include <strsafe.h>

enum { CLOSE = 1, PIN, STAR, WORDS, COPY, COPY_TRANSCRIPTION, COPY_FA, DETAILS, PREV, NEXT, PLAYFORM, PLAYLEMMA, PLAYEXAMPLE, REPLAY, SLOWER, FASTER, NORMAL, SMALLER, LARGER, BACK_SENTENCE, AGAIN, FORWARD_SENTENCE, FOLLOW, STOP };
typedef struct Card {
    struct Card *next;
    HWND h;
    UINT dpi;
    RECT button[STOP + 1];
    int hover, down, page;
    BOOL expanded, pin, positioning, placed, dragging, dragPending;
    PlayerState state;
    int pass, total;
    POINT grab;
    int gloss, grammar, example, translation, secondGloss, secondTranslation;
    LPCWSTR meaning, other, label, caption, otherCaption;
    Display options;
    BOOL copiedReading;
    WCHAR transcription[TRANSCRIPTION_SIZE];
    POINT anchor;
    LONG above;
    Results *data;
    WCHAR text[512];
} Card;
static Card *lookups, player, notice;
#include "reader.h"
#include "words.h"
static LRESULT CALLBACK card_proc(HWND, UINT, WPARAM, LPARAM);
static int scale(Card *c, int x) {
    return MulDiv(x, c->dpi, 96);
}
static HFONT make_font(Card *c, int style) {
    return CreateFontW(-scale(c, style == 1   ? 23
                                 : style == 2 ? 16
                                              : 14),
                       0, 0, 0, style ? 600 : 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                       CLEARTYPE_QUALITY, 0, L"Segoe UI");
}
static BOOL neuralRate;
void popup_neural(BOOL enabled) { neuralRate = enabled; }

static UINT direction(LPCWSTR text) {
    for (; *text; text++) {
        if (*text >= 0x600 && *text <= 0x6ff) return DT_RTLREADING | DT_RIGHT;
        if ((*text >= L'A' && *text <= L'Z') || (*text >= L'a' && *text <= L'z')) break;
    }
    return 0;
}
static void localize(Card *c, WCHAR f[][512]) {
    Display o = c->options;
    BOOL persian = o.language != LANG_EN;
    BOOL both = o.language == LANG_BOTH;
    BOOL fallback = both || o.fallback;
    c->meaning = !persian ? f[GLOSS] : *f[FA_GLOSS] ? f[FA_GLOSS]
                 : fallback && *f[GLOSS] ? f[GLOSS] : L"ترجمهٔ فارسی موجود نیست";
    if (!*c->meaning) c->meaning = L"Translation unavailable";
    c->other = both && *f[FA_GLOSS] ? f[GLOSS] : L"";
    BOOL grammar = o.grammarLanguage ? o.grammarLanguage == FORCE_FA : persian;
    c->label = !grammar ? f[GRAMMAR] : *f[FA_GRAMMAR] || !fallback ? f[FA_GRAMMAR] : f[GRAMMAR];
    BOOL example = o.exampleLanguage ? o.exampleLanguage == FORCE_FA : persian;
    c->caption = !example ? f[TRANSLATION] :
        *f[FA_TRANSLATION] || !fallback ? f[FA_TRANSLATION] : f[TRANSLATION];
    c->otherCaption = both && !o.exampleLanguage && *f[FA_TRANSLATION] ? f[TRANSLATION] : L"";
}
static int measure(Card *c, HDC dc, LPCWSTR text, int width, int cap) {
    if (!*text)
        return 0;
    RECT box = {0, 0, scale(c, width), 0};
    DrawTextW(dc, text, -1, &box, DT_CALCRECT | DT_NOPREFIX | DT_WORDBREAK | direction(text));
    return min(cap, MulDiv(box.bottom, 96, c->dpi) + 4);
}
// Keep the action row fixed when revealing an example.
static void measure_entry(Card *c) {
    if (!c->data)
        return;
    WCHAR(*f)[512] = c->data->entries[c->page].field;
    c->transcription[0] = 0;
    if (c->options.transcription)
        transcribe(f[FORM], c->transcription);
    HDC dc = GetDC(c->h);
    HFONT bold = make_font(c, 2), normal = make_font(c, 0);
    HGDIOBJ old = SelectObject(dc, bold);
    localize(c, f);
    c->secondGloss = measure(c, dc, c->other, 328, 100);
    c->gloss = measure(c, dc, c->meaning, 328, 100) + c->secondGloss;
    c->example =
        c->options.examples ? measure(c, dc, f[EXAMPLE], c->options.pronounce ? 260 : 328, 86) : 0;
    SelectObject(dc, normal);
    c->grammar = c->options.grammar ? measure(c, dc, c->label, 328, 84) : 0;
    c->secondTranslation = c->example ? measure(c, dc, c->otherCaption, 328, 76) : 0;
    c->translation = c->example ? measure(c, dc, c->caption, 328, 76) + c->secondTranslation : 0;
    SelectObject(dc, old);
    DeleteObject(normal);
    DeleteObject(bold);
    ReleaseDC(c->h, dc);
    if (!c->example)
        c->expanded = FALSE;
}
static BOOL different_form(Card *c) {
    WCHAR(*f)[512] = c->data->entries[c->page].field;
    return *f[LEMMA] && wcscmp(f[FORM], f[LEMMA]) != 0;
}
static int gloss_y(Card *c) {
    return (different_form(c) ? 105 : 78) + (*c->transcription ? 24 : 0);
}
static int toolbar(Card *c) {
    return gloss_y(c) + 11 + c->gloss + (c->grammar ? c->grammar + 8 : 0);
}
static int card_height(Card *c) {
    if (c == &player)
        return reading.height;
    if (c == &notice)
        return 148;
    int extra =
        c->example && c->expanded ? 24 + max(28, c->example) + c->translation : 0;
    return toolbar(c) + 40 + extra;
}
static BOOL overlaps(Card *c, RECT box) {
    RECT intersection, other;
    if (c != &player && player.h && GetWindowRect(player.h, &other) &&
        IntersectRect(&intersection, &other, &box))
        return TRUE;
    for (Card *p = lookups; p; p = p->next)
        if (p != c && (p->pin || !c->data) && p->h) {
            GetWindowRect(p->h, &other);
            InflateRect(&other, scale(c, 6), scale(c, 6));
            if (IntersectRect(&intersection, &other, &box))
                return TRUE;
        }
    return FALSE;
}
static void position(Card *c) {
    if (c->positioning)
        return;
    c->positioning = TRUE;
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfoW(MonitorFromPoint(c->anchor, MONITOR_DEFAULTTONEAREST), &m);
    RECT r = m.rcWork;
    int width = min(scale(c, c == &player ? reading.width : 356), r.right - r.left);
    if (c == &player)
        wrap_passage(width, MulDiv(r.bottom - r.top, 96, c->dpi));
    int height = min(scale(c, card_height(c)), r.bottom - r.top);
    int x = c->anchor.x, y = c->anchor.y;
    if (!c->placed) {
        x += scale(c, 8);
        y += scale(c, 12);
        if (y + height > r.bottom)
            y = c->above - height - scale(c, 8);
    }
    x = max(r.left, min(x, r.right - width));
    y = max(r.top, min(y, r.bottom - height));
    // Dictionary cards stay at the word or hover point, even over pinned cards.
    if (!c->data && !c->placed && overlaps(c, (RECT){x, y, x + width, y + height})) {
        // Search nearby positions first. Keep a header visible even when crowded.
        int gap = scale(c, 10), best = INT_MAX, bx = x, by = y;
        for (int i = 0; i < 9; i++) {
            int tx = max(r.left, min(x + (i % 3 - 1) * (width + gap), r.right - width));
            int ty = max(r.top, min(y + (i / 3 - 1) * (height + gap), r.bottom - height));
            int distance = abs(tx - x) + abs(ty - y);
            if (distance < best && !overlaps(c, (RECT){tx, ty, tx + width, ty + height})) {
                best = distance;
                bx = tx;
                by = ty;
            }
        }
        if (best == INT_MAX) {
            int d = scale(c, 36);
            bx = x + d + width <= r.right ? x + d : max(r.left, x - d);
            by = y + d + height <= r.bottom ? y + d : max(r.top, y - d);
        }
        x = bx;
        y = by;
    }
    c->placed = TRUE;
    c->anchor = (POINT){x, y};
    SetWindowPos(c->h, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    c->positioning = FALSE;
    InvalidateRect(c->h, NULL, FALSE);
}
static void show(Card *c) {
    if (!c->h) {
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = card_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.lpszClassName = L"RuKeyboard.Learning";
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        RegisterClassW(&wc);
        c->h = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                               wc.lpszClassName, L"RuKeyboard", WS_POPUP | WS_CLIPCHILDREN, c->anchor.x, c->anchor.y,
                               1, 1, NULL, NULL, wc.hInstance, c);
        if (!c->h)
            return;
    }
    c->dpi = window_dpi(c->h);
    shape(c->h);
    measure_entry(c);
    position(c);
    if (c->dpi != window_dpi(c->h)) {
        c->dpi = window_dpi(c->h);
        measure_entry(c);
        position(c);
    }
    if (c != &player && !c->pin)
        SetTimer(c->h, 1, 60, NULL);
}
static void close_card(Card *c) {
    if (c == &player)
        leave_definition();
    if (c == definition) {
        definition = NULL;
        playback_leave();
        reading.looking = FALSE;
    }
    BOOL dynamic = c->data != NULL;
    if (dynamic) {
        Card **link = &lookups;
        while (*link && *link != c)
            link = &(*link)->next;
        if (*link)
            *link = c->next;
    }
    if (c == &player && reading.mouse)
        UnhookWindowsHookEx(reading.mouse);
    if (c->h)
        DestroyWindow(c->h);
    if (c == &player) {
        if (reading.font)
            DeleteObject(reading.font);
        SecureZeroMemory(&reading, sizeof(reading));
    }
    if (dynamic) {
        SecureZeroMemory(c->data, sizeof(Results));
        free(c->data);
    }
    if (c == &player)
        SecureZeroMemory(replay, sizeof(replay));
    SecureZeroMemory(c, sizeof(*c));
    if (dynamic)
        free(c);
}
static void leave_definition(void) {
    if (!reading.looking && !definition) return;
    reading.looking = FALSE;
    playback_leave();
    Card *old = definition;
    definition = NULL;
    if (old && !old->pin) close_card(old);
}
void popup_inline(Results *data, LPCWSTR word, POINT cursor, Display settings) {
    if (!reading.looking || !player.h) {
        free(data);
        playback_leave();
        return;
    }
    settings.pinned = settings.pronounce = FALSE;

    popup_result(data, word, cursor, cursor.y, settings);
    if (lookups && lookups->data == data)
        definition = lookups;
    else
        leave_definition();
}
static void prune(BOOL keep, Display settings) {
    for (Card *c = lookups, *next; c; c = next) {
        next = c->next;
        if (!keep || !c->pin)
            close_card(c);
        else {
            c->options = settings;
            measure_entry(c);
            position(c);
        }
    }
}
void popup_settings(BOOL enabled, Display settings) {
    prune(enabled, settings);
    close_card(&player);
    close_card(&notice);
}
void popup_close(void) {
    popup_settings(FALSE, (Display){0});
}
static void refresh_card(Card *c) {
    if (c->h) {
        shape(c->h);
        InvalidateRect(c->h, NULL, FALSE);
    }
}
void popup_refresh(void) {
    for (Card *c = lookups; c; c = c->next)
        refresh_card(c);
    refresh_card(&player);
    refresh_card(&notice);
}
void popup_result(Results *data, LPCWSTR input, POINT point, LONG top, Display settings) {
    Card *c = calloc(1, sizeof(*c));
    if (!c) {
        free(data);
        popup_message(L"Could not open another word.");
        return;
    }
    for (Card *old = lookups, *next; old; old = next) {
        next = old->next;
        if (!old->pin)
            close_card(old);
    }
    close_card(&notice);
    c->data = data;
    c->options = settings;
    c->pin = settings.pinned;
    c->anchor = point;
    c->above = top;
    lstrcpynW(c->text, input, 128);
    if (!reading.looking) note_word(&data->entries[0],FALSE);
    c->next = lookups;
    lookups = c;
    show(c);
    if (!c->h)
        close_card(c);
}
void popup_message(LPCWSTR msg) {
    close_card(&notice);
    GetCursorPos(&notice.anchor);
    notice.above = notice.anchor.y;
    lstrcpynW(notice.text, msg, 512);
    show(&notice);
    if (notice.h)
        SetTimer(notice.h, 2, 9000, NULL);
}
void popup_player(LPCWSTR text, PlayerState state, int pass, int total) {
    if (text && text != replay) {
        SecureZeroMemory(replay, sizeof(replay));
        lstrcpynW(replay, text, ARRAYSIZE(replay));
    }
    if (!replay[0])
        return;
    if (!text && player.state == state && player.pass == pass && player.total == total)
        return;
    if (text || state > PLAYER_PAUSED || state == PLAYER_WAITING) {
        SecureZeroMemory(player.text, sizeof(player.text));
        reading.length = 0;
    }
    if (text) {
        leave_definition();
        reading.speechBase = reading.offset = reading.sentence = reading.top = 0;
        reading.deferred = reading.manual = FALSE;
        reading.hoverWord = reading.pressedWord = reading.lookupWord = -1;
        reading.wheel = 0;
        reading.sentences = sentence_starts(replay, reading.starts);
        reading.spoken = reading_text(replay, reading.positions);
        if (text != replay) {
            reading.width = reading.full && wcslen(replay) > 85 ? 496 : 380;
            reading.customHeight = 0;
        }
    }
    player.state = state;
    player.pass = pass;
    player.total = total;
    if (!player.h) {
        GetCursorPos(&player.anchor);
        player.above = player.anchor.y;
        show(&player);
        if (!player.h)
            return;
        reading.mouse = SetWindowsHookExW(WH_MOUSE_LL, outside_click, GetModuleHandleW(NULL), 0);
        reading.escape = !!(GetAsyncKeyState(VK_ESCAPE) & 0x8000);
        SetTimer(player.h, 4, 35, NULL);
    } else if (text)
        position(&player);
    InvalidateRect(player.h, NULL, FALSE);
}
void popup_word(LPCWSTR text, UINT offset, UINT length) {
    if (!player.h || player.state > PLAYER_PAUSED || offset > TEXT_LIMIT || length > TEXT_LIMIT - offset)
        return;
    if (reading.full) {
        if (!length) return;
        offset += reading.speechBase;
        if (offset > reading.spoken || length > reading.spoken - offset) return;
        UINT start = reading.positions[offset], size = reading.positions[offset + length] - start;
        if (start != reading.offset || size != reading.length)
            mark_position(start, size);
        return;
    }
    length = min(length, ARRAYSIZE(player.text) - 1);
    if (wcslen(player.text) == length && !wcsncmp(player.text, text + offset, length))
        return;
    SecureZeroMemory(player.text, sizeof(player.text));
    wmemcpy(player.text, text + offset, length);
    InvalidateRect(player.h, NULL, FALSE);
}

typedef struct {
    Card *c;
    HDC dc;
    HFONT font[3];
    const Palette *p;
} Paint;
static void block(HDC dc, RECT r, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, GetStockObject(DC_BRUSH));
}
static void line(Paint *a, int x, int y, int w, int h, int style, LPCWSTR text, int id) {
    Card *c = a->c;
    RECT r = {scale(c, x), scale(c, y), scale(c, x + w), scale(c, y + h)};
    if (id > 0) {
        c->button[id] = r;
        if (c->hover == id || (id == PIN && c->pin))
            block(a->dc, r, c->down == id || id == PIN ? a->p->selected : a->p->hover);
    }
    SelectObject(a->dc, a->font[style]);
    COLORREF muted = ((a->p->base & 0xfefefe) >> 1) + ((a->p->ink & 0xfefefe) >> 1);
    SetTextColor(a->dc, id < 0 ? muted : id || style == 1 ? a->p->accent : a->p->ink);
    DrawTextW(a->dc, text, -1, &r,
              DT_NOPREFIX | DT_END_ELLIPSIS | (id ? DT_CENTER : 0) |
                  (h > 40 ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER));
}
static void paragraph(Paint *a, int y, int width, int height, int style, LPCWSTR text) {
    Card *c = a->c;
    RECT r = {scale(c, 14), scale(c, y), scale(c, 14 + width), scale(c, y + height)};
    SelectObject(a->dc, a->font[style]);
    SetTextColor(a->dc, a->p->ink);
    DrawTextW(a->dc, text, -1, &r, DT_NOPREFIX | DT_WORDBREAK | DT_END_ELLIPSIS | direction(text));
}
static void paint_passage(Paint *a) {
    int w = reading.width, h = reading.height;
    SelectObject(a->dc, reading.font);
    UINT first = reading.starts[reading.sentence], last = reading.starts[reading.sentence+1];
    for (int n = 0; n < reading.visible && reading.top+n < reading.rows; ++n) {
        int row = reading.top+n, y = 96 + n*reading.lineHeight;
        UINT start = reading.row[row].start, end = reading.row[row].end;
        int left = px_read(14);
        for (UINT i = start; i < end;) {
            BOOL word = i >= reading.offset && i < reading.offset+reading.length;
            BOOL sentence = reading.sentences > 1 && i >= first && i < last;
            UINT next = end;
            UINT boundaries[] = {first, last, reading.offset, reading.offset+reading.length};
            for (size_t j = 0; j < ARRAYSIZE(boundaries); ++j)
                if (boundaries[j] > i && boundaries[j] < next) next = boundaries[j];
            RECT r = {left, px_read(y), px_read(14)+reading.advance[next-1],
                      px_read(y+reading.lineHeight-2)};
            if (word || sentence)
                block(a->dc, r, word ? a->p->accent : a->p->hover);
            SetTextColor(a->dc, word ? a->p->base : a->p->ink);
            ExtTextOutW(a->dc, left, px_read(y+2), ETO_CLIPPED, &r, replay+i, next-i, NULL);
            left = r.right;
            i = next;
        }
    }
    if (reading.rows > reading.visible) {
        int track = px_read(reading.visible*reading.lineHeight);
        int thumb = max(px_read(10), track * reading.visible / reading.rows);
        int top = px_read(96) + (track-thumb)*reading.top/(reading.rows-reading.visible);
        block(a->dc, (RECT){px_read(w-12), top, px_read(w-8), top+thumb}, a->p->accent);
    }
    if (reading.rows > 1 || reading.sentences > 1) {
        WCHAR progress[40];
        wsprintfW(progress, L"%u / %u", reading.sentence+1, reading.sentences);
        line(a, 9, h-37, 76, 30, 0, progress, 0);
        line(a, 88, h-37, 72, 30, 0, L"Previous", reading.sentence ? BACK_SENTENCE : -1);
        line(a, 162, h-37, 63, 30, 0, L"Repeat", AGAIN);
        line(a, 227, h-37, 48, 30, 0, L"Next",
             reading.sentence+1 < reading.sentences ? FORWARD_SENTENCE : -1);
        if (reading.manual)
            line(a, w-97, h-37, 68, 30, 0, L"Follow", FOLLOW);
    }
    for (int i = 4; i <= 12; i += 4)
        for (int j = 4; j <= i; j += 4)
            block(a->dc, (RECT){px_read(w-j-3), px_read(h-19+i), px_read(w-j-1),
                                px_read(h-17+i)}, a->p->ink);
}
static void paint_player(Paint *a) {
    Card *c = a->c;
    static LPCWSTR states[] = {L"Starting…", L"Speaking", L"Waiting", L"Pausing…", L"Paused",
                               L"Stopping…", L"Stopped", L"Finished", L"Unavailable"};
    BOOL active = c->state <= PLAYER_PAUSED;
    WCHAR status[64], rate[32];
    int w = reading.width;
    if (reading.deferred && c->state == PLAYER_SPEAKING)
        lstrcpyW(status, L"Speed on replay");
    else if (c->total > 1 && c->pass > 0)
        wsprintfW(status, L"%s  ·  %d / %d", states[c->state], c->pass, c->total);
    else
        lstrcpynW(status, states[c->state], ARRAYSIZE(status));
    line(a, 14, 6, 116, 22, 2, L"RuSpeak", 0);
    line(a, 14, 28, 122, 21, 0, status, 0);
    line(a, w-240, 10, 58, 36, 0, c->pin ? L"Unpin" : L"Pin", PIN);
    if (c->state != PLAYER_STOPPING) {
        block(a->dc, (RECT){px_read(w-178),px_read(10),px_read(w-102),px_read(46)}, a->p->selected);
        line(a, w-178, 10, 76, 36, 0, c->state == PLAYER_FAILED ? L"Retry" :
             !active ? L"Replay" : (c->state == PLAYER_PAUSED || c->state == PLAYER_PAUSING) ? L"Resume" : L"Pause", REPLAY);
    }
    if (active) line(a, w-100, 10, 54, 36, 0, L"Stop", STOP);
    line(a, w-43, 10, 34, 36, 2, L"×", CLOSE);
    if (neuralRate) {
        int percent = tiny_percent(reading.rate);
        wsprintfW(rate, L"%d.%02d×", percent / 100, percent % 100);
    } else wsprintfW(rate, L"Speed %s%d", reading.rate > 0 ? L"+" : L"", reading.rate);
    line(a, 10, 54, 82, 32, 0, L"− Slower", reading.rate > -10 ? SLOWER : -1);
    line(a, 94, 54, 86, 32, 0, reading.rate ? rate : L"Normal", NORMAL);
    line(a, 182, 54, 78, 32, 0, L"Faster +", reading.rate < 10 ? FASTER : -1);
    block(a->dc, (RECT){px_read(12), px_read(89), px_read(w-12), px_read(89)+1}, a->p->line);
    if (reading.full) {
        line(a, w-100, 54, 42, 32, 0, L"A−", reading.size > 14 ? SMALLER : -1);
        line(a, w-54, 54, 42, 32, 2, L"A+", reading.size < 30 ? LARGER : -1);
        paint_passage(a);
    } else
        line(a, 14, 92, w-28, 32, *c->text ? 1 : 0, *c->text ? c->text : active ? replay : L"", 0);
}
static void paint(Card *c) {
    PAINTSTRUCT ps;
    HDC target = BeginPaint(c->h, &ps), dc = CreateCompatibleDC(target);
    RECT r;
    GetClientRect(c->h, &r);
    HBITMAP buffer = CreateCompatibleBitmap(target, r.right, r.bottom);
    HGDIOBJ bitmap = SelectObject(dc, buffer), old = GetCurrentObject(dc, OBJ_FONT);
    Paint a = {c, dc, {0}, palette()};
    for (int i = 0; i < 3; i++)
        a.font[i] = make_font(c, i);
    SetBkMode(dc, TRANSPARENT);
    block(dc, r, a.p->line);
    InflateRect(&r, -1, -1);
    block(dc, r, a.p->base);
    ZeroMemory(c->button, sizeof(c->button));
    if (c == &player) {
        paint_player(&a);
    } else {
        BOOL showFA = c->data && c->options.language != LANG_EN &&
                      *c->data->entries[c->page].field[FA_GLOSS];
        line(&a, 12, 2, showFA ? 120 : 218, 30, 0, c == &notice ? L"RuKeyboard" : c->text, 0);
        if (c->data) line(&a, showFA ? 132 : 232, 2, 31, 30, 2,
                          starred(&c->data->entries[c->page]) ? L"★" : L"☆", STAR);
        if (showFA) line(&a, 166, 2, 94, 30, 0, L"Copy فارسی", COPY_FA);
        line(&a, 318, 2, 32, 30, 2, L"×", CLOSE);
        block(dc, (RECT){1, scale(c, 34), r.right, scale(c, 34) + 1}, a.p->line);
        if (c == &notice)
            line(&a, 14, 46, 328, 95, 0, c->text, 0);
        else {
            Display o = c->options;
            WCHAR(*f)[512] = c->data->entries[c->page].field;
            WCHAR form[512], lemma[512], example[512];
            wcscpy(form, f[FORM]);
            wcscpy(lemma, f[LEMMA]);
            wcscpy(example, f[EXAMPLE]);
            if (!o.stress) {
                unstress(form);
                unstress(lemma);
                unstress(example);
            }
            line(&a, 264, 2, 54, 30, 0, c->pin ? L"Unpin" : L"Pin", PIN);
            line(&a, 14, 39, 268, 34, 1, form, 0);
            int offset = *c->transcription ? 24 : 0;
            if (offset) {
                line(&a, 14, 73, 261, 23, 0, c->transcription, 0);
                line(&a, 282, 73, 64, 23, 0, c->copiedReading ? L"Copied" : L"Copy [ ]",
                     COPY_TRANSCRIPTION);
            }
            if (different_form(c)) {
                line(&a, 14, 74 + offset, 125, 24, 0, L"Dictionary form", 0);
                line(&a, 142, 74 + offset, o.pronounce ? 135 : 200, 24, 2, lemma, 0);
                if (o.pronounce)
                    line(&a, 282, 72 + offset, 64, 26, 0, L"Play", PLAYLEMMA);
            }
            if (o.pronounce)
                line(&a, 282, 41, 64, 28, 0, L"Play", PLAYFORM);
            int primary = c->gloss - c->secondGloss;
            paragraph(&a, gloss_y(c), 328, primary, 2, c->meaning);
            if (c->secondGloss)
                paragraph(&a, gloss_y(c) + primary, 328, c->secondGloss, 2, c->other);
            if (c->grammar)
                paragraph(&a, gloss_y(c) + 8 + c->gloss, 328, c->grammar, 0, c->label);
            int y = toolbar(c);
            if (c->expanded && c->example) {
                block(dc, (RECT){1, scale(c, y + 38), r.right, scale(c, y + 38) + 1}, a.p->line);
                paragraph(&a, y + 52, o.pronounce ? 260 : 328, c->example, 2, example);
                if (o.pronounce)
                    line(&a, 282, y + 46, 64, 28, 0, L"Play", PLAYEXAMPLE);
                int top = y + 52 + max(28, c->example);
                int mainHeight = c->translation - c->secondTranslation;
                if (mainHeight) paragraph(&a, top, 328, mainHeight, 0, c->caption);
                if (c->secondTranslation)
                    paragraph(&a, top + mainHeight, 328, c->secondTranslation, 0, c->otherCaption);
            }
            block(dc, (RECT){1, scale(c, y - 3), r.right, scale(c, y - 3) + 1}, a.p->line);
            line(&a, 4, y, 50, 32, 0, L"Copy", COPY);
            line(&a, 56, y, 61, 32, 0, L"Words", WORDS);
            if (c->data->count > 1) {
                WCHAR page[32];
                wsprintfW(page, L"%d / %d%s", c->page + 1, c->data->count,
                          c->data->more ? L"+" : L"");
                line(&a, 118, y, 30, 32, 2, L"‹", PREV);
                line(&a, 151, y, 68, 32, 0, page, 0);
                line(&a, 220, y, 30, 32, 2, L"›", NEXT);
            }
            if (c->example)
                line(&a, 251, y, 101, 32, 0, c->expanded ? L"Hide ▴" : L"Example ▾", DETAILS);
        }
    }
    BitBlt(target, 0, 0, r.right + 1, r.bottom + 1, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    for (int i = 0; i < 3; i++)
        DeleteObject(a.font[i]);
    SelectObject(dc, bitmap);
    DeleteObject(buffer);
    DeleteDC(dc);
    EndPaint(c->h, &ps);
}
static BOOL copy_text(HWND owner, LPCWSTR text) {
    SIZE_T size = (wcslen(text) + 1) * sizeof(WCHAR);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, size);
    void *ptr = mem ? GlobalLock(mem) : NULL;
    if (ptr) {
        memcpy(ptr, text, size);
        GlobalUnlock(mem);
        if (OpenClipboard(owner)) {
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, mem))
                mem = NULL;
            CloseClipboard();
        }
    }
    if (mem || !ptr) {
        if (mem)
            GlobalFree(mem);
        popup_message(L"Could not copy to the clipboard.");
        return FALSE;
    }
    return TRUE;
}
static void copy_entry(Card *c) {
    WCHAR text[4200] = {0};
    WCHAR (*f)[512] = c->data->entries[c->page].field;
    LPCWSTR parts[] = {f[FORM], f[LEMMA], c->meaning, c->other,
                       c->options.grammar ? c->label : L"", f[EXAMPLE], c->caption, c->otherCaption};
    for (int i = 0; i < (c->options.examples ? ARRAYSIZE(parts) : 5); i++) {
        LPCWSTR field = parts[i];
        if (!*field) continue;
        if (*text)
            StringCchCatW(text, ARRAYSIZE(text), L"\r\n");
        StringCchCatW(text, ARRAYSIZE(text), field);
    }
    if (!c->options.stress)
        unstress(text);
    copy_text(c->h, text);
}
static void action(Card *c, int id) {
    switch (id) {
    case CLOSE:
        if (c == &player) {
            playback_stop();
            playback_closed();
        }
        close_card(c);
        return;
    case SMALLER:
    case LARGER:
        if ((id == LARGER && reading.size >= 30) || (id == SMALLER && reading.size <= 14))
            return;
        reading.size += id == LARGER ? 2 : -2;
        position(c);
        break;
    case FOLLOW:
        reading.manual = FALSE;
        follow_word();
        break;
    case AGAIN:
        read_range(reading.starts[reading.sentence], reading.starts[reading.sentence+1]);
        break;
    case BACK_SENTENCE:
    case FORWARD_SENTENCE: {
        int index = (int)reading.sentence + (id == BACK_SENTENCE ? -1 : 1);
        if (index >= 0 && (UINT)index < reading.sentences)
            read_range(reading.starts[index], lstrlenW(replay));
        break;
    }
    case NORMAL:
    case SLOWER:
    case FASTER:
        if ((id == FASTER && reading.rate >= 10) || (id == SLOWER && reading.rate <= -10))
            return;
        reading.rate = id == NORMAL ? 0 : reading.rate + (id == FASTER ? 1 : -1);
        playback_speed(reading.rate);
        break;
    case STOP:
        playback_stop();
        return;
    case REPLAY:
        if (c->state <= PLAYER_PAUSED)
            playback_pause();
        else
            pronounce(replay);
        return;
    case WORDS:
        if (shelf) SetForegroundWindow(shelf);
        else if (wordOwner) PostMessageW(wordOwner,OPEN_WORDS,0,0);
        return;
    case STAR:
        note_word(&c->data->entries[c->page],TRUE);
        return;
    case PIN:
        c->pin = !c->pin;
        if (c == &player) break;
        if (c->pin)
            KillTimer(c->h, 1);
        else
            SetTimer(c->h, 1, 60, NULL);
        break;
    case DETAILS:
        if (!c->example)
            return;
        c->expanded = !c->expanded;
        position(c);
        break;
    case PREV:
    case NEXT:
        c->copiedReading = FALSE;
        c->page = (c->page + c->data->count + (id == NEXT ? 1 : -1)) % c->data->count;
        if (c!=definition && c->data->count>1) note_word(&c->data->entries[c->page],FALSE);
        measure_entry(c);
        position(c);
        break;
    case COPY_FA:
        copy_text(c->h, c->data->entries[c->page].field[FA_GLOSS]);
        break;
    case COPY_TRANSCRIPTION:
        if (*c->transcription && copy_text(c->h, c->transcription))
            c->copiedReading = SetTimer(c->h, 5, 1100, NULL) != 0;
        break;
    case COPY:
        copy_entry(c);
        break;
    case PLAYFORM:
    case PLAYLEMMA:
    case PLAYEXAMPLE:
        pronounce(c->data->entries[c->page].field[id == PLAYFORM    ? FORM
                                                  : id == PLAYLEMMA ? LEMMA
                                                                    : EXAMPLE]);
        break;
    }
    InvalidateRect(c->h, NULL, FALSE);
}
static BOOL grip(Card *c, POINT p) {
    return (c->pin || c == &player) && p.x >= 0 && p.y >= 0 &&
           p.y < scale(c, c == &player ? 54 : 34) &&
           p.x < scale(c, c == &player ? reading.width : 356);
}
static int button_at(Card *c, POINT p) {
    for (int i = 1; i <= STOP; i++)
        if (PtInRect(&c->button[i], p))
            return i;
    return 0;
}
// Attract facing edges only. Align the ends of the same pair when close,
// so a distant card or an overlapping stack cannot pull the window sideways.
static int nearer(int a, int b) {
    return abs(a) <= abs(b) ? a : b;
}
static void snap_pair(RECT moving, RECT target, int threshold, int *best, POINT *offset) {
    int dx = nearer(target.left - moving.right, target.right - moving.left);
    int dy = nearer(target.top - moving.bottom, target.bottom - moving.top);
    BOOL side = abs(dx) <= threshold && moving.top < target.bottom && moving.bottom > target.top;
    BOOL stack = abs(dy) <= threshold && moving.left < target.right && moving.right > target.left;
    if (!side && !stack)
        return;
    if (side && (!stack || abs(dx) <= abs(dy))) {
        dy = nearer(target.top - moving.top, target.bottom - moving.bottom);
        if (abs(dy) > threshold) dy = 0;
    } else {
        dx = nearer(target.left - moving.left, target.right - moving.right);
        if (abs(dx) > threshold) dx = 0;
    }
    int distance = dx * dx + dy * dy;
    if (distance < *best) {
        *best = distance;
        *offset = (POINT){dx, dy};
    }
}
static POINT snap_cards(Card *c, POINT next, int width, int height) {
    if (!c->pin) return next;
    RECT moving = {next.x, next.y, next.x + width, next.y + height};
    POINT offset = {0};
    int best = INT_MAX;
    for (Card *other = &player; other; other = other == &player ? lookups : other->next) {
        RECT target;
        if (other != c && other->pin && other->h && GetWindowRect(other->h, &target))
            snap_pair(moving, target, scale(c, SNAP_DISTANCE), &best, &offset);
    }
    return (POINT){next.x + offset.x, next.y + offset.y};
}
static void move_card(Card *c) {
    POINT p;
    if (!GetCursorPos(&p))
        return;
    POINT next = {p.x - c->grab.x, p.y - c->grab.y};
    if (next.x == c->anchor.x && next.y == c->anchor.y)
        return;
    // Snap against visible edges, including when a dictionary example is collapsed.
    RECT actual;
    if (!GetWindowRect(c->h, &actual)) return;
    int width = actual.right - actual.left, height = actual.bottom - actual.top;
    next = snap_cards(c, next, width, height);
    MONITORINFO m = {sizeof(m)};
    if (!GetMonitorInfoW(MonitorFromPoint(next, MONITOR_DEFAULTTONEAREST), &m))
        return;
    RECT r = m.rcWork;
    next.x = max(r.left, min(next.x, r.right - width));
    next.y = max(r.top, min(next.y, r.bottom - height));
    if (next.x == c->anchor.x && next.y == c->anchor.y)
        return;
    c->anchor = next;
    SetWindowPos(c->h, NULL, next.x, next.y, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
static BOOL resize_corner(POINT p) {
    return reading.full && p.x >= px_read(reading.width-20) && p.y >= px_read(reading.height-20);
}
static void player_tick(void) {
    BOOL escape = !!(GetAsyncKeyState(VK_ESCAPE) & 0x8000);
    POINT p;
    if (!GetCursorPos(&p)) return;
    if ((escape && !reading.escape) ||
        (!reading.mouse && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) &&
         !player.dragging && !reading.sizing && outside_player(p))) {
        action(&player, CLOSE);
        return;
    }
    reading.escape = escape;
    DWORD now = GetTickCount();
    if (definition && inside(definition->h, p)) {
        reading.leaveTime = now;
        return;
    }
    ScreenToClient(player.h, &p);
    int index = word_at(p);
    if (reading.looking) {
        if (index == reading.lookupWord) reading.leaveTime = now;
        else if (now - reading.leaveTime > 420) leave_definition();
        return;
    }
    if (index < 0 || reading.hoverWord != index || player.dragging || reading.sizing ||
        player.down || now - reading.hoverTime < 650) return;
    reading.hoverWord = -1;
    UINT end = index;
    while (word_part(replay, end)) ++end;
    if (end-index > 127) return;
    WCHAR word[128] = {0};
    wmemcpy(word, replay+index, end-index);
    if (russian_text(word) && playback_lookup(word)) {
        reading.looking = TRUE;
        reading.lookupWord = index;
        reading.leaveTime = now;
    }
}
static LRESULT CALLBACK card_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    Card *c = (Card *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        c = ((CREATESTRUCTW *)lp)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)c);
        c->h = h;
    }
    if (!c)
        return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_PAINT:
        paint(c);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DPICHANGED:
        c->dpi = HIWORD(wp);
        measure_entry(c);
        position(c);
        return 0;
    case WM_DISPLAYCHANGE:
        position(c);
        return 0;
    case WM_SETCURSOR: {
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(h, &p);
        if (c == &player && resize_corner(p)) {
            SetCursor(LoadCursorW(NULL, IDC_SIZENWSE));
            return TRUE;
        }
        if (c == &player && (on_scrollbar(p) || word_at(p) >= 0)) {
            SetCursor(LoadCursorW(NULL, IDC_HAND));
            return TRUE;
        }
        if (grip(c, p) && !button_at(c, p)) {
            SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
            return TRUE;
        }
        if (button_at(c, p)) {
            SetCursor(LoadCursorW(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    }
    case WM_MOUSEWHEEL:
        if (c == &player && reading.rows > reading.visible) {
            reading.wheel += GET_WHEEL_DELTA_WPARAM(wp);
            int steps = reading.wheel / WHEEL_DELTA;
            reading.wheel %= WHEEL_DELTA;
            if (steps) {
                reading.top = max(0, min(reading.rows-reading.visible, reading.top-steps*3));
                reading.manual = TRUE;
                reading.hoverWord = -1;
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        break;
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED:
        if (c == &player) {
            reading.sizing = reading.scrolling = FALSE;
            reading.pressedWord = -1;
        }
        KillTimer(h, 3);
        c->dragging = c->dragPending = FALSE;
        c->down = 0;
        return 0;
    case WM_MOUSELEAVE:
        if (c == &player) reading.hoverWord = -1;
        c->hover = 0;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        // A title button remains clickable until the pointer crosses the drag threshold.
        if (c->dragPending && msg == WM_MOUSEMOVE &&
            (abs(p.x - c->grab.x) >= GetSystemMetrics(SM_CXDRAG) ||
             abs(p.y - c->grab.y) >= GetSystemMetrics(SM_CYDRAG))) {
            c->dragPending = FALSE;
            c->dragging = TRUE;
            c->down = c->hover = 0;
            SetTimer(h, 3, 16, NULL);
            InvalidateRect(h, NULL, FALSE);
        }
        if (c == &player && !c->dragging && !c->dragPending) {
            if (msg == WM_LBUTTONDOWN && on_scrollbar(p)) {
                reading.scrolling = TRUE;
                SetCapture(h);
            }
            if (reading.scrolling) {
                scroll_to(p);
                if (msg == WM_LBUTTONUP || !(wp & MK_LBUTTON)) {
                    reading.scrolling = FALSE;
                    ReleaseCapture();
                }
                return 0;
            }
            if (msg == WM_LBUTTONDOWN && resize_corner(p)) {
                reading.sizing = TRUE;
                SetCapture(h);
                return 0;
            }
            if (reading.sizing) {
                if (msg == WM_LBUTTONUP || !(wp & MK_LBUTTON)) {
                    reading.sizing = FALSE;
                    ReleaseCapture();
                } else {
                    reading.width = max(380, min(960, MulDiv(p.x,96,c->dpi)+8));
                    reading.customHeight = max(135, min(900, MulDiv(p.y,96,c->dpi)+8));
                    position(c);
                }
                return 0;
            }
            int index = word_at(p);
            if (msg == WM_MOUSEMOVE && index != reading.hoverWord) {
                reading.hoverWord = index;
                reading.hoverTime = GetTickCount();
            }
            if (msg == WM_LBUTTONDOWN && index >= 0) {
                reading.pressedWord = index;
                SetCapture(h);
                return 0;
            }
            if (msg == WM_LBUTTONUP && reading.pressedWord >= 0) {
                int pressed = reading.pressedWord;
                reading.pressedWord = reading.hoverWord = -1;
                ReleaseCapture();
                if (index == pressed) read_range(index, lstrlenW(replay));
                return 0;
            }
        }
        if (msg == WM_LBUTTONDOWN && grip(c, p)) {
            c->grab = p;
            c->dragPending = button_at(c, p) != 0;
            if (!c->dragPending) {
                c->dragging = TRUE;
                c->down = 0;
                SetCapture(h);
                SetTimer(h, 3, 16, NULL);
                return 0;
            }
        }
        if (c->dragging) {
            if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP)
                move_card(c);
            if (msg == WM_LBUTTONUP) {
                c->dragging = FALSE;
                KillTimer(h, 3);
                ReleaseCapture();
            }
            return 0;
        }
        int id = button_at(c, p);
        if (msg == WM_MOUSEMOVE) {
            TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, h, 0};
            TrackMouseEvent(&track);
            if (id == c->hover)
                return 0;
            c->hover = id;
        } else if (msg == WM_LBUTTONDOWN) {
            c->down = id;
            SetCapture(h);
        } else {
            int was = c->down;
            c->dragPending = FALSE;
            c->down = 0;
            ReleaseCapture();
            if (id && id == was) {
                action(c, id);
                return 0;
            }
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_TIMER: {
        if (wp == 5) {
            KillTimer(h, 5);
            c->copiedReading = FALSE;
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (c == &player && wp == 4) {
            player_tick();
            return 0;
        }
        if (wp == 3) {
            if (c->dragging)
                move_card(c);
            if (!(GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) &
                  0x8000)) {
                c->dragging = FALSE;
                KillTimer(h, 3);
                if (GetCapture() == h)
                    ReleaseCapture();
            }
            return 0;
        }
        POINT p;
        GetCursorPos(&p);
        if (wp == 2 || ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) && !c->pin) ||
            (!c->pin && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) && WindowFromPoint(p) != h &&
             WindowFromPoint(p) != player.h))
            close_card(c);
        return 0;
    }
    case WM_CLOSE:
        action(c, CLOSE);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
