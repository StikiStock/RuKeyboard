#define STRSAFE_NO_DEPRECATE
#include "popup.h"
#include "selection.h"
#include "russian.h"
#include <windowsx.h>
#include <strsafe.h>

enum { CLOSE = 1, PIN, COPY, DETAILS, PREV, NEXT, PLAYFORM, PLAYLEMMA, PLAYEXAMPLE, REPLAY, STOP };
typedef struct {
    HWND h;
    UINT dpi;
    RECT button[STOP + 1];
    int hover, down, page;
    BOOL expanded, pin, playing, positioning;
    Display options;
    POINT anchor;
    LONG above;
    Results *data;
    WCHAR text[TEXT_LIMIT + 1];
} Card;
static Card lookup, player, notice;
static LRESULT CALLBACK card_proc(HWND, UINT, WPARAM, LPARAM);
static int scale(Card *c, int x) {
    return MulDiv(x, c->dpi, 96);
}
static int card_height(Card *c) {
    if (c == &player)
        return 44;
    if (c == &notice)
        return 148;
    if (!c->expanded)
        return c->options.grammar ? 236 : 182;
    return c->options.examples && c->data->entries[c->page].field[EXAMPLE][0] ? 326 : 270;
}
static void position(Card *c) {
    if (c->positioning)
        return;
    c->positioning = TRUE;
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfoW(MonitorFromPoint(c->anchor, MONITOR_DEFAULTTONEAREST), &m);
    RECT r = m.rcWork;
    int width = min(scale(c, c == &player ? 260 : 356), r.right - r.left);
    int height = min(scale(c, card_height(c)), r.bottom - r.top);
    int x = c->anchor.x + scale(c, 8), y = c->anchor.y + scale(c, 12);
    if (y + height > r.bottom)
        y = c->above - height - scale(c, 8);
    SetWindowPos(c->h, HWND_TOPMOST, max(r.left, min(x, r.right - width)),
                 max(r.top, min(y, r.bottom - height)), width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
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
                               wc.lpszClassName, L"RuKeyboard", WS_POPUP, c->anchor.x, c->anchor.y,
                               1, 1, NULL, NULL, wc.hInstance, c);
        if (!c->h)
            return;
    }
    c->dpi = window_dpi(c->h);
    shape(c->h);
    position(c);
    if (c->dpi != window_dpi(c->h)) {
        c->dpi = window_dpi(c->h);
        position(c);
    }
    if (c != &player && !c->pin)
        SetTimer(c->h, 1, 60, NULL);
}
static void close_card(Card *c) {
    if (c->h)
        DestroyWindow(c->h);
    if (c->data) {
        SecureZeroMemory(c->data, sizeof(Results));
        free(c->data);
    }
    SecureZeroMemory(c, sizeof(*c));
}
void popup_close(void) {
    close_card(&lookup);
    close_card(&player);
    close_card(&notice);
}
void popup_refresh(void) {
    Card *all[] = {&lookup, &player, &notice};
    for (int i = 0; i < 3; i++)
        if (all[i]->h) {
            shape(all[i]->h);
            InvalidateRect(all[i]->h, NULL, FALSE);
        }
}
void popup_result(Results *data, LPCWSTR input, POINT point, LONG top, Display settings) {
    close_card(&lookup);
    close_card(&notice);
    lookup.data = data;
    lookup.options = settings;
    lookup.pin = settings.pinned;
    lookup.anchor = point;
    lookup.above = top;
    lstrcpynW(lookup.text, input, 128);
    show(&lookup);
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
void popup_player(LPCWSTR text, BOOL playing) {
    if (text && text != player.text) {
        close_card(&player);
        GetCursorPos(&player.anchor);
        player.above = player.anchor.y;
        lstrcpynW(player.text, text, TEXT_LIMIT + 1);
    }
    player.playing = playing;
    if (player.text[0])
        show(&player);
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
static void paint(Card *c) {
    PAINTSTRUCT ps;
    HDC target = BeginPaint(c->h, &ps), dc = CreateCompatibleDC(target);
    RECT r;
    GetClientRect(c->h, &r);
    HBITMAP buffer = CreateCompatibleBitmap(target, r.right, r.bottom);
    HGDIOBJ bitmap = SelectObject(dc, buffer), old = GetCurrentObject(dc, OBJ_FONT);
    Paint a = {c, dc, {0}, palette()};
    for (int i = 0; i < 3; i++)
        a.font[i] = CreateFontW(-scale(c, i == 1   ? 23
                                          : i == 2 ? 16
                                                   : 14),
                                0, 0, 0, i ? 600 : 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                CLEARTYPE_QUALITY, 0, L"Segoe UI");
    SetBkMode(dc, TRANSPARENT);
    block(dc, r, a.p->line);
    InflateRect(&r, -1, -1);
    block(dc, r, a.p->base);
    ZeroMemory(c->button, sizeof(c->button));
    if (c == &player) {
        line(&a, 12, 4, 85, 36, 2, L"RuSpeak", 0);
        line(&a, 98, 4, 65, 36, 0, L"Replay", REPLAY);
        if (c->playing)
            line(&a, 164, 4, 52, 36, 0, L"Stop", STOP);
        line(&a, 220, 4, 34, 36, 2, L"×", CLOSE);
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
            line(&a, 14, 73, 268, 24, 2, lemma, 0);
            if (o.pronounce) {
                line(&a, 282, 41, 64, 28, 0, L"Play", PLAYFORM);
                line(&a, 282, 72, 64, 26, 0, L"Lemma", PLAYLEMMA);
            }
            line(&a, 14, 102, 328, c->expanded ? 58 : 34, 2,
                 *f[GLOSS] ? f[GLOSS] : L"Translation unavailable", 0);
            if (o.grammar)
                line(&a, 14, c->expanded ? 161 : 141, 328, c->expanded ? 64 : 50, 0, f[GRAMMAR], 0);
            if (c->expanded && o.examples && *example) {
                line(&a, 14, 226, 268, 27, 2, example, 0);
                if (o.pronounce)
                    line(&a, 282, 226, 64, 28, 0, L"Play", PLAYEXAMPLE);
                line(&a, 14, 254, 328, 26, 0, f[TRANSLATION], 0);
            }
            int y = card_height(c) - 38;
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
            line(&a, 254, y, 94, 32, 0, c->expanded ? L"Less ▴" : L"Details ▾", DETAILS);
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
    case STOP:
        playback_stop();
        return;
    case REPLAY:
        pronounce(c->text);
        return;
    case PIN:
        c->pin = !c->pin;
        if (c->pin)
            KillTimer(c->h, 1);
        else
            SetTimer(c->h, 1, 60, NULL);
        break;
    case DETAILS:
        c->expanded = !c->expanded;
        position(c);
        break;
    case PREV:
    case NEXT:
        c->page = (c->page + c->data->count + (id == NEXT ? 1 : -1)) % c->data->count;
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
        position(c);
        return 0;
    case WM_DISPLAYCHANGE:
        position(c);
        return 0;
    case WM_CAPTURECHANGED:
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
