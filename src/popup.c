#define STRSAFE_NO_DEPRECATE
#include "popup.h"
#include "selection.h"
#include "speech_text.h"
#include "russian.h"
#include "phonetics.h"
#include <windowsx.h>
#include <strsafe.h>

enum { CLOSE = 1, PIN, COPY, DETAILS, PREV, NEXT, PLAYFORM, PLAYLEMMA, PLAYEXAMPLE, REPLAY, SLOWER, FASTER, STOP };
typedef struct Card {
    struct Card *next;
    HWND h;
    UINT dpi;
    RECT button[STOP + 1];
    int hover, down, page;
    BOOL expanded, pin, positioning, placed, dragging;
    PlayerState state;
    int pass, total;
    POINT grab;
    int gloss, grammar, example, translation;
    Display options;
    WCHAR transcription[TRANSCRIPTION_SIZE];
    POINT anchor;
    LONG above;
    Results *data;
    WCHAR text[512];
} Card;
static Card *lookups, player, notice;
static struct {
    BOOL full;
    int rate;
    HWND edit;
    HFONT font;
    HHOOK mouse;
    UINT positions[TEXT_LIMIT + 1], offset, length;
} reading;

void popup_options(BOOL fullText, int rate) {
    reading.full = fullText;
    reading.rate = rate;
}

// The bar never takes focus, so activation changes cannot detect outside clicks.
static LRESULT CALLBACK outside_click(int code, WPARAM msg, LPARAM data) {
    if (code == HC_ACTION && (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
                              msg == WM_MBUTTONDOWN || msg == WM_XBUTTONDOWN)) {
        RECT bounds;
        if (GetWindowRect(player.h, &bounds) &&
            !PtInRect(&bounds, ((MSLLHOOKSTRUCT *)data)->pt))
            PostMessageW(player.h, WM_CLOSE, 0, 0);
    }
    return CallNextHookEx(NULL, code, msg, data);
}
static WCHAR replay[TEXT_LIMIT + 1];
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
static int measure(Card *c, HDC dc, LPCWSTR text, int width, int cap) {
    if (!*text)
        return 0;
    RECT box = {0, 0, scale(c, width), 0};
    DrawTextW(dc, text, -1, &box, DT_CALCRECT | DT_NOPREFIX | DT_WORDBREAK);
    return min(cap, MulDiv(box.bottom, 96, c->dpi) + 4);
}
// Keep the action row fixed when revealing an example. Reserve its space
// for initial placement and dragging, without padding the collapsed window.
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
    c->gloss = measure(c, dc, *f[GLOSS] ? f[GLOSS] : L"Translation unavailable", 328, 100);
    c->example =
        c->options.examples ? measure(c, dc, f[EXAMPLE], c->options.pronounce ? 260 : 328, 86) : 0;
    SelectObject(dc, normal);
    c->grammar = c->options.grammar ? measure(c, dc, f[GRAMMAR], 328, 84) : 0;
    c->translation = c->example ? measure(c, dc, f[TRANSLATION], 328, 76) : 0;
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
static int card_height(Card *c, BOOL reserve) {
    if (c == &player)
        return reading.full ? 232 : 128;
    if (c == &notice)
        return 148;
    int extra =
        c->example && (reserve || c->expanded) ? 24 + max(28, c->example) + c->translation : 0;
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
    int width = min(scale(c, c == &player ? 334 : 356), r.right - r.left);
    int height = min(scale(c, card_height(c, FALSE)), r.bottom - r.top);
    int reserve = min(scale(c, card_height(c, TRUE)), r.bottom - r.top);
    int x = c->anchor.x, y = c->anchor.y;
    if (!c->placed) {
        x += scale(c, 8);
        y += scale(c, 12);
        if (y + reserve > r.bottom)
            y = c->above - reserve - scale(c, 8);
    }
    x = max(r.left, min(x, r.right - width));
    y = max(r.top, min(y, r.bottom - reserve));
    if (!c->placed && overlaps(c, (RECT){x, y, x + width, y + reserve})) {
        // Search nearby positions first. Keep a header visible even when crowded.
        int gap = scale(c, 10), best = INT_MAX, bx = x, by = y;
        for (int i = 0; i < 9; i++) {
            int tx = max(r.left, min(x + (i % 3 - 1) * (width + gap), r.right - width));
            int ty = max(r.top, min(y + (i / 3 - 1) * (reserve + gap), r.bottom - reserve));
            int distance = abs(tx - x) + abs(ty - y);
            if (distance < best && !overlaps(c, (RECT){tx, ty, tx + width, ty + reserve})) {
                best = distance;
                bx = tx;
                by = ty;
            }
        }
        if (best == INT_MAX) {
            int d = scale(c, 36);
            bx = x + d + width <= r.right ? x + d : max(r.left, x - d);
            by = y + d + reserve <= r.bottom ? y + d : max(r.top, y - d);
        }
        x = bx;
        y = by;
    }
    c->placed = TRUE;
    c->anchor = (POINT){x, y};
    SetWindowPos(c->h, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (c == &player && reading.edit) {
        HFONT old = reading.font;
        reading.font = make_font(c, 2);
        SendMessageW(reading.edit, WM_SETFONT, (WPARAM)reading.font, FALSE);
        if (old)
            DeleteObject(old);
        MoveWindow(reading.edit, scale(c, 14), scale(c, 99), width - scale(c, 28),
                   height - scale(c, 111), TRUE);
    }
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
    if (text || state > PLAYER_PAUSED || state == PLAYER_WAITING)
        SecureZeroMemory(player.text, sizeof(player.text));
    if (text || state > PLAYER_PAUSED || state == PLAYER_WAITING) {
        reading.offset = reading.length = 0;
        if (reading.edit)
            SendMessageW(reading.edit, EM_SETSEL, -1, 0);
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
    }
    if (text && reading.full) {
        if (!reading.edit) {
            reading.edit = CreateWindowExW(WS_EX_NOACTIVATE, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_NOHIDESEL,
                0, 0, 0, 0, player.h, NULL, GetModuleHandleW(NULL), NULL);
            if (!reading.edit)
                reading.full = FALSE;
            position(&player);
        }
        WCHAR display[2 * TEXT_LIMIT + 1];
        reading_text(replay, display, reading.positions);
        SetWindowTextW(reading.edit, display);
        SecureZeroMemory(display, sizeof(display));
    }
    InvalidateRect(player.h, NULL, FALSE);
}
void popup_word(LPCWSTR text, UINT offset, UINT length) {
    if (!player.h || player.state > PLAYER_PAUSED || offset > TEXT_LIMIT || length > TEXT_LIMIT - offset)
        return;
    if (reading.edit) {
        if (offset == reading.offset && length == reading.length)
            return;
        reading.offset = offset;
        reading.length = length;
        SendMessageW(reading.edit, EM_SETSEL, reading.positions[offset],
                     reading.positions[offset + length]);
        SendMessageW(reading.edit, EM_SCROLLCARET, 0, 0);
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
    if (id) {
        c->button[id] = r;
        if (c->hover == id || (id == PIN && c->pin))
            block(a->dc, r, c->down == id || id == PIN ? a->p->selected : a->p->hover);
    }
    SelectObject(a->dc, a->font[style]);
    SetTextColor(a->dc, id || style == 1 ? a->p->accent : a->p->ink);
    DrawTextW(a->dc, text, -1, &r,
              DT_NOPREFIX | DT_END_ELLIPSIS | (id ? DT_CENTER : 0) |
                  (h > 40 ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER));
}
static void paragraph(Paint *a, int y, int width, int height, int style, LPCWSTR text) {
    Card *c = a->c;
    RECT r = {scale(c, 14), scale(c, y), scale(c, 14 + width), scale(c, y + height)};
    SelectObject(a->dc, a->font[style]);
    SetTextColor(a->dc, a->p->ink);
    DrawTextW(a->dc, text, -1, &r, DT_NOPREFIX | DT_WORDBREAK | DT_END_ELLIPSIS);
}
static void paint_player(Paint *a) {
    Card *c = a->c;
    static LPCWSTR states[] = {L"Starting…", L"Speaking", L"Waiting",    L"Paused",
                               L"Stopped",   L"Finished", L"Unavailable"};
    BOOL active = c->state <= PLAYER_PAUSED;
    WCHAR status[64];
    if (c->total > 1 && c->pass > 0)
        wsprintfW(status, L"%s  ·  %d / %d", states[c->state], c->pass, c->total);
    else
        lstrcpynW(status, states[c->state], ARRAYSIZE(status));
    line(a, 14, 7, 125, 23, 2, L"RuSpeak", 0);
    line(a, 14, 31, 138, 22, 0, status, 0);
    block(a->dc, (RECT){scale(c, 154), scale(c, 13), scale(c, 234), scale(c, 49)}, a->p->selected);
    line(a, 154, 13, 80, 36, 0,
         c->state == PLAYER_FAILED   ? L"Retry"
         : !active                   ? L"Replay"
         : c->state == PLAYER_PAUSED ? L"Resume"
                                     : L"Pause",
         REPLAY);
    if (active)
        line(a, 236, 13, 58, 36, 0, L"Stop", STOP);
    line(a, 296, 13, 32, 36, 2, L"×", CLOSE);
    WCHAR rate[24];
    wsprintfW(rate, L"Speed  %s%d", reading.rate > 0 ? L"+" : L"", reading.rate);
    line(a, 14, 56, 90, 32, 0, L"− Slower", reading.rate > -10 ? SLOWER : 0);
    line(a, 131, 56, 88, 32, 0, rate, 0);
    line(a, 230, 56, 90, 32, 0, L"Faster +", reading.rate < 10 ? FASTER : 0);
    if (reading.full)
        return;
    if (*c->text)
        line(a, 14, 90, 306, 32, 1, c->text, 0);
    else
        line(a, 14, 90, 306, 32, 0, active ? replay : L"", 0);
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
        line(&a, 12, 2, 235, 30, 0, c == &notice ? L"RuKeyboard" : c->text, 0);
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
            if (offset)
                line(&a, 14, 73, 328, 23, 0, c->transcription, 0);
            if (different_form(c)) {
                line(&a, 14, 74 + offset, 125, 24, 0, L"Dictionary form", 0);
                line(&a, 142, 74 + offset, o.pronounce ? 135 : 200, 24, 2, lemma, 0);
                if (o.pronounce)
                    line(&a, 282, 72 + offset, 64, 26, 0, L"Play", PLAYLEMMA);
            }
            if (o.pronounce)
                line(&a, 282, 41, 64, 28, 0, L"Play", PLAYFORM);
            paragraph(&a, gloss_y(c), 328, c->gloss, 2,
                      *f[GLOSS] ? f[GLOSS] : L"Translation unavailable");
            if (c->grammar)
                paragraph(&a, gloss_y(c) + 8 + c->gloss, 328, c->grammar, 0, f[GRAMMAR]);
            int y = toolbar(c);
            if (c->expanded && c->example) {
                block(dc, (RECT){1, scale(c, y + 38), r.right, scale(c, y + 38) + 1}, a.p->line);
                paragraph(&a, y + 52, o.pronounce ? 260 : 328, c->example, 2, example);
                if (o.pronounce)
                    line(&a, 282, y + 46, 64, 28, 0, L"Play", PLAYEXAMPLE);
                if (c->translation)
                    paragraph(&a, y + 52 + max(28, c->example), 328, c->translation, 0,
                              f[TRANSLATION]);
            }
            block(dc, (RECT){1, scale(c, y - 3), r.right, scale(c, y - 3) + 1}, a.p->line);
            line(&a, 7, y, 62, 32, 0, L"Copy", COPY);
            if (c->data->count > 1) {
                WCHAR page[32];
                wsprintfW(page, L"%d / %d%s", c->page + 1, c->data->count,
                          c->data->more ? L"+" : L"");
                line(&a, 86, y, 34, 32, 2, L"‹", PREV);
                line(&a, 130, y, 74, 32, 0, page, 0);
                line(&a, 200, y, 34, 32, 2, L"›", NEXT);
            }
            if (c->example)
                line(&a, 244, y, 106, 32, 0, c->expanded ? L"Hide ▴" : L"Example ▾", DETAILS);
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
static void copy_entry(Card *c) {
    WCHAR text[3200] = {0};
    for (int i = 0; i < FIELDS; i++) {
        LPCWSTR field = c->data->entries[c->page].field[i];
        if (!*field || (i == GRAMMAR && !c->options.grammar) ||
            (i >= EXAMPLE && !c->options.examples))
            continue;
        if (*text)
            StringCchCatW(text, ARRAYSIZE(text), L"\r\n");
        StringCchCatW(text, ARRAYSIZE(text), field);
    }
    if (!c->options.stress)
        unstress(text);
    SIZE_T size = (wcslen(text) + 1) * sizeof(WCHAR);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, size);
    void *ptr = mem ? GlobalLock(mem) : NULL;
    if (ptr) {
        memcpy(ptr, text, size);
        GlobalUnlock(mem);
        if (OpenClipboard(c->h)) {
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, mem))
                mem = NULL;
            CloseClipboard();
        }
    }
    if (mem || !ptr) {
        if (mem)
            GlobalFree(mem);
        popup_message(L"Could not copy this entry.");
    }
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
    case SLOWER:
    case FASTER:
        reading.rate += id == FASTER ? 1 : -1;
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
    case PIN:
        c->pin = !c->pin;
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
        c->page = (c->page + c->data->count + (id == NEXT ? 1 : -1)) % c->data->count;
        measure_entry(c);
        position(c);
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
    return (c->pin || c == &player) && p.y >= 0 && p.x >= 0 &&
           p.y < scale(c, c == &player ? 54 : 34) && p.x < scale(c, c == &player ? 150 : 260);
}
static void move_card(Card *c) {
    POINT p;
    if (!GetCursorPos(&p))
        return;
    POINT next = {p.x - c->grab.x, p.y - c->grab.y};
    if (next.x == c->anchor.x && next.y == c->anchor.y)
        return;
    // Keep room for the expanded card without redrawing or changing Z order.
    MONITORINFO m = {sizeof(m)};
    if (!GetMonitorInfoW(MonitorFromPoint(next, MONITOR_DEFAULTTONEAREST), &m))
        return;
    RECT r = m.rcWork;
    next.x = max(r.left, min(next.x, r.right - scale(c, c == &player ? 334 : 356)));
    next.y = max(r.top, min(next.y, r.bottom - scale(c, card_height(c, TRUE))));
    if (next.x == c->anchor.x && next.y == c->anchor.y)
        return;
    c->anchor = next;
    SetWindowPos(c->h, NULL, next.x, next.y, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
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
    case WM_CTLCOLORSTATIC:
        if (c == &player && (HWND)lp == reading.edit) {
            HDC dc = (HDC)wp;
            SetTextColor(dc, palette()->ink);
            SetBkColor(dc, palette()->base);
            SetDCBrushColor(dc, palette()->base);
            return (LRESULT)GetStockObject(DC_BRUSH);
        }
        break;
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
        if (grip(c, p)) {
            SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
            return TRUE;
        }
        for (int i = 1; i <= STOP; i++)
            if (PtInRect(&c->button[i], p)) {
                SetCursor(LoadCursorW(NULL, IDC_HAND));
                return TRUE;
            }
        break;
    }
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED:
        KillTimer(h, 3);
        c->dragging = FALSE;
        c->down = 0;
        return 0;
    case WM_MOUSELEAVE:
        c->hover = 0;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (msg == WM_LBUTTONDOWN && grip(c, p)) {
            c->grab = p;
            c->dragging = TRUE;
            c->down = 0;
            SetCapture(h);
            SetTimer(h, 3, 16, NULL);
            return 0;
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
        int id = 0;
        for (int i = 1; i <= STOP; i++)
            if (PtInRect(&c->button[i], p))
                id = i;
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
