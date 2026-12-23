// UTF-8. All coordinates in the client area are physical pixels.
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <math.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wchar.h>
#include "features.h"
#include "speech.h"

#define TRAY (WM_APP + 1)
#define DEFAULT_KEY MAKEWORD('K', HOTKEYF_CONTROL | HOTKEYF_ALT)
#ifdef RK_TEST
#define TITLE L"RuKeyboardTest"
// Exercise the same registry code without registering a test binary at sign-in.
#define RUN L"Software\\RuKeyboardTest\\MockRun"
#else
#define TITLE L"RuKeyboard"
#define RUN L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#endif
#define CLASS TITLE L".Floating.1"
#define WHITE RGB(255, 255, 255)
enum { LETTER, CAPS, SHIFT, BACK, ENTER, SPACE, STRESS, THEME, SETTINGS, HIDE, QUIT, PHYSICAL };
typedef struct {
    RECT box;
    int action;
    WCHAR text[16], latin[4];
    UINT scan;
} Key;
static Key keys[64];
static int count, hover = -1, down = -1, edge, header, pad, unit, row;
static POINT origin;
static RECT start;
static HWND mainWin, dialog;
static HINSTANCE instance;
static BOOL caps, shift, registered, tracking, added;
static WORD shortcut, candidate;
#define MODE_DEFAULT MAKEWORD('R', HOTKEYF_CONTROL | HOTKEYF_ALT)
static WORD modeKey;
static int modeId;
static BOOL setModeKey(WORD key) {
    if (key == modeKey && modeId)
        return TRUE;
    int id = modeId == 0x3000 ? 0x3001 : 0x3000;
    int f = HIBYTE(key);
    UINT mod = MOD_NOREPEAT | ((f & HOTKEYF_CONTROL) ? MOD_CONTROL : 0) |
               ((f & HOTKEYF_ALT) ? MOD_ALT : 0) | ((f & HOTKEYF_SHIFT) ? MOD_SHIFT : 0);
    if (key && !RegisterHotKey(mainWin, id, mod, LOBYTE(key)))
        return FALSE;
    if (modeId)
        UnregisterHotKey(mainWin, modeId);
    modeKey = key;
    modeId = key ? id : 0;
    return TRUE;
}
static BOOL menuActive, recording;
static int corners, oldCorners;
static BOOL nativeCorners, parked;
static HWND tips, clickWindow, clickFocus;
static HICON smallIcon, headerIcon;
static int iconSize, headerVariant;
enum { MIN_OPACITY = 20, LIGHT_ICON = 2, DARK_ICON = 3 };
typedef struct {
    int opacity, zoom, hints;
    BOOL opaqueHover, lockMove, lockSize, snap, sounds, hideOnClose, punctuation, trayBind, ddnet;
} Options;
static Options options, previousOptions;
static UINT dpi = 96;
static int px(int value) { return MulDiv(value, dpi, 96); }
static HWND focusedControl(void);
static void updateTips(HWND h);
UINT window_dpi(HWND h) {
    typedef UINT(WINAPI * DpiFn)(HWND);
    DpiFn fn = (DpiFn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    UINT value = fn ? fn(h) : 96;
    return value ? value : 96;
}

#define WINFLAG 16

static WCHAR ini[MAX_PATH], exe[MAX_PATH], command[MAX_PATH + 20];
static NOTIFYICONDATAW tray;
static UINT taskbar;

static void warn(HWND h, LPCWSTR msg) {
    MessageBoxW(h, msg, TITLE, MB_OK | MB_ICONWARNING | MB_TOPMOST);
}
static int readInt(LPCWSTR key, int def) {
    return (int)GetPrivateProfileIntW(L"Keyboard", key, def, ini);
}
static BOOL writeProfileInt(LPCWSTR path, LPCWSTR key, int v) {
    WCHAR buf[24];
    wsprintfW(buf, L"%d", v);
    return WritePrivateProfileStringW(L"Keyboard", key, buf, path);
}
static BOOL writeInt(LPCWSTR key, int v) {
    return writeProfileInt(ini, key, v);
}
static void saveRect(void) {
    RECT r;
    GetWindowRect(mainWin, &r);
    writeInt(L"Left", r.left);
    writeInt(L"Top", r.top);
    writeInt(L"Width", r.right - r.left);
    writeInt(L"Height", r.bottom - r.top);
}
static int limit(int x, int a, int b) { return max(a, min(b, x)); }
static void place(void) {
    int w = limit(readInt(L"Width", px(676)), px(420), 8192);
    int h = limit(readInt(L"Height", px(240)), px(164), 4320);
    int x = limit(readInt(L"Left", 0), -100000, 100000);
    int y = limit(readInt(L"Top", 0), -100000, 100000);
    RECT r = {x, y, x + w, y + h};
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &m);
    r = m.rcWork;
    w = min(w, r.right - r.left);
    h = min(h, r.bottom - r.top);
    if (!readInt(L"Width", 0)) {
        x = (r.left + r.right - w) / 2;
        y = r.bottom - h - px(40);
    }
    SetWindowPos(mainWin, HWND_TOPMOST, limit(x, r.left, r.right - w),
                 limit(y, r.top, r.bottom - h), w, h, SWP_NOACTIVATE);
}
static BOOL startup(void) {
    WCHAR buf[MAX_PATH + 20];
    DWORD n = sizeof(buf);
    return !RegGetValueW(HKEY_CURRENT_USER, RUN, TITLE, RRF_RT_REG_SZ, NULL, buf, &n) &&
           !lstrcmpiW(buf, command);
}
static BOOL differentStartup(void) {
    WCHAR buf[MAX_PATH + 20];
    DWORD n = sizeof(buf);
    return !RegGetValueW(HKEY_CURRENT_USER, RUN, TITLE, RRF_RT_REG_SZ, NULL, buf, &n) &&
           lstrcmpiW(buf, command);
}
static BOOL setStartup(BOOL enable) {
    if (enable == startup())
        return TRUE;
    if (enable && differentStartup() &&
        MessageBoxW(dialog ? dialog : mainWin,
                    L"Startup points to a different copy. Use this copy instead?", TITLE,
                    MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return FALSE;
    if (enable)
        return !RegSetKeyValueW(HKEY_CURRENT_USER, RUN, TITLE, REG_SZ, command,
                                (lstrlenW(command) + 1) * sizeof(WCHAR));
    return !RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, TITLE);
}
// Upgrade a portable installation without replacing an existing RuKeyboard profile.
#define LEGACY_NAME L"RussianKeyboard"
static BOOL freshProfile;
static BOOL openProfile(void) {
#ifndef RK_TEST
    WCHAR old[MAX_PATH];
    lstrcpyW(old, ini);
    lstrcpyW(wcsrchr(old, L'\\') + 1, LEGACY_NAME L".ini");
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES &&
        GetLastError() == ERROR_FILE_NOT_FOUND &&
        GetFileAttributesW(old) != INVALID_FILE_ATTRIBUTES && !CopyFileW(old, ini, TRUE))
        return FALSE;
#endif
    // Determine this after any legacy copy and before creating the INI.
    BOOL fresh = GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES &&
                 GetLastError() == ERROR_FILE_NOT_FOUND;
    if (!writeInt(L"Version", 1) || (fresh && !writeInt(L"HideOnClose", 1)))
        return FALSE;
    freshProfile = fresh;
    return TRUE;
}
#ifndef RK_TEST
static void upgradeStartup(void) {
    WCHAR old[MAX_PATH], expected[MAX_PATH + 20], value[MAX_PATH + 20];
    DWORD bytes = sizeof(value);
    // Migrate only the exact old command in this directory, never another copy.
    if (RegGetValueW(HKEY_CURRENT_USER, RUN, TITLE, RRF_RT_ANY, NULL, NULL, NULL) !=
            ERROR_FILE_NOT_FOUND ||
        RegGetValueW(HKEY_CURRENT_USER, RUN, LEGACY_NAME, RRF_RT_REG_SZ, NULL, value, &bytes))
        return;
    lstrcpyW(old, exe);
    lstrcpyW(wcsrchr(old, L'\\') + 1, LEGACY_NAME L".exe");
    wsprintfW(expected, L"\"%s\" /tray", old);
    if (lstrcmpiW(value, expected))
        return;
    // Leave an entry disabled by Windows Startup Apps alone.
    BYTE state[32];
    bytes = sizeof(state);
    if (!RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
            LEGACY_NAME, RRF_RT_REG_BINARY, NULL, state, &bytes) &&
        bytes && (state[0] & 1))
        return;
    if (setStartup(TRUE) && RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, LEGACY_NAME))
        warn(NULL, L"Windows could not remove the previous startup entry.");
}
#endif
// Read only events delivered to the shortcut button while it is recording.
static BOOL modifier(int key) {
    return key == VK_CONTROL || key == VK_SHIFT || key == VK_MENU || key == VK_LWIN ||
           key == VK_RWIN || (key >= VK_LSHIFT && key <= VK_RMENU);
}
static void shortcutText(WORD k, WCHAR *text, BOOL spaced) {
    WCHAR name[64] = {0};
    UINT vk = LOBYTE(k), flags = HIBYTE(k);
    LONG scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC) << 16;
    if (flags & HOTKEYF_EXT)
        scan |= 1 << 24;
    if (!GetKeyNameTextW(scan, name, ARRAYSIZE(name)))
        wsprintfW(name, L"Key %02X", vk);
    LPCWSTR separator = spaced ? L" + " : L"+";
    text[0] = 0;
    static const struct {
        UINT mask;
        LPCWSTR name;
    } mods[] = {{WINFLAG, L"Win"},
                {HOTKEYF_CONTROL, L"Ctrl"},
                {HOTKEYF_ALT, L"Alt"},
                {HOTKEYF_SHIFT, L"Shift"}};
    for (int i = 0; i < ARRAYSIZE(mods); i++) {
        if (flags & mods[i].mask) {
            lstrcatW(text, mods[i].name);
            lstrcatW(text, separator);
        }
    }
    lstrcatW(text, name);
}
static void showKey(HWND h, WORD k) {
    candidate = k;
    recording = FALSE;
    WCHAR text[110];
    UINT flags = HIBYTE(k);
    shortcutText(k, text, FALSE);
    SetDlgItemTextW(h, 201, text);
    SetDlgItemTextW(h, 205,
                    !(flags & (WINFLAG | HOTKEYF_CONTROL | HOTKEYF_ALT))
                        ? L"This may block typing or normal key actions."
                        : L"Global shortcuts can override app commands.");
}
static BOOL captureKey(MSG *msg) {
    if (!recording || msg->hwnd != GetDlgItem(dialog, 201))
        return FALSE;
    if (msg->message != WM_KEYDOWN && msg->message != WM_SYSKEYDOWN)
        return FALSE;
    int vk = (int)msg->wParam;
    if (modifier(vk)) {
        SetDlgItemTextW(dialog, 205, L"Keep holding and press a non-modifier key.");
        return TRUE;
    }
    int flags = (msg->lParam & (1 << 24)) ? HOTKEYF_EXT : 0;
    if (GetKeyState(VK_CONTROL) & 0x8000)
        flags |= HOTKEYF_CONTROL;
    if (GetKeyState(VK_SHIFT) & 0x8000)
        flags |= HOTKEYF_SHIFT;
    if (GetKeyState(VK_MENU) & 0x8000)
        flags |= HOTKEYF_ALT;
    if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000)
        flags |= WINFLAG;
    showKey(dialog, MAKEWORD(vk, flags));
    return TRUE;
}
static BOOL bindKey(WORD k) {
    int f = HIBYTE(k), vk = LOBYTE(k);
    if (!vk || modifier(vk) || (f & ~31))
        return FALSE;
    UINT mod = MOD_NOREPEAT;
    if (f & HOTKEYF_ALT)
        mod |= MOD_ALT;
    if (f & HOTKEYF_CONTROL)
        mod |= MOD_CONTROL;
    if (f & HOTKEYF_SHIFT)
        mod |= MOD_SHIFT;
    if (f & WINFLAG)
        mod |= MOD_WIN;
    if (!RegisterHotKey(mainWin, k, mod, vk))
        return FALSE;
    if (registered)
        UnregisterHotKey(mainWin, shortcut);
    shortcut = k;
    registered = TRUE;
    InvalidateRect(mainWin, NULL, FALSE);
    return TRUE;
}

#define C(x) RGB((0x##x >> 16) & 255, (0x##x >> 8) & 255, 0x##x & 255)
static const Palette themes[] = {
    {L"White", C(ffffff), C(465364), C(cdd4de), C(eef3f9), C(dbeafe), C(1556a2)},
    {L"Ivory", C(fbf5e8), C(514334), C(dacfba), C(f1e7d4), C(f5d9ae), C(894211)},
    {L"Mist", C(dce9ed), C(244550), C(b1c8cf), C(cbdfe5), C(a5d9d4), C(005955)},
    {L"Slate", C(485567), C(f6f8fc), C(68778a), C(586a80), C(284764), C(a5e2ff)},
    {L"Dusk", C(302b40), C(f0eafb), C(514962), C(443e57), C(503c77), C(e6d5ff)},
    {L"Dark", C(191b20), C(e6e8ed), C(51555e), C(30343c), C(25446b), C(c8e4ff)}};
static LPCWSTR faces[] = {L"Segoe UI", L"Calibri", L"Verdana", L"Georgia", L"Handwritten"};
static const int fontIds[] = {0, 1, 3, 4,
                              5}; // Retire Tahoma (2) without changing saved preferences.
enum { SYSTEM_THEME = 6 };
static int theme, face, previousTheme, previousFace, systemTheme;
static void checkSystemTheme(void) {
    DWORD light = 1, n = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,
                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &n);
    systemTheme = light ? 0 : 5;
}
const Palette *palette(void) { return &themes[theme == SYSTEM_THEME ? systemTheme : theme]; }
static const int scales[] = {70, 80, 90, 100, 110, 120, 130, 140};

#include "layout.h"
static BOOL bold, previousBold;
static HWND editor;
static void editLayout(HWND h);
static void toggle(void);
static RECT shortcutBadge;
static int modeLeft;
static WCHAR shortcutLabel[110];
static void layout(int w, int h);
// Only the desktop compositor rounds the window. Unsupported builds stay square.
void shape(HWND h) {
    DWORD pref = corners == 0 ? 1 : corners == 1 ? 3 : 2;
    static int windows11 = -1;
    if (windows11 < 0) {
        typedef LONG(WINAPI * VersionFn)(OSVERSIONINFOW *);
        VersionFn readVersion =
            (VersionFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        OSVERSIONINFOW version = {sizeof(version)};
        windows11 = readVersion && readVersion(&version) == 0 && version.dwBuildNumber >= 22000;
    }
    nativeCorners = windows11 && SUCCEEDED(DwmSetWindowAttribute(h, 33, &pref, sizeof(pref)));
}
static void applyOpacity(HWND h) {
    int pct = tracking && options.opaqueHover ? 100 : options.opacity;
    LONG_PTR style = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (options.opacity == 100) {
        if (style & WS_EX_LAYERED) {
            SetWindowLongPtrW(h, GWL_EXSTYLE, style & ~WS_EX_LAYERED);
            InvalidateRect(h, NULL, FALSE);
        }
    } else {
        if (!(style & WS_EX_LAYERED))
            SetWindowLongPtrW(h, GWL_EXSTYLE, style | WS_EX_LAYERED);
        SetLayeredWindowAttributes(h, 0, (BYTE)MulDiv(pct, 255, 100), LWA_ALPHA);
    }
}
static void resetPosition(void) {
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(mainWin, MONITOR_DEFAULTTONEAREST), &m);
    RECT r = m.rcWork;
    int w = min(px(676), r.right - r.left), ht = min(px(240), r.bottom - r.top);
    SetWindowPos(mainWin, NULL, (r.left + r.right - w) / 2, max(r.top, r.bottom - ht - px(40)), w,
                 ht, SWP_NOZORDER | SWP_NOACTIVATE);
    saveRect();
}
static void refreshLayout(void) {
    popup_refresh();
    RECT r;
    GetClientRect(mainWin, &r);
    layout(r.right, r.bottom);
    applyOpacity(mainWin);
    shape(mainWin);
    updateTips(mainWin);
    InvalidateRect(mainWin, NULL, FALSE);
}
static HWND returnFocus;
static HANDLE scriptFont;

static void loadScript(void) {
    HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(102), RT_RCDATA);
    if (!res)
        return;
    void *data = LockResource(LoadResource(instance, res));
    DWORD n = 0;
    if (data)
        scriptFont = AddFontMemResourceEx(data, SizeofResource(instance, res), NULL, &n);
}

static void choices(HWND h, int id, LPCWSTR name) {
    SendDlgItemMessageW(h, id, CB_ADDSTRING, 0, (LPARAM)name);
}

#include "downloads.h"
static void showTab(HWND h, int current) {
    static const int ids[][20] = {{208, 206, 215, 214, 209, 207, 216, 217, 210, 218, 219, 220, 221},
                                  {213, 212, 238, 222, 223, 242, 243, 233, 225, 234, 235, 239},
                                  {226, 201, 202, 205, 203, 211, 227, 228, 229, 230, 236, 237, 240, 241},
                                  {300,301,302,303,304,305,306,308,309,310,311,312,313,314,315,316},
                                  {320,321,322,323,324,325,326,327,328,329,330,331,332,333,334,335,336,337}};
    for (int page = 0; page < ARRAYSIZE(ids); page++)
        for (int i = 0; ids[page][i]; i++)
            ShowWindow(GetDlgItem(h, ids[page][i]), page == current ? SW_SHOWNA : SW_HIDE);
    InvalidateRect(h, NULL, TRUE);
}
static LPCWSTR captions[] = {L"Appearance", L"Keyboard", L"General", L"Dictionary", L"Speech"};
static void drawTab(const DRAWITEMSTRUCT *item) {
    if (item->itemID >= ARRAYSIZE(captions))
        return;
    HDC dc = item->hDC;
    int saved = SaveDC(dc);
    RECT r = item->rcItem;
    BOOL on = TabCtrl_GetCurSel(item->hwndItem) == (int)item->itemID;
    COLORREF fg = GetSysColor(COLOR_BTNTEXT), bg = GetSysColor(COLOR_3DFACE);
    BOOL light = GetGValue(bg) > 160;
    if (on && light) {
        bg = RGB(222, 237, 254);
        fg = RGB(23, 69, 125);
    }
    SetDCBrushColor(dc, bg);
    FillRect(dc, &r, GetStockObject(DC_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    DrawTextW(dc, captions[item->itemID], -1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    if ((item->itemState & ODS_FOCUS) &&
        !(SendMessageW(item->hwndItem, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
        RECT q = r;
        InflateRect(&q, -4, -3);
        DrawFocusRect(dc, &q);
    }
    r.top = r.bottom - (on ? max(2, px(2)) : 1);
    SetDCBrushColor(dc, on ? fg : GetSysColor(COLOR_3DSHADOW));
    FillRect(dc, &r, GetStockObject(DC_BRUSH));
    RestoreDC(dc, saved);
}
static void initTabs(HWND h) {
    HWND tab = GetDlgItem(h, 200);
    for (int i = 0; i < ARRAYSIZE(captions); i++) {
        TCITEMW item = {0};
        item.mask = TCIF_TEXT;
        item.pszText = (LPWSTR)captions[i];
        SendMessageW(tab, TCM_INSERTITEMW, i, (LPARAM)&item);
    }
    RECT r;
    GetClientRect(tab, &r);
    SendMessageW(tab, TCM_SETITEMSIZE, 0, MAKELPARAM((r.right - 12) / ARRAYSIZE(captions), max(16, r.bottom - 2)));
    showTab(h, 0);
}
static void updatePercent(HWND h) {
    WCHAR str[16];
    wsprintfW(str, L"%d%%", options.opacity);
    SetDlgItemTextW(h, 219, str);
}
static void syncLayout(HWND h) {
    SendDlgItemMessageW(h, 212, CB_SETCURSEL, mapping.selected, 0);
    SetDlgItemTextW(h, 238, mapping.hasCustom ? L"Edit custom…" : L"Customize…");
}
static void syncOptions(HWND h) {
    CheckDlgButton(h, 242, options.trayBind);
    CheckDlgButton(h, 243, options.ddnet);
    CheckDlgButton(h, 239, options.punctuation);
    CheckDlgButton(h, 233, options.sounds);
    CheckDlgButton(h, 221, options.opaqueHover);
    CheckDlgButton(h, 227, options.lockMove);
    CheckDlgButton(h, 228, options.lockSize);
    CheckDlgButton(h, 229, options.snap);
    CheckDlgButton(h, 211, options.hideOnClose);
    SendDlgItemMessageW(h, 220, TBM_SETPOS, TRUE, options.opacity);
    SendDlgItemMessageW(h, 217, CB_SETCURSEL, options.zoom, 0);
    SendDlgItemMessageW(h, 223, CB_SETCURSEL, options.hints, 0);
    SendDlgItemMessageW(h, 206, CB_SETCURSEL, theme, 0);
    SendDlgItemMessageW(h, 207, CB_SETCURSEL, face, 0);
    SendDlgItemMessageW(h, 214, CB_SETCURSEL, nativeCorners ? corners : 0, 0);
    syncLayout(h);
    CheckDlgButton(h, 210, bold);
    updatePercent(h);
}
static void initExtras(HWND h) {
    previousOptions = options;
    features_dialog(h, FALSE);
    initTabs(h);
    SendDlgItemMessageW(h, 220, TBM_SETRANGE, TRUE, MAKELPARAM(MIN_OPACITY, 100));
    SendDlgItemMessageW(h, 220, TBM_SETPAGESIZE, 0, 5);
    for (int i = 0; i < ARRAYSIZE(scales); i++) {
        WCHAR str[16];
        wsprintfW(str, L"%d%%", scales[i]);
        choices(h, 217, str);
    }
    choices(h, 223, L"Phonetic layout only");
    choices(h, 223, L"All layouts");
    choices(h, 223, L"Off");
    if (!nativeCorners) {
        SetDlgItemTextW(h, 215, L"Corners (Windows 11)");
        EnableWindow(GetDlgItem(h, 214), FALSE);
    }
    if (differentStartup())
        SetDlgItemTextW(h, 203, L"Launch on startup (different copy set)");
    syncOptions(h);
}
static void restoreDefaults(HWND h) {
    if (MessageBoxW(h,
                    L"Reset all settings, including shortcuts and startup?\n"
                    L"Your saved custom layout will be preserved. Click Save to apply changes.",
                    TITLE, MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
        return;
    options = (Options){.opacity = 100, .zoom = 3, .hideOnClose = TRUE};
    corners = 2;
    theme = face = 0;
    bold = FALSE;
    mapping.selected = STANDARD;
    SendDlgItemMessageW(h, 234, HKM_SETHOTKEY, MODE_DEFAULT, 0);
    features_dialog(h, TRUE);
    showKey(h, DEFAULT_KEY);
    CheckDlgButton(h, 203, BST_CHECKED);
    syncOptions(h);
    refreshLayout();
}
static void preview(HWND h) {
    int choice = (int)SendDlgItemMessageW(h, 214, CB_GETCURSEL, 0, 0);
    options.zoom = limit((int)SendDlgItemMessageW(h, 217, CB_GETCURSEL, 0, 0), 0, 7);
    options.hints = limit((int)SendDlgItemMessageW(h, 223, CB_GETCURSEL, 0, 0), 0, 2);
    options.punctuation = IsDlgButtonChecked(h, 239) == BST_CHECKED;
    options.sounds = IsDlgButtonChecked(h, 233) == BST_CHECKED;
    options.opaqueHover = IsDlgButtonChecked(h, 221) == BST_CHECKED;
    options.hideOnClose = IsDlgButtonChecked(h, 211) == BST_CHECKED;
    options.snap = IsDlgButtonChecked(h, 229) == BST_CHECKED;
    options.lockMove = IsDlgButtonChecked(h, 227) == BST_CHECKED;
    options.lockSize = IsDlgButtonChecked(h, 228) == BST_CHECKED;
    if (nativeCorners && choice >= 0 && choice <= 2)
        corners = choice;
    int selection = (int)SendDlgItemMessageW(h, 212, CB_GETCURSEL, 0, 0);
    if (selection == CUSTOM && !mapping.hasCustom) {
        syncLayout(h);
        editLayout(h);
        return;
    }
    if ((unsigned)selection <= CUSTOM)
        mapping.selected = selection;
    bold = IsDlgButtonChecked(h, 210) == BST_CHECKED;
    int a = (int)SendDlgItemMessageW(h, 206, CB_GETCURSEL, 0, 0);
    int b = (int)SendDlgItemMessageW(h, 207, CB_GETCURSEL, 0, 0);
    if ((unsigned)a <= SYSTEM_THEME)
        theme = a;
    if ((unsigned)b < ARRAYSIZE(faces))
        face = b;
    refreshLayout();
}
static void positionDialog(HWND h) {
    RECT r, d;
    GetWindowRect(mainWin, &r);
    GetWindowRect(h, &d);
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(mainWin, MONITOR_DEFAULTTONEAREST), &m);
    int w = d.right - d.left, ht = d.bottom - d.top;
    int y = r.top - ht - 8;
    if (y < m.rcWork.top)
        y = r.bottom + 8;
    SetWindowPos(h, NULL, limit((r.left + r.right - w) / 2, m.rcWork.left, m.rcWork.right - w),
                 limit(y, m.rcWork.top, m.rcWork.bottom - ht), 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
// Keep the original file intact until the complete draft is writable. Using
// the same directory permits a single rename and preserves unrelated INI keys.
static BOOL stageSettings(WCHAR *path, WORD show, WORD mode) {
    WCHAR folder[MAX_PATH];
    lstrcpyW(folder, ini);
    *(wcsrchr(folder, L'\\') + 1) = 0;
    if (!GetTempFileNameW(folder, L"rkb", 0, path))
        return FALSE;
    const struct { LPCWSTR name; int value; } values[] = {
        {L"HideOnClose", options.hideOnClose}, {L"Opacity", options.opacity}, {L"Sounds", options.sounds},
        {L"TrayBind", options.trayBind}, {L"DDNetChat", options.ddnet},
        {L"Punctuation", options.punctuation},
        {L"Hover", options.opaqueHover}, {L"LetterSize", options.zoom},
        {L"Hints", options.hints}, {L"Snap", options.snap}, {L"LockMove", options.lockMove},
        {L"LockSize", options.lockSize}, {L"Shortcut", show}, {L"ModeKey", mode},
        {L"Theme", theme}, {L"Font", fontIds[face]}, {L"Bold", bold}, {L"Corners", corners}
    };
    BOOL ok = CopyFileW(ini, path, FALSE) && features_stage(path);
    for (int i = 0; ok && i < ARRAYSIZE(values); i++)
        ok = writeProfileInt(path, values[i].name, values[i].value);
    if (ok && saveLayout(path)) {
        WritePrivateProfileStringW(NULL, NULL, NULL, path);
        return TRUE;
    }
    DeleteFileW(path);
    return FALSE;
}
static BOOL assignShortcuts(WORD show, WORD mode) {
    // Release the show chord first only when the mode shortcut needs it.
    if (registered && mode && (mode & ~0x800) == (shortcut & ~0x800)) {
        UnregisterHotKey(mainWin, shortcut);
        registered = FALSE;
    }
    return setModeKey(mode) && ((registered && shortcut == show) || bindKey(show));
}
static BOOL commitSettings(HWND h, WORD show, WORD mode) {
    WCHAR path[MAX_PATH], previous[MAX_PATH + 20];
    BOOL enable = IsDlgButtonChecked(h, 203) == BST_CHECKED;
    BOOL changeStartup = enable != startup();
    DWORD size = sizeof(previous);
    LSTATUS status = ERROR_FILE_NOT_FOUND;
    if (changeStartup) {
        status = RegGetValueW(HKEY_CURRENT_USER, RUN, TITLE, RRF_RT_REG_SZ,
                              NULL, previous, &size);
        if (status != ERROR_SUCCESS && status != ERROR_FILE_NOT_FOUND) {
            warn(h, L"Could not read the startup setting. No changes were saved.");
            return FALSE;
        }
    }
    if (!stageSettings(path, show, mode)) {
        warn(h, L"Could not prepare the settings file. Check folder permissions and free space.");
        return FALSE;
    }
    WORD old = shortcut, oldMode = modeKey;
    BOOL hadKey = registered;
    LPCWSTR error;
    if (!assignShortcuts(show, mode))
        error = L"A shortcut is unavailable. Choose a different combination.";
    else if (changeStartup && !setStartup(enable))
        error = L"Windows could not change the startup setting.";
    else if (!MoveFileExW(path, ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = L"Could not replace the settings file. Check permissions and try again.";
        if (changeStartup) {
            LSTATUS restored = status == ERROR_SUCCESS
                ? RegSetKeyValueW(HKEY_CURRENT_USER, RUN, TITLE, REG_SZ, previous, size)
                : RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, TITLE);
            if (restored != ERROR_SUCCESS)
                error = L"Save failed. Check the startup entry before retrying.";
        }
    } else {
        if (customChanged())
            damagedLayout = FALSE;
        updateTips(mainWin);
        return TRUE;
    }
    DeleteFileW(path);
    if (registered && (!hadKey || shortcut != old)) {
        UnregisterHotKey(mainWin, shortcut);
        registered = FALSE;
    }
    shortcut = old;
    if (!setModeKey(oldMode) || (hadKey && !registered && !bindKey(old)))
        error = L"Save failed and a previous shortcut is unavailable. Check both shortcuts.";
    updateTips(mainWin);
    warn(h, error);
    return FALSE;
}
static void syncBindOptions(void);
static void finishSettings(HWND h, BOOL save) {
    if (!save) {
        options = previousOptions;
        corners = oldCorners;
        theme = previousTheme;
        face = previousFace;
        bold = previousBold;
        mapping = savedMapping;
        refreshLayout();
    }
    BOOL restore = GetForegroundWindow() == h;
    DestroyWindow(h);
    if (restore && returnFocus != mainWin && IsWindow(returnFocus))
        SetForegroundWindow(returnFocus);
}
static INT_PTR CALLBACK preferences(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG: {
        dialog = h;
        WCHAR version[40] = L"Version ";
        GetDlgItemTextW(h, 236, version + 8, ARRAYSIZE(version) - 8);
        SetDlgItemTextW(h, 236, version);
        oldCorners = corners;
        choices(h, 214, L"Square");
        choices(h, 214, L"Subtle");
        choices(h, 214, L"Rounded");

        SendDlgItemMessageW(h, 214, CB_SETCURSEL, nativeCorners ? corners : 0, 0);
        SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)smallIcon);
        previousTheme = theme;
        previousFace = face;
        previousBold = bold;
        savedMapping = mapping;
        choices(h, 212, L"Standard (ЙЦУКЕН)");
        choices(h, 212, L"Phonetic (QWERTY)");
        choices(h, 212, L"Custom");
        syncLayout(h);
        positionDialog(h);
        CheckDlgButton(h, 210, bold ? BST_CHECKED : BST_UNCHECKED);
        for (int i = 0; i < ARRAYSIZE(themes); i++)
            choices(h, 206, themes[i].name);
        choices(h, 206, L"Windows");
        for (int i = 0; i < ARRAYSIZE(faces); i++)
            choices(h, 207, faces[i]);
        SendDlgItemMessageW(h, 206, CB_SETCURSEL, theme, 0);
        SendDlgItemMessageW(h, 207, CB_SETCURSEL, face, 0);
        SendDlgItemMessageW(h, 234, HKM_SETHOTKEY, modeKey, 0);
        showKey(h, shortcut);
        CheckDlgButton(h, 203, startup() ? BST_CHECKED : BST_UNCHECKED);
        initExtras(h);
        return TRUE;
    }
    case WM_DRAWITEM:
        if (wp == 200) {
            drawTab((DRAWITEMSTRUCT *)lp);
            return TRUE;
        }
        break;
    case WM_NOTIFY:
        if (((NMHDR *)lp)->idFrom == 200 && ((NMHDR *)lp)->code == TCN_SELCHANGE) {
            showTab(h, TabCtrl_GetCurSel(GetDlgItem(h, 200)));
            return TRUE;
        }
        break;
    case WM_HSCROLL:
        if ((HWND)lp == GetDlgItem(h, 220)) {
            options.opacity =
                limit((int)SendMessageW((HWND)lp, TBM_GETPOS, 0, 0), MIN_OPACITY, 100);
            updatePercent(h);
            applyOpacity(mainWin);
            shape(mainWin);
        }
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case 315:
        case 316:
        case 313:
        case 337:
            if (HIWORD(wp) == CBN_SELCHANGE) features_command(h, LOWORD(wp));
            return TRUE;
        case 240:
            downloads(h,SendDlgItemMessageW(h,313,CB_GETCURSEL,0,0)>0);
            return TRUE;
        case 241:
            vocabulary(h);
            return TRUE;
        case 303:
        case 323:
        case 324:
        case 335:
            features_command(h, LOWORD(wp));
            return TRUE;
        case 238:
            editLayout(h);
            return TRUE;
        case 237:
            if ((INT_PTR)ShellExecuteW(h, L"open",
                    L"https://github.com/StikiStock/RuKeyboard/releases/latest",
                    NULL, NULL, SW_SHOWNORMAL) <= 32)
                warn(h, L"Could not open the release page in your browser.");
            return TRUE;
        case 235:
            SendDlgItemMessageW(h, 234, HKM_SETHOTKEY, 0, 0);
            return TRUE;
        case 232:
            restoreDefaults(h);
            return TRUE;
        case 230:
            resetPosition();
            positionDialog(h);
            return TRUE;
        case 329:
            EnableWindow(GetDlgItem(h, 336), IsDlgButtonChecked(h, 329));
            return TRUE;
        case 239:
        case 233:
        case 221:
        case 227:
        case 228:
        case 211:
        case 229:
        case 210:
            if (HIWORD(wp) == BN_CLICKED)
                preview(h);
            return TRUE;
        case 201:
            if (HIWORD(wp) == BN_CLICKED) {
                SetFocus(GetDlgItem(h, 201));
                recording = TRUE;
                SetDlgItemTextW(h, 201, L"Press shortcut…");
                SetDlgItemTextW(h, 205, L"Press a key with optional Ctrl, Alt, Shift or Win.");
            } else if (HIWORD(wp) == BN_KILLFOCUS && recording)
                showKey(h, candidate);
            return TRUE;
        case 217:
        case 223:
        case 214:
        case 206:
        case 212:
        case 207:
            if (HIWORD(wp) == CBN_SELCHANGE)
                preview(h);
            return TRUE;
        case 202:
            showKey(h, DEFAULT_KEY);
            return TRUE;
        case IDOK: {
            if (damagedLayout && customChanged() &&
                MessageBoxW(h, L"Replace the unreadable custom layout in the settings file?",
                            TITLE, MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
                return TRUE;
            WORD k = candidate;
            if (k != shortcut && k != DEFAULT_KEY) {
                BOOL typing = !(HIBYTE(k) & (WINFLAG | HOTKEYF_CONTROL | HOTKEYF_ALT));
                LPCWSTR msg = typing ? L"This shortcut can block typing, navigation or editing in "
                                       L"other apps. Use it anyway?"
                                     : L"This global shortcut can override commands in other apps. "
                                       L"Use it anyway?";
                int vk = LOBYTE(k);
                if ((vk == VK_RETURN && !(HIBYTE(k) & (WINFLAG | HOTKEYF_CONTROL | HOTKEYF_ALT))) ||
                    ((vk == VK_SPACE || vk == VK_BACK) && !(HIBYTE(k) & ~HOTKEYF_EXT)))
                    msg = L"This shortcut can hide the keyboard when you press its Enter, "
                          L"Shift+Enter, Space or Backspace key. Use it anyway?";
                if (MessageBoxW(h, msg, L"Shortcut conflict warning",
                                MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
                    return TRUE;
            }
            WORD nextMode = (WORD)SendDlgItemMessageW(h, 234, HKM_GETHOTKEY, 0, 0);
            if (nextMode && (nextMode & ~0x800) == (k & ~0x800)) {
                warn(h, L"Use different shortcuts for showing the keyboard and toggling physical "
                        L"typing.");
                return TRUE;
            }
            if (nextMode && nextMode != modeKey &&
                !(HIBYTE(nextMode) & (HOTKEYF_ALT | HOTKEYF_CONTROL)) &&
                MessageBoxW(
                    h,
                    L"This global shortcut can block normal typing in other apps. Use it anyway?",
                    TITLE, MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
                return TRUE;
            preview(h);
            if (!features_prepare(h, k, nextMode))
                return TRUE;
            options.trayBind = IsDlgButtonChecked(h, 242) == BST_CHECKED;
            options.ddnet = IsDlgButtonChecked(h, 243) == BST_CHECKED;
            if (!commitSettings(h, k, nextMode)) {
                options.trayBind = previousOptions.trayBind;
                options.ddnet = previousOptions.ddnet;
                features_rollback();
                return TRUE;
            }
            features_commit();
            syncBindOptions();
            finishSettings(h, TRUE);
            return TRUE;
        }
        case IDCANCEL:
            finishSettings(h, FALSE);
            return TRUE;
        }
        break;
    case WM_CLOSE:
        finishSettings(h, FALSE);
        return TRUE;
    case WM_NCDESTROY:
        recording = FALSE;
        parked = FALSE;
        dialog = NULL;
        break;
    }
    return FALSE;
}
// A modeless owned window keeps the keyboard available for dragging and resizing.
static void settings(void) {
    if (editor) {
        if (parked)
            toggle();
        SetForegroundWindow(editor);
        return;
    }
    if (parked) {
        place();
        ShowWindow(mainWin, SW_SHOWNOACTIVATE);
        parked = FALSE;
    }
    if (!dialog) {
        returnFocus = GetForegroundWindow();
        if (!IsWindowVisible(mainWin)) {
            place();
            ShowWindow(mainWin, SW_SHOWNOACTIVATE);
        }
        if (!CreateDialogW(instance, MAKEINTRESOURCEW(101), mainWin, preferences)) {
            warn(mainWin, L"Could not open settings.");
            return;
        }
    }
    ShowWindow(dialog, SW_SHOW);
    SetForegroundWindow(dialog);
}
#include "welcome.h"
static HHOOK physicalHook;
static UINT shiftsHeld;
static BOOL physicalWanted, hardwareShift, hardwareCaps, backHeld;
static DWORD lastAccentTime;
static HWND accentFocus;
enum { RELEASED, TRANSLATED, FORWARDED };
static BYTE routes[64];
static DWORD highlightUntil[64];
enum { PHYSICAL_FEEDBACK = WM_APP + 10, LIGHT_TIMER = 7 };
static BOOL upperCase(void) { return (caps ^ hardwareCaps) != (shift || hardwareShift); }
static BOOL isHeld(int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; }
static BOOL bypassModifiers(void) {
    return isHeld(VK_CONTROL) || isHeld(VK_MENU) || isHeld(VK_LWIN) || isHeld(VK_RWIN);
}
// Track foreground changes outside the keyboard hook. No polling or game memory access.
static HWINEVENTHOOK foregroundHook;
static HWND gameWindow;
static BOOL gameChat;
static void raiseKeyboard(void) {
    if (IsWindowVisible(mainWin) && !dialog && !IsIconic(mainWin))
        SetWindowPos(mainWin, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}
static BOOL isDDNet(HWND window) {
    DWORD pid = 0;
    if (!window || !GetWindowThreadProcessId(window, &pid) || pid == GetCurrentProcessId())
        return FALSE;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return FALSE;
    WCHAR path[1024];
    DWORD size = ARRAYSIZE(path);
    BOOL ok = QueryFullProcessImageNameW(process, 0, path, &size);
    CloseHandle(process);
    WCHAR *leaf = ok ? wcsrchr(path, L'\\') : NULL;
    return leaf && !lstrcmpiW(leaf + 1, L"DDNet.exe");
}
static void CALLBACK foregroundChanged(HWINEVENTHOOK hook, DWORD event, HWND window,
                                      LONG object, LONG child, DWORD thread, DWORD time) {
    if (!options.ddnet || hook != foregroundHook || window != GetForegroundWindow()) return;
    if (gameWindow == window) return;
    gameChat = FALSE;
    gameWindow = isDDNet(window) ? window : NULL;
    if (gameWindow) raiseKeyboard();
}
static void syncBindOptions(void) {
    gameChat = FALSE;
    gameWindow = NULL;
    if (foregroundHook) UnhookWinEvent(foregroundHook);
    foregroundHook = NULL;
    if (options.ddnet) {
        foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
            NULL, foregroundChanged, 0, 0, WINEVENT_OUTOFCONTEXT);
        if (foregroundHook)
            foregroundChanged(foregroundHook, 0, GetForegroundWindow(), 0, 0, 0, 0);
        else
            warn(mainWin, L"DDNet detection failed. Turn off RU Bind before playing.");
    }
}
static void bindTip(void) {
    lstrcpyW(tray.szTip, physicalHook ? TITLE L"  ·  RU Bind ON" : TITLE);
    if (added) Shell_NotifyIconW(NIM_MODIFY, &tray);
}
// This callback translates letters, punctuation and the combining stress mark. No text is collected.
// Rendering and audio are dispatched after the hook returns.
static LRESULT CALLBACK translatePhysical(int code, WPARAM event, LPARAM data) {
    if (code != HC_ACTION || !physicalHook)
        return CallNextHookEx(NULL, code, event, data);
    const KBDLLHOOKSTRUCT *key = (const KBDLLHOOKSTRUCT *)data;
    if (key->flags & LLKHF_INJECTED)
        return CallNextHookEx(NULL, code, event, data);
    BOOL up = (key->flags & LLKHF_UP) != 0;
    UINT vk = key->vkCode;
    UINT scan = key->scanCode;
    if (!scan)
        scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    HWND fg = GetForegroundWindow();
    BOOL skip = menuActive || recording || !fg || fg == mainWin || fg == dialog ||
                (!options.trayBind && !IsWindowVisible(mainWin)) || (dialog && GetAncestor(fg, GA_ROOTOWNER) == mainWin);
    if (vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_SHIFT) {
        UINT side = vk == VK_RSHIFT || (vk == VK_SHIFT && scan == 0x36) ? 2 : 1;
        if (!up && (shiftsHeld & side))
            return CallNextHookEx(NULL, code, event, data);
        shiftsHeld = up ? shiftsHeld & ~side : shiftsHeld | side;
        hardwareShift = shiftsHeld != 0;
        PostMessageW(mainWin, PHYSICAL_FEEDBACK, 0, !up && !skip && !bypassModifiers() ? 1 : 0);
        return CallNextHookEx(NULL, code, event, data);
    }
    if (vk == VK_CAPITAL) {
        if (!up && !isHeld(VK_CAPITAL))
            hardwareCaps = !hardwareCaps;
        PostMessageW(mainWin, PHYSICAL_FEEDBACK, 0, !up && !skip ? 1 : 0);
        return CallNextHookEx(NULL, code, event, data);
    }
    if (vk == VK_BACK && up)
        backHeld = FALSE;
    if (key->flags & LLKHF_EXTENDED)
        return CallNextHookEx(NULL, code, event, data);
    if (!scan || scan >= ARRAYSIZE(routes))
        return CallNextHookEx(NULL, code, event, data);
    if (up) {
        BYTE route = routes[scan];
        routes[scan] = RELEASED;
        if (route != TRANSLATED)
            return CallNextHookEx(NULL, code, event, data);
        PostMessageW(mainWin, PHYSICAL_FEEDBACK, 0, 0);
        return 1;
    }
    // Once a real down reaches Windows, let its repeats and release through,
    // even if Ctrl, Alt, Win or the foreground window changes mid-press.
    if (routes[scan] == FORWARDED)
        return CallNextHookEx(NULL, code, event, data);
    int shiftFlag = hardwareShift ? HOTKEYF_SHIFT : 0;
    BOOL showChord =
        registered && vk == LOBYTE(shortcut) && (HIBYTE(shortcut) & ~HOTKEYF_EXT) == shiftFlag;
    BOOL modeChord =
        modeId && vk == LOBYTE(modeKey) && (HIBYTE(modeKey) & ~HOTKEYF_EXT) == shiftFlag;
    BOOL bypass = skip || bypassModifiers() || (key->flags & LLKHF_ALTDOWN) ||
                  showChord || modeChord;
    // Keep each physical press on one route through release, even across a chat boundary.
    // DDNet chat is inferred from its default shortcuts, not from the contents of the game.
    if (options.ddnet && fg && fg == gameWindow && !gameChat && routes[scan] == TRANSLATED)
        return 1; // Ignore lingering repeats from chat until the original release.
    if (options.ddnet && fg && fg == gameWindow && routes[scan] != TRANSLATED) {
        BOOL enter = vk == VK_RETURN;
        if (!bypass && (!hardwareShift || gameChat)) {
            if (vk == VK_ESCAPE) gameChat = FALSE;
            else if (enter) gameChat = !gameChat;
            else if (vk == 'T' || vk == 'Y') {
                if (!gameChat) {
                    gameChat = TRUE;
                    goto forward;
                }
            }
        }
        if (!gameChat || enter || vk == VK_ESCAPE) goto forward;
    }
    if (vk == VK_SPACE || vk == VK_BACK || vk == VK_RETURN) {
        if (bypass)
            return CallNextHookEx(NULL, code, event, data);
        int sound = vk == VK_BACK ? (backHeld ? 3 : 2) : 1;
        if (vk == VK_BACK)
            backHeld = TRUE;
        PostMessageW(mainWin, PHYSICAL_FEEDBACK, scan, sound);
        return CallNextHookEx(NULL, code, event, data);
    }
    // US slash and backslash positions are free in all three arrangements.
    WCHAR symbol = 0;
    if (scan == 0x07 && (hardwareShift || shift || routes[scan] == TRANSLATED))
        symbol = L'?';
    else if (options.punctuation && (hardwareShift || shift || routes[scan] == TRANSLATED) &&
             (scan == 0x02 || scan == 0x05 || scan == 0x08))
        symbol = scan == 0x02 ? L'!' : scan == 0x05 ? L';' : L':';
    else if (scan == 0x35)
        symbol = (hardwareShift || shift) ? L',' : L'.';
    else if (scan == 0x2b && (!hardwareShift || routes[scan] == TRANSLATED))
        symbol = 0x0301;
    else {
        for (int r = 0; r < 3 && !symbol; r++)
            for (int c = 0; scans[r][c]; c++)
                if (scans[r][c] == scan) {
                    symbol = activeLayout()->letters[rowStart[r] + c];
                    if (upperCase())
                        CharUpperBuffW(&symbol, 1);
                    break;
                }
    }
    if (!symbol || bypass)
        goto forward;
    // Auto-repeat must not stack combining accents on a single vowel.
    if (symbol == 0x0301 && routes[scan] == TRANSLATED)
        return 1;
    INPUT pair[2] = {0};
    pair[0].type = INPUT_KEYBOARD;
    pair[0].ki.wScan = symbol;
    pair[0].ki.dwFlags = KEYEVENTF_UNICODE;
    pair[1] = pair[0];
    pair[1].ki.dwFlags |= KEYEVENTF_KEYUP;
    UINT sent = SendInput(2, pair, sizeof(INPUT));
    if (!sent)
        goto forward;
    if (sent == 1)
        SendInput(1, pair + 1, sizeof(INPUT));
    accentFocus = NULL;
    routes[scan] = TRANSLATED;
    shift = FALSE;
    PostMessageW(mainWin, PHYSICAL_FEEDBACK, scan, 1);
    return 1;
forward:
    if (routes[scan] == TRANSLATED)
        PostMessageW(mainWin, PHYSICAL_FEEDBACK, 0, 0);
    routes[scan] = FORWARDED;
    return CallNextHookEx(NULL, code, event, data);
}
static void suspendPhysical(void) {
    if (physicalHook)
        UnhookWindowsHookEx(physicalHook);
    physicalHook = NULL;
    gameChat = FALSE;
    bindTip();
    shiftsHeld = 0;
    hardwareShift = hardwareCaps = backHeld = FALSE;
    ZeroMemory(routes, sizeof(routes));
    ZeroMemory(highlightUntil, sizeof(highlightUntil));
    KillTimer(mainWin, LIGHT_TIMER);
}
static void setPhysical(BOOL on) {
    suspendPhysical();
    physicalWanted = on;
    if (on) {
        shiftsHeld = (isHeld(VK_LSHIFT) ? 1 : 0) | (isHeld(VK_RSHIFT) ? 2 : 0);
        hardwareShift = shiftsHeld != 0;
        hardwareCaps = (GetKeyState(VK_CAPITAL) & 1) != 0;
        physicalHook = SetWindowsHookExW(WH_KEYBOARD_LL, translatePhysical, instance, 0);
        if (!physicalHook) {
            physicalWanted = hardwareShift = hardwareCaps = FALSE;
            warn(mainWin, L"Could not enable physical keyboard mode. Normal typing is unchanged.");
        }
    }
    bindTip();
    if (physicalHook) raiseKeyboard();
    refreshLayout();
}

#include "editor.h"

static void hideKeyboard(void) {
    KillTimer(mainWin, 2);
    edge = 0;
    if (!options.trayBind) suspendPhysical();
    if (dialog) {
        recording = FALSE;
        showKey(dialog, candidate);
        parked = TRUE;
        if (editor)
            ShowWindow(editor, SW_HIDE);
        ShowWindow(dialog, SW_HIDE);
    }
    shift = FALSE;
    tracking = FALSE;
    hover = down = -1;
    refreshLayout();
    ShowWindow(mainWin, SW_HIDE);
}
static void toggle(void) {
    if (IsWindowVisible(mainWin))
        hideKeyboard();
    else {
        place();
        ShowWindow(mainWin, SW_SHOWNOACTIVATE);
        if (parked) {
            parked = FALSE;
            positionDialog(dialog);
            ShowWindow(dialog, SW_SHOWNOACTIVATE);
            if (editor) {
                ShowWindow(editor, SW_SHOW);
                SetForegroundWindow(editor);
            }
        }
    }
}
static void addTray(void) {
    added = Shell_NotifyIconW(NIM_ADD, &tray);
    if (!added)
        SetTimer(mainWin, 1, 4000, NULL);
    else
        KillTimer(mainWin, 1);
}
static void menu(void) {
    HMENU m = CreatePopupMenu();
    POINT p;
    GetCursorPos(&p);
    AppendMenuW(m, MF_STRING, 1, IsWindowVisible(mainWin) ? L"Hide keyboard" : L"Show keyboard");
    AppendMenuW(m, MF_STRING | (physicalHook ? MF_CHECKED : 0) | (editor ? MF_GRAYED : 0), 14, L"RU Bind");
    AppendMenuW(m, MF_STRING, 2, L"Settings…");
    features_menu(m);
    AppendMenuW(m, MF_STRING, 11, L"Vocabulary…");
    AppendMenuW(m, MF_STRING, 12, L"Downloads…");
    AppendMenuW(m, MF_STRING | (dialog ? MF_GRAYED : 0), 13, L"Welcome setup…");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (options.hideOnClose ? MF_CHECKED : 0), 4,
                L"Minimize to tray on close");
    AppendMenuW(m, MF_STRING | (startup() ? MF_CHECKED : 0), 5, L"Launch on startup");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (options.lockMove ? MF_CHECKED : 0), 7, L"Lock position");
    AppendMenuW(m, MF_STRING | (options.lockSize ? MF_CHECKED : 0), 8, L"Lock size");
    AppendMenuW(m, MF_STRING, 6, L"Reset size and position");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, 3, L"Exit");
    menuActive = TRUE;
    SetCursor(LoadCursorW(NULL, IDC_ARROW));
    HWND prev = GetForegroundWindow();
    SetForegroundWindow(mainWin);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, mainWin, NULL);
    menuActive = FALSE;
    DestroyMenu(m);
    PostMessageW(mainWin, WM_NULL, 0, 0);
    if (prev != mainWin && IsWindow(prev))
        SetForegroundWindow(prev);
    if (cmd == 1)
        toggle();
    if (cmd == 14) {
        BOOL enable = !physicalHook;
        if (!options.trayBind && !IsWindowVisible(mainWin)) toggle();
        setPhysical(enable);
    }
    if (cmd == 2)
        settings();
    if (cmd == 11) vocabulary(mainWin);
    if (cmd == 12) downloads(mainWin,0);
    if (cmd == 13) welcome();
    if (cmd == 9)
        features_manual();
    if (cmd == 10)
        playback_stop();
    if (cmd == 4) {
        BOOL value = !options.hideOnClose;
        if (writeInt(L"HideOnClose", value)) {
            options.hideOnClose = previousOptions.hideOnClose = value;
            if (dialog)
                CheckDlgButton(dialog, 211, value);
            refreshLayout();
        } else
            warn(mainWin, L"Could not save this setting.");
    }
    if (cmd == 5) {
        if (!setStartup(!startup()))
            warn(mainWin, L"Windows could not change the startup setting.");
        if (dialog)
            CheckDlgButton(dialog, 203, startup() ? BST_CHECKED : BST_UNCHECKED);
    }
    if (cmd == 7 || cmd == 8) {
        BOOL position = cmd == 7;
        BOOL value = !(position ? options.lockMove : options.lockSize);
        // A menu change is committed immediately, independently of other dialog edits.
        if (position)
            options.lockMove = previousOptions.lockMove = value;
        else
            options.lockSize = previousOptions.lockSize = value;
        if (dialog)
            CheckDlgButton(dialog, position ? 227 : 228, value ? BST_CHECKED : BST_UNCHECKED);
        if (!writeInt(position ? L"LockMove" : L"LockSize", value))
            warn(mainWin, L"Could not save this setting.");
    }
    if (cmd == 6) {
        resetPosition();
        if (!IsWindowVisible(mainWin))
            toggle();
    }
    if (cmd == 3)
        DestroyWindow(mainWin);
}

// Short mechanical clicks synthesized once, without files or a background audio loop.
enum {
    TYPE_CLICK,
    DELETE_CLICK,
    REPEAT_CLICK,
    CLICK_COUNT,
    RATE = 24000,
    FRAMES = 720,
    AUDIO_IDLE = 4
};
static HWAVEOUT output;
static WAVEHDR sounds[CLICK_COUNT];
static short samples[CLICK_COUNT][FRAMES];
static void synthesizeClicks(void) {
    unsigned seed = 8735;
    for (int id = 0; id < CLICK_COUNT; id++) {
        double pitch = id == TYPE_CLICK ? 1.0 : id == DELETE_CLICK ? .65 : .77;
        double level = id == REPEAT_CLICK ? 4400 : 9200;
        for (int i = 0; i < FRAMES; i++) {
            double t = (double)i / RATE;
            double v = 0;
            // A switch transient followed by the softer keycap impact.
            for (int j = 0; j < 2; j++) {
                double dt = t - (j ? .0048 : 0);
                if (dt < 0)
                    continue;
                double phase = 6.28318530718 * dt * pitch * (j ? .72 : 1);
                seed = 1664525u * seed + 1013904223u;
                double noise = (seed >> 16) / 32768.0 - 1;
                double body =
                    .54 * sin(805 * phase) + .28 * sin(1441 * phase) + .18 * sin(2567 * phase);
                v += (j ? .52 : 1) * (1 - exp(-dt * 12500)) *
                     (body * exp(-dt * 260) + .82 * noise * exp(-dt * 970));
            }
            samples[id][i] = (short)(v * level);
        }
    }
}
static void closeAudio(HWND h) {
    KillTimer(h, AUDIO_IDLE);
    if (!output)
        return;
    waveOutReset(output);
    for (int i = 0; i < CLICK_COUNT; i++)
        if (sounds[i].dwFlags & WHDR_PREPARED)
            waveOutUnprepareHeader(output, &sounds[i], sizeof(WAVEHDR));
    waveOutClose(output);
    output = NULL;
}
static void clickSound(int id) {
    if (!options.sounds)
        return;
    static BOOL ready;
    static DWORD retryAt;
    if (!output) {
        if (retryAt && (LONG)(GetTickCount() - retryAt) < 0)
            return;
        if (!ready) {
            synthesizeClicks();
            ready = TRUE;
        }
        WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0};
        if (waveOutOpen(&output, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
            output = NULL;
            retryAt = GetTickCount() + 3000;
            return;
        }
        retryAt = 0;
        for (int i = 0; i < CLICK_COUNT; i++) {
            sounds[i] =
                (WAVEHDR){.lpData = (LPSTR)samples[i], .dwBufferLength = sizeof(samples[i])};
            if (waveOutPrepareHeader(output, &sounds[i], sizeof(WAVEHDR))) {
                closeAudio(mainWin);
                return;
            }
        }
    }
    // Never queue a backlog if the audio driver cannot keep up.
    if (!(sounds[id].dwFlags & WHDR_INQUEUE) &&
        waveOutWrite(output, &sounds[id], sizeof(WAVEHDR))) {
        closeAudio(mainWin);
        return;
    }
    SetTimer(mainWin, AUDIO_IDLE, 4500, NULL);
}
// Keep each chord in one SendInput batch. Release only modifiers we pressed.
static BOOL sendKey(WORD vk, WORD unicode, BOOL withShift) {
    INPUT events[4] = {0};
    BOOL wrap = withShift && !(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    UINT key = wrap ? 1 : 0;
    events[key].type = INPUT_KEYBOARD;
    events[key].ki.wVk = vk;
    if (unicode) {
        events[key].ki.dwFlags = KEYEVENTF_UNICODE;
        events[key].ki.wScan = unicode;
    }
    events[key + 1] = events[key];
    events[key + 1].ki.dwFlags |= KEYEVENTF_KEYUP;
    if (wrap) {
        events[0].type = INPUT_KEYBOARD;
        events[0].ki.wVk = VK_SHIFT;
        events[3] = events[0];
        events[3].ki.dwFlags = KEYEVENTF_KEYUP;
    }
    UINT n = wrap ? 4 : 2;
    UINT sent = SendInput(n, events, sizeof(INPUT));
    if (sent == n) {
        if (vk != VK_BACK)
            clickSound(TYPE_CLICK);
        return TRUE;
    }
    if (sent) {
        // If only Shift went through, skip Enter and just release Shift.
        UINT first = (wrap && sent == 1) ? 3 : sent;
        SendInput(n - first, events + first, sizeof(INPUT));
    }
    MessageBeep(MB_ICONWARNING);
    return FALSE;
}
// All printable characters go through Unicode packets, independent of input language.
static void chooseTheme(int selection) {
    theme = selection;
    updateTips(mainWin);
    popup_refresh();
    if (dialog)
        SendDlgItemMessageW(dialog, 206, CB_SETCURSEL, theme, 0);
    else if (!writeInt(L"Theme", theme))
        MessageBeep(MB_ICONWARNING);
    InvalidateRect(mainWin, NULL, FALSE);
}
static void themeMenu(void) {
    HMENU m = CreatePopupMenu();
    POINT p;
    GetCursorPos(&p);
    for (int i = 0; i <= SYSTEM_THEME; i++)
        AppendMenuW(m, MF_STRING | (i == theme ? MF_CHECKED : 0), i + 1,
                    i == SYSTEM_THEME ? L"Windows" : themes[i].name);
    HWND prev = GetForegroundWindow();
    menuActive = TRUE;
    SetCursor(LoadCursorW(NULL, IDC_ARROW));
    SetForegroundWindow(mainWin);
    int choice = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, mainWin, NULL);
    menuActive = FALSE;
    DestroyMenu(m);
    PostMessageW(mainWin, WM_NULL, 0, 0);
    if (prev != mainWin && IsWindow(prev))
        SetForegroundWindow(prev);
    if (choice)
        chooseTheme(choice - 1);
}
static void press(Key k) {
    if (k.action == CAPS) {
        clickSound(TYPE_CLICK);
        caps = !caps;
        shift = FALSE;
        return;
    }
    if (k.action == SHIFT) {
        clickSound(TYPE_CLICK);
        shift = !shift;
        return;
    }
    if (k.action == PHYSICAL) {
        setPhysical(!physicalWanted);
        return;
    }
    if (k.action == HIDE) {
        toggle();
        return;
    }
    if (k.action == THEME) {
        chooseTheme(((theme == SYSTEM_THEME ? systemTheme : theme) + 1) % ARRAYSIZE(themes));
        return;
    }
    if (k.action == SETTINGS) {
        settings();
        return;
    }
    if (k.action == QUIT) {
        SendMessageW(mainWin, WM_CLOSE, 0, 0);
        return;
    }
    HWND target = GetForegroundWindow();
    if (!target || target == mainWin || target == dialog || target != clickWindow ||
        focusedControl() != clickFocus)
        return;
    if (bypassModifiers())
        return;
    if (k.action == STRESS && clickFocus && accentFocus == clickFocus &&
        GetTickCount() - lastAccentTime < GetDoubleClickTime())
        return;
    accentFocus = NULL;
    if (k.action == ENTER) {
        if (sendKey(VK_RETURN, 0, shift))
            shift = FALSE;
    } else if (k.action == SPACE) {
        sendKey(VK_SPACE, 0, FALSE);
    } else if (k.action == LETTER || k.action == STRESS) {
        WCHAR c = k.action == STRESS ? 0x301 : k.text[0];
        if (sendKey(0, c, FALSE)) {
            if (k.action == LETTER && c >= 0x400)
                shift = FALSE;
            if (k.action == STRESS) {
                lastAccentTime = GetTickCount();
                accentFocus = clickFocus;
            }
        }
    }
}
static void add(int x, int y, int w, int h, int action, LPCWSTR s) {
    Key *k = &keys[count++];
    SetRect(&k->box, x, y, x + w, y + h);
    k->action = action;
    k->scan = action == BACK ? 14 : action == ENTER ? 28 : action == SPACE ? 57 : 0;
    ZeroMemory(k->latin, sizeof(k->latin));
    lstrcpynW(k->text, s, 16);
}
static void layout(int w, int h) {
    count = 0;
    pad = limit(w / 85, 6, 14);
    unit = (w - 2 * pad) / 14;
    header = limit(h / 6, 32, min(55, unit + 4));
    row = (h - header - pad) / 4;
    int x = pad, y = header, end = w - pad, b = header;
    int tw = max(88, min(120, 2 * unit));
    int dash = options.hideOnClose ? 0 : b;
    int gear = end - 2 * b - dash;
    add(gear - tw, 0, tw, b, THEME, L"");
    add(gear, 0, b, b, SETTINGS, L"");
    // Empty rectangle keeps key and tooltip indexes stable without a hit target.
    add(end - b - dash, 0, dash, b, HIDE, L"—");
    add(end - b, 0, b, b, QUIT, L"×");
    int modeWidth = limit(header * 17 / 10, 58, 86);
    add(modeLeft, 0, modeWidth, b, PHYSICAL, L"");
    LPCWSTR letters = activeLayout()->letters;
    BOOL showHints = physicalHook || options.hints == 1 || (!options.hints && mapping.selected == PHONETIC);
    for (int i = 0; i < 3; i++, y += row) {
        x = pad;
        if (i) {
            int a = i == 1 ? unit * 13 / 10 : unit * 17 / 10;
            add(x, y, a, row, i == 1 ? CAPS : SHIFT, i == 1 ? L"Caps" : L"Shift");
            x += a;
        }
        for (int c = 0; c < rowStart[i + 1] - rowStart[i]; c++) {
            WCHAR s[2] = {letters[rowStart[i] + c], 0};
            if (upperCase())
                CharUpperBuffW(s, 1);
            add(x, y, unit, row, LETTER, s);
            keys[count - 1].scan = scans[i][c];
            if (showHints)
                keys[count - 1].latin[0] = hints[i][c];
            x += unit;
        }
        if (i == 2) {
            add(x, y, unit, row, LETTER, L",");
            if (showHints)
                lstrcpyW(keys[count - 1].latin, L"S+/");
            x += unit;
            add(x, y, unit, row, LETTER, L".");
            if (showHints)
                lstrcpyW(keys[count - 1].latin, L"/");
            x += unit;
        }
        add(x, y, end - x, row,
            i == 0   ? BACK
            : i == 1 ? ENTER
                     : SHIFT,
            i == 0   ? L""
            : i == 1 ? L"Enter"
                     : L"Shift");
    }
    x = pad;
    int bottom = h - pad - y;
    LPCWSTR punctuation[] = {L"!", L"?", L"—", L"-", L":", L";", L"«", L"»"};
    for (int i = 0; i < 8; i++) {
        if (i == 4) {
            add(x, y, 4 * unit, bottom, SPACE, L"Пробел");
            x += 4 * unit;
        }
        add(x, y, unit, bottom, LETTER, punctuation[i]);
        if (*punctuation[i] == L'?')
            keys[count - 1].scan = 0x07;
        else if (options.punctuation)
            keys[count - 1].scan = i == 0 ? 2 : i == 4 ? 8 : i == 5 ? 5 : 0;
        x += unit;
    }
    add(x, y, end - x, bottom, STRESS, unit < 43 ? L"Ударение" : L"а́  Ударение");
    keys[count - 1].scan = 0x2b;
}
static void fill(HDC dc, RECT r, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, GetStockObject(DC_BRUSH));
}
static HFONT font(int size, int weight, LPCWSTR family) {
    return CreateFontW(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                       family);
}
static void label(HDC dc, RECT r, HFONT f, LPCWSTR s, COLORREF c) {
    HFONT old = SelectObject(dc, f);
    SetTextColor(dc, c);
    DrawTextW(dc, s, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, old);
}

static HFONT large, small, bar, hintFont;
static void releaseFonts(void) {
    if (large)
        DeleteObject(large);
    if (small)
        DeleteObject(small);
    if (bar)
        DeleteObject(bar);

    if (hintFont)
        DeleteObject(hintFont);
    large = small = bar = hintFont = NULL;
}
static void prepareFonts(int size) {
    static int lastZoom, lastSize, lastFace, lastBar, lastBold, lastHeader;
    int barSize = limit(min(unit, header) * 33 / 100, 12, 17);
    if (large && lastZoom == options.zoom && lastSize == size && lastFace == face &&
        lastBar == barSize && lastBold == bold && lastHeader == header)
        return;
    releaseFonts();
    BOOL script = face == 4;
    int pixels = script ? limit(size * 63 / 100, 19, 54) : limit(size / 2, 16, 42);
    pixels = min(size * (script ? 79 : 70) / 100, MulDiv(pixels, scales[options.zoom], 100));
    lastZoom = options.zoom;
    large = font(pixels, bold ? FW_BOLD : FW_NORMAL,
                 script ? (scriptFont ? L"RK Hand" : L"Segoe Script") : faces[face]);
    hintFont = font(limit(size / 5, 9, 14), 400, L"Segoe UI");

    lastBold = bold;
    lastHeader = header;
    small = font(limit(size * 30 / 100, 11, 21), 400, L"Segoe UI");
    bar = font(barSize, 400, L"Segoe UI");
    lastSize = size;
    lastFace = face;
    lastBar = barSize;
}
// Use a common 4x4 coverage sampler for icons.
static BOOL inDisc(double x, double y, double radius) { return x * x + y * y < radius * radius; }
static BOOL symbolSample(int action, double x, double y) {
    if (action == BACK) {
        // Inset the three straight edges and both sloped edges by equal distances.
        double ay = fabs(y), slope = -.8 * x + .6 * ay;
        double edge = max(max(x - .91, ay - .64), slope - .76);
        double dx = fabs(x - .19);
        return (edge <= 0 && edge >= -.14) ||
               (fabs(dx - ay) <= .10 && dx + ay <= .55);
    }
    if (action == PHYSICAL) {
        double ax = fabs(x), ay = fabs(y);
        if (!inDisc(max(0., ax - .78), max(0., ay - .50), .18))
            return FALSE;
        if (y > .28 && y < .47 && ax < .49)
            return FALSE;
        if (fabs(ax - .20) < .105 || fabs(ax - .60) < .105)
            if (fabs(y + .39) < .105 || fabs(y + .045) < .105)
                return FALSE;
        return TRUE;
    }
    if (action == THEME) {
        // Four paint wells and a thumb cutout.
        if (!inDisc(x, y, .97) || inDisc(x + .61, y - .10, .145) ||
            inDisc(x + .45, y + .42, .145) || inDisc(x - .07, y + .62, .145) ||
            inDisc(x - .54, y + .30, .145))
            return FALSE;
        // Tangent arcs join the rim to the cutout on either side.
        double u = max(x, y), v = min(x, y);
        const double tip = .724348;
        if (v > 0 && (u - .32) * .32 > (.32 - v) * (tip - .32))
            return inDisc(u - tip, v, .97 - tip);
        return !inDisc(x - .32, y - .32, .27);
    }
    double a = fabs(remainder(atan2(y, x), 0.7853981634));
    double ext = a < .124 ? .98 : a > .212 ? .756 : .98 - 2.545 * (a - .124);
    double rr = x * x + y * y;
    return rr < ext * ext && rr > .092;
}
static int symbolSize(void) { return limit(header / 2, 16, 28); }
static void drawSymbol(HDC dc, RECT r, COLORREF bg, COLORREF ink, int action) {
    int d = action == BACK ? limit(min(unit, row) / 2, 17, 48) : symbolSize();
    typedef struct {
        DWORD *pixels;
        int size;
        COLORREF ink, bg;
    } IconCache;
    static DWORD toolbar[3][28 * 28], backspace[48 * 48];
    static IconCache caches[] = {{toolbar[0]}, {toolbar[1]}, {toolbar[2]}, {backspace}};
    IconCache *cache = &caches[action == BACK ? 3 : action == PHYSICAL ? 2 : action == THEME];
    DWORD *pixels = cache->pixels;
    if (cache->size != d || cache->ink != ink || cache->bg != bg) {
        cache->size = d;
        cache->ink = ink;
        cache->bg = bg;
        for (int y = 0; y < d; y++)
            for (int x = 0; x < d; x++) {
                int cover = 0;
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 4; i++) {
                        double dx = (x * 8 + i * 2 + 1 - 4 * d) / (4.0 * d),
                               dy = (y * 8 + j * 2 + 1 - 4 * d) / (4.0 * d);
                        if (symbolSample(action, dx, dy))
                            cover++;
                    }
                DWORD rgb = 0;
                for (int q = 0; q < 24; q += 8)
                    rgb =
                        (rgb << 8) |
                        ((((bg >> q) & 255) * (16 - cover) + ((ink >> q) & 255) * cover + 8) / 16);
                pixels[y * d + x] = rgb;
            }
    }
    BITMAPINFO b = {0};
    b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    b.bmiHeader.biPlanes = 1;
    b.bmiHeader.biBitCount = 32;
    b.bmiHeader.biWidth = d;
    b.bmiHeader.biHeight = -d;
    SetDIBitsToDevice(dc, (r.left + r.right - d) / 2, (r.top + r.bottom - d) / 2, d, d, 0, 0, 0, d,
                      pixels, &b, DIB_RGB_COLORS);
}
// The keyboard, system tray and dialog may use three different colors.
static HICON iconAt(int size, int variant) {
    return (HICON)LoadImageW(instance, MAKEINTRESOURCEW(variant), IMAGE_ICON, size, size,
                             LR_DEFAULTCOLOR);
}
static int contrastingIcon(COLORREF background) {
    return GetGValue(background) >= 145 ? LIGHT_ICON : DARK_ICON;
}
static void refreshIcons(HWND h) {
    int size = GetSystemMetrics(SM_CXSMICON);
    DWORD light = systemTheme == 0, bytes = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,
                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"SystemUsesLightTheme", RRF_RT_REG_DWORD, NULL, &light, &bytes);
    HICON notify = iconAt(size, light ? LIGHT_ICON : DARK_ICON);
    HICON chrome = iconAt(size, contrastingIcon(GetSysColor(COLOR_ACTIVECAPTION)));
    if (chrome) {
        HICON previous = smallIcon;
        smallIcon = chrome;
        SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)chrome);
        if (dialog)
            SendMessageW(dialog, WM_SETICON, ICON_SMALL, (LPARAM)chrome);
        if (editor)
            SendMessageW(editor, WM_SETICON, ICON_SMALL, (LPARAM)chrome);
        if (previous)
            DestroyIcon(previous);
    }
    if (notify) {
        HICON previous = tray.hIcon;
        tray.hIcon = notify;
        if (added)
            Shell_NotifyIconW(NIM_MODIFY, &tray);
        if (previous)
            DestroyIcon(previous);
    }
}
static void drawMark(HDC dc, int d) {
    int variant = contrastingIcon(palette()->base);
    if (iconSize != d || headerVariant != variant) {
        if (headerIcon)
            DestroyIcon(headerIcon);
        headerIcon = iconAt(d, variant);
        iconSize = d;
        headerVariant = variant;
    }
    if (headerIcon)
        DrawIconEx(dc, pad, 5, headerIcon, d, d, 0, NULL, DI_NORMAL);
}
// These two badges sit directly on the title bar. Supersample only the
// four small corner patches, leaving text and the center at native scale.
static void drawBadge(HDC dc, RECT r, COLORREF ink, COLORREF base) {
    int radius = limit(header / 9, 4, 6);
    fill(dc, r, ink);
    for (int y = 0; y < radius; y++)
        for (int x = 0; x < radius; x++) {
            int coverage = 0;
            for (int j = 0; j < 8; j++)
                for (int i = 0; i < 8; i++) {
                    int dx = 16 * (radius - x) - 2 * i - 1, dy = 16 * (radius - y) - 2 * j - 1;
                    coverage += dx * dx + dy * dy <= 256 * radius * radius;
                }
            if (coverage == 64)
                continue;
            COLORREF color = 0;
            for (int bit = 0; bit < 24; bit += 8) {
                DWORD value =
                    ((ink >> bit) & 255) * coverage + ((base >> bit) & 255) * (64 - coverage);
                color |= ((value + 32) / 64) << bit;
            }
            SetPixelV(dc, r.left + x, r.top + y, color);
            SetPixelV(dc, r.left + x, r.bottom - 1 - y, color);
            SetPixelV(dc, r.right - 1 - x, r.top + y, color);
            SetPixelV(dc, r.right - 1 - x, r.bottom - 1 - y, color);
        }
}
// Keep the shortcut inside the existing draggable area. Only show the live binding.
static void arrangeHeader(HWND h) {
    int left = pad + header - 10 + header / 5;
    RECT *mode = &keys[4].box;
    int width = mode->right - mode->left;
    prepareFonts(min(unit, row));
    HDC dc = GetDC(h);
    HFONT old = SelectObject(dc, bar);
    SIZE size = {0};
    LPCWSTR name = theme == SYSTEM_THEME ? L"Windows" : palette()->name;
    GetTextExtentPoint32W(dc, name, lstrlenW(name), &size);
    // Match the gear's side insets, with a small fixed icon-to-label gap.
    int right = keys[0].box.left = keys[0].box.right - header - 4 - size.cx;
    int space = max(0, right - width - left - 9);
    lstrcpyW(shortcutLabel, L"No shortcut");
    for (int pass = 0; pass < 2; pass++) {
        if (registered)
            shortcutText(shortcut, shortcutLabel, pass == 0);
        GetTextExtentPoint32W(dc, shortcutLabel, lstrlenW(shortcutLabel), &size);
        if (!registered || size.cx + 16 <= space)
            break;
    }
    SelectObject(dc, old);
    ReleaseDC(h, dc);
    int height = min(header - 8, size.cy + 6);
    SetRect(&shortcutBadge, left, (header - height) / 2,
            left + (space < 36 ? 0 : min(space, max(height, size.cx + 16))),
            (header + height) / 2);
    mode->left = min(right - width - 4, (shortcutBadge.right + right - width) / 2);
    mode->right = mode->left + width;
    modeLeft = mode->left;
}
static void drawShortcut(HDC dc, const Palette *p) {
    RECT badge = shortcutBadge;
    if (IsRectEmpty(&badge))
        return;
    HFONT old = SelectObject(dc, bar);
    drawBadge(dc, badge, p->hover, p->base);
    SetTextColor(dc, p->ink);
    InflateRect(&badge, -5, 0);
    DrawTextW(dc, shortcutLabel, -1, &badge,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, old);
}
static void updateTips(HWND h) {
    if (count)
        arrangeHeader(h);
    if (!tips)
        return;
    SendMessageW(tips, TTM_SETMAXTIPWIDTH, 0, px(330));
    static WCHAR modeTip[256];
    modeTip[0] = 0;
    if (modeId) {
        shortcutText(modeKey, modeTip, TRUE);
        lstrcatW(modeTip, L" – ");
    }
    lstrcatW(modeTip, physicalHook
        ? L"Return to normal typing."
        : L"Type Russian with your physical keyboard.\r\n"
          L"US positions: / period, Shift+/ comma, Shift+6 ?, backslash stress.");
    for (int i = 0; i < count; i++) {
        LPWSTR text = NULL;
        switch (keys[i].action) {
        case PHYSICAL:
            text = modeTip;
            break;
        case THEME:
            text = L"Click to cycle themes. Right-click to choose one.";
            break;
        case SETTINGS:
            text = L"Settings";
            break;
        case HIDE:
            text = L"Hide in tray";
            break;
        case QUIT:
            text = options.hideOnClose ? L"Minimize to tray" : L"Exit";
            break;
        case STRESS:
            text = L"Add a stress mark after a vowel (backslash in Bind mode)";
            break;
        case BACK:
            text = L"Backspace. Hold to repeat.";
            break;
        case ENTER:
            text = L"Shift + Enter for a new line in supported apps";
            break;
        }
        if (!text)
            continue;
        TOOLINFOW t = {0};
        t.cbSize = sizeof(t);
        t.hwnd = h;
        t.uId = i + 1;
        t.uFlags = TTF_SUBCLASS;
        t.rect = keys[i].box;
        t.lpszText = text;
        TOOLINFOW existing = {.cbSize = sizeof(existing), .hwnd = h, .uId = t.uId};
        if (!SendMessageW(tips, TTM_GETTOOLINFOW, 0, (LPARAM)&existing))
            SendMessageW(tips, TTM_ADDTOOLW, 0, (LPARAM)&t);
        else {
            SendMessageW(tips, TTM_NEWTOOLRECTW, 0, (LPARAM)&t);
            SendMessageW(tips, TTM_UPDATETIPTEXTW, 0, (LPARAM)&t);
        }
    }
}
static void paint(HWND h) {
    PAINTSTRUCT ps;
    HDC dst = BeginPaint(h, &ps);
    RECT client;
    GetClientRect(h, &client);
    int w = client.right, ht = client.bottom;

    // Limit temporary storage and drawing to the invalidated area.
    RECT dirty = ps.rcPaint, clip;
    int dw = dirty.right - dirty.left, dh = dirty.bottom - dirty.top;
    if (dw <= 0 || dh <= 0) {
        EndPaint(h, &ps);
        return;
    }
    HDC dc = CreateCompatibleDC(dst);
    HBITMAP bmp = CreateCompatibleBitmap(dst, dw, dh);
    HBITMAP old = SelectObject(dc, bmp);
    SetViewportOrgEx(dc, -dirty.left, -dirty.top, NULL);
    SetBkMode(dc, TRANSPARENT);
    const Palette *p = palette();
    fill(dc, client, p->line);
    InflateRect(&client, -1, -1);
    fill(dc, client, p->base);
    RECT grid = {pad, header, w - pad + 1, ht - pad + 1};
    fill(dc, grid, p->line);
    int size = min(unit, row);
    prepareFonts(size);
    if (dirty.top < header && dirty.left < pad + header)
        drawMark(dc, header - 10);
    if (dirty.top < header && count && dirty.left < keys[0].box.left)
        drawShortcut(dc, p);
    for (int i = 0; i < count; i++) {
        Key k = keys[i];
        RECT r = k.box;
        if (!IntersectRect(&clip, &r, &dirty))
            continue;
        BOOL top = k.action >= THEME;
        BOOL active = (k.action == CAPS && (caps ^ hardwareCaps)) ||
                      (k.action == SHIFT && (shift || hardwareShift)) ||
                      (k.action == PHYSICAL && physicalHook) ||
                      (physicalHook && k.scan &&
                       (routes[k.scan] == TRANSLATED || (highlightUntil[k.scan] &&
                                         (LONG)(highlightUntil[k.scan] - GetTickCount()) > 0)));
        COLORREF bg = active ? p->selected : p->base, fg = active ? p->accent : p->ink;
        if (!top) {
            r.left++;
            r.top++;
        } else
            InflateRect(&r, -2, -3);
        if (hover == i) {
            bg = i == down || active ? p->selected : p->hover;
            fg = p->accent;
            if (k.action == QUIT && !options.hideOnClose) {
                bg = RGB(196, 48, 55);
                fg = WHITE;
            }
        }
        if (k.action == PHYSICAL) {
            int cy = header / 2, d = symbolSize(), x = r.left + 6;
            COLORREF shade = active ? p->accent : (hover == i ? p->selected : p->hover);
            COLORREF tone = active ? p->base : p->ink;
            int ht = limit(header * 3 / 10, 11, 16);
            drawBadge(dc, (RECT){r.left, cy - ht, r.right, cy + ht}, shade, p->base);
            RECT symbol = {x, cy - d / 2, x + d, cy + (d + 1) / 2};
            drawSymbol(dc, symbol, shade, tone, PHYSICAL);
            r.left = x + d;
            r.right -= 2;
            label(dc, r, bar, active ? L"RU" : L"Off", tone);
            continue;
        }
        fill(dc, r, bg);
        if (k.action == SETTINGS || k.action == THEME) {
            RECT symbol = r;
            if (k.action == THEME) {
                LPCWSTR name = theme == SYSTEM_THEME ? L"Windows" : p->name;
                HFONT old = SelectObject(dc, bar);
                SIZE text = {0};
                GetTextExtentPoint32W(dc, name, lstrlenW(name), &text);
                SelectObject(dc, old);
                int spare = r.right - r.left - symbolSize() - text.cx;
                int gap = 4;
                symbol.left = r.left + max(0, (spare - gap) / 2);
                symbol.right = symbol.left + symbolSize();
                r.left = symbol.right + gap;
                r.right = min(r.right, r.left + text.cx);
                label(dc, r, bar, name, fg);
            }
            drawSymbol(dc, symbol, bg, fg, k.action);
            continue;
        }
        if (k.latin[0]) {
            int a = limit(size / 5, 9, 14);
            RECT corner = {r.left + 1, r.top + 1, r.left + a + 5, r.top + a + 4};
            if (k.latin[1])
                corner.right = min(r.right, r.left + 2 * a + 6);
            label(dc, corner, hintFont, k.latin, p->ink);
            if (size < 38)
                r.left += 6;
            r.top += 3;
        }
        HFONT f = k.action == LETTER ? large : top ? bar : small;
        if (k.action == QUIT || k.action == HIDE) {
            int x = (r.left + r.right) / 2, y = (r.top + r.bottom) / 2, a = header / 8;
            HGDIOBJ prev = SelectObject(dc, GetStockObject(DC_PEN));
            SetDCPenColor(dc, fg);
            if (k.action == HIDE) {
                MoveToEx(dc, x - a - 1, y, NULL);
                LineTo(dc, x + a + 2, y);
            } else {
                MoveToEx(dc, x - a, y - a, NULL);
                LineTo(dc, x + a + 1, y + a + 1);
                MoveToEx(dc, x - a, y + a, NULL);
                LineTo(dc, x + a + 1, y - a - 1);
            }
            SelectObject(dc, prev);
        } else if (k.action == BACK) {
            drawSymbol(dc, r, bg, fg, BACK);
        } else
            label(dc, r, f, k.text, fg);
    }
    SetViewportOrgEx(dc, 0, 0, NULL);
    BitBlt(dst, dirty.left, dirty.top, dw, dh, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    EndPaint(h, &ps);
}
static void redrawKey(HWND h, int index) {
    if (index >= 0 && index < count)
        InvalidateRect(h, &keys[index].box, FALSE);
}
static int hit(POINT p) {
    for (int i = 0; i < count; i++)
        if (PtInRect(&keys[i].box, p))
            return i;
    return -1;
}
static int border(HWND h, POINT p) {
    if (options.lockSize)
        return 0;
    RECT r;
    GetClientRect(h, &r);
    return (p.x < 6 ? 1 : p.x >= r.right - 6 ? 2 : 0) | (p.y < 5 ? 4 : p.y >= r.bottom - 6 ? 8 : 0);
}
// Backspace fires on mouse-down. A timer exists only while the key is held.
enum { REPEAT_TIMER = 3 };
static HWND repeatTarget, repeatFocus;
static UINT repeatPeriod;
static BOOL initialDelay;
static HWND focusedControl(void) {
    GUITHREADINFO info = {sizeof(info)};
    return GetGUIThreadInfo(0, &info) ? info.hwndFocus : NULL;
}
static void stopBackspace(HWND h) {
    if (!repeatTarget)
        return;
    KillTimer(h, REPEAT_TIMER);
    repeatTarget = repeatFocus = NULL;
    redrawKey(h, down);
    down = -1;
}
static void startBackspace(HWND h) {
    HWND target = GetForegroundWindow();
    if (!target || target == h || target == dialog)
        return;
    HWND focused = focusedControl();
    if (target != clickWindow || focused != clickFocus)
        return;
    if (bypassModifiers())
        return;
    accentFocus = NULL;
    if (!sendKey(VK_BACK, 0, FALSE))
        return;
    clickSound(DELETE_CLICK);
    if (!focused)
        return;
    repeatTarget = target;
    repeatFocus = focused;
    UINT delay = 1, speed = 20;
    SystemParametersInfoW(SPI_GETKEYBOARDDELAY, 0, &delay, 0);
    SystemParametersInfoW(SPI_GETKEYBOARDSPEED, 0, &speed, 0);
    // Windows maps speed 0..31 to approximately 2.5..30 repeats per second.
    repeatPeriod = 12400 / (31 + 11 * min(speed, 31));
    initialDelay = TRUE;
    if (!SetTimer(h, REPEAT_TIMER, 250 * (1 + min(delay, 3)), NULL))
        stopBackspace(h);
}
static void repeatBackspace(HWND h) {
    if (!repeatTarget)
        return;
    POINT pt;
    int primary = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
    if (down < 0 || keys[down].action != BACK || !IsWindowVisible(h) ||
        !(GetAsyncKeyState(primary) & 0x8000) || !GetCursorPos(&pt) || WindowFromPoint(pt) != h ||
        !ScreenToClient(h, &pt) || hit(pt) != down || border(h, pt) ||
        GetForegroundWindow() != repeatTarget || focusedControl() != repeatFocus ||
        bypassModifiers()) {
        stopBackspace(h);
        return;
    }
    // SendInput can be routed to a newly focused edit box while an event is queued.
    // Standard Edit controls handle a backspace character addressed to the original HWND.
    WCHAR cls[32];
    BOOL nativeEdit = GetClassNameW(repeatFocus, cls, ARRAYSIZE(cls)) && !lstrcmpiW(cls, L"Edit");
    BOOL sent = nativeEdit ? PostMessageW(repeatFocus, WM_CHAR, L'\b', 1 | (0x0e << 16))
                           : sendKey(VK_BACK, 0, FALSE);
    if (!sent) {
        stopBackspace(h);
        return;
    }
    clickSound(REPEAT_CLICK);
    if (initialDelay) {
        initialDelay = FALSE;
        if (!SetTimer(h, REPEAT_TIMER, repeatPeriod, NULL))
            stopBackspace(h);
    }
}
enum { MOVE_WINDOW = 16, HEADER_PENDING = 32 };
// Background windows have limited mouse capture. Poll only while dragging.
static void drag(HWND h, const POINT *buttonUp) {
    POINT p;
    // A quick click can be followed by pointer movement before WM_LBUTTONUP is handled.
    if (buttonUp) {
        p = *buttonUp;
        ClientToScreen(h, &p);
    } else
        GetCursorPos(&p);
    int dx = p.x - origin.x, dy = p.y - origin.y;
    BOOL released =
        buttonUp ||
        !(GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000);
    // A header control click becomes a move only after crossing the system drag threshold.
    if (edge == HEADER_PENDING) {
        if (abs(dx) < GetSystemMetrics(SM_CXDRAG) && abs(dy) < GetSystemMetrics(SM_CYDRAG)) {
            if (released) {
                KillTimer(h, 2);
                edge = 0;
                int i = down;
                down = -1;
                redrawKey(h, i);
                ScreenToClient(h, &p);
                if (i >= 0 && hit(p) == i)
                    press(keys[i]);
            }
            return;
        }
        if (options.lockMove || (released && !buttonUp)) {
            KillTimer(h, 2);
            edge = 0;
            redrawKey(h, down);
            down = -1;
            return;
        }
        edge = MOVE_WINDOW;
        redrawKey(h, down);
        down = -1;
        SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
    }
    RECT r = start;
    if (edge == MOVE_WINDOW) {
        OffsetRect(&r, dx, dy);
        MONITORINFO m = {sizeof(m)};
        GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &m);
        RECT a = m.rcWork;
        if (options.snap) {
            int snap = px(SNAP_DISTANCE);
            if (abs(r.left - a.left) <= snap)
                OffsetRect(&r, a.left - r.left, 0);
            else if (abs(r.right - a.right) <= snap)
                OffsetRect(&r, a.right - r.right, 0);
            if (abs(r.top - a.top) <= snap)
                OffsetRect(&r, 0, a.top - r.top);
            else if (abs(r.bottom - a.bottom) <= snap)
                OffsetRect(&r, 0, a.bottom - r.bottom);
        }
        // Preserve intentional overhang, but leave enough header to grab again.
        if (released) {
            int grip = min(px(60), r.right - r.left);
            int x = limit(r.left, a.left + grip - (r.right - r.left), a.right - grip);
            int y = limit(r.top, a.top, a.bottom - header);
            OffsetRect(&r, x - r.left, y - r.top);
        }
    }
    if (edge & 1)
        r.left = min(r.right - px(420), r.left + dx);
    if (edge & 2)
        r.right = max(r.left + px(420), r.right + dx);
    if (edge & 4)
        r.top = min(r.bottom - px(164), r.top + dy);
    if (edge & 8)
        r.bottom = max(r.top + px(164), r.bottom + dy);
    RECT current;
    if (!GetWindowRect(h, &current) || !EqualRect(&r, &current))
        SetWindowPos(h, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOACTIVATE | SWP_NOZORDER | (edge == MOVE_WINDOW ? SWP_NOSIZE : 0));
    if (released) {
        KillTimer(h, 2);
        edge = 0;
        saveRect();
    }
}
static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    if (msg == taskbar && taskbar) {
        addTray();
        return 0;
    }
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(h);
        return 0;
    case WM_CANCELMODE:
        if (edge) {
            KillTimer(h, 2);
            edge = 0;
            redrawKey(h, down);
            down = -1;
        }
        stopBackspace(h);
        break;
    case WM_CAPTURECHANGED:
    case WM_SHOWWINDOW:
        if (msg == WM_SHOWWINDOW && h == mainWin) {
            if (!wp && !options.trayBind)
                suspendPhysical();
            else if (wp && !editor && physicalWanted && !physicalHook)
                setPhysical(TRUE);
        }
        stopBackspace(h);
        break;
    case WM_SIZE:
        stopBackspace(h);
        if (wp == SIZE_MINIMIZED)
            ShowWindow(h, SW_HIDE);
        else {
            layout(LOWORD(lp), HIWORD(lp));
            updateTips(h);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_DPICHANGED: {
        dpi = HIWORD(wp);
        RECT *r = (RECT *)lp;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        if (edge) {
            GetWindowRect(h, &start);
            GetCursorPos(&origin);
        } else if (h == mainWin)
            saveRect();
        return 0;
    }
    case WM_SYSCOLORCHANGE:
    case WM_SETTINGCHANGE:
        checkSystemTheme();
        popup_refresh();
        if (h == mainWin)
            refreshIcons(h);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_DISPLAYCHANGE:
        place();
        if (dialog && !parked)
            positionDialog(dialog);
        if (editor && !parked)
            positionDialog(editor);
        return 0;
    case WM_SETCURSOR: {
        if (menuActive || wp != (WPARAM)h || LOWORD(lp) != HTCLIENT) {
            SetCursor(LoadCursorW(NULL, IDC_ARROW));
            return TRUE;
        }
        GetCursorPos(&p);
        ScreenToClient(h, &p);
        RECT bounds;
        GetClientRect(h, &bounds);
        if (!PtInRect(&bounds, p)) {
            SetCursor(LoadCursorW(NULL, IDC_ARROW));
            return TRUE;
        }
        int b = edge ? edge : border(h, p);
        if (b == HEADER_PENDING)
            b = 0;
        LPCWSTR cur = b == MOVE_WINDOW                    ? IDC_SIZEALL
                      : b == 5 || b == 10                 ? IDC_SIZENWSE
                      : b == 6 || b == 9                  ? IDC_SIZENESW
                      : b & 3                             ? IDC_SIZEWE
                      : b & 12                            ? IDC_SIZENS
                      : hit(p) >= 0                       ? IDC_HAND
                      : p.y < header && !options.lockMove ? IDC_SIZEALL
                                                          : IDC_ARROW;
        SetCursor(LoadCursorW(NULL, cur));
        return TRUE;
    }
    case WM_MOUSEMOVE: {
        if (edge && (wp & MK_LBUTTON)) {
            drag(h, NULL);
            return 0;
        }
        if (!tracking) {
            TRACKMOUSEEVENT e = {sizeof(e), TME_LEAVE, h, 0};
            tracking = TrackMouseEvent(&e);
            if (options.opaqueHover)
                applyOpacity(h);
        }
        int now = border(h, p) ? -1 : hit(p);
        if (repeatTarget && now != down)
            stopBackspace(h);
        if (hover != now) {
            redrawKey(h, hover);
            hover = now;
            redrawKey(h, hover);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        stopBackspace(h);
        tracking = FALSE;
        if (options.opaqueHover)
            applyOpacity(h);
        redrawKey(h, hover);
        redrawKey(h, down);
        hover = -1;
        if (edge != HEADER_PENDING)
            down = -1;
        return 0;
    case WM_LBUTTONDOWN:
        stopBackspace(h);
        edge = border(h, p);
        down = edge ? -1 : hit(p);
        if (down < 0 && !edge && options.lockMove)
            return 0;
        clickWindow = GetForegroundWindow();
        clickFocus = focusedControl();
        // A typing key fires exactly once on contact. Only Backspace repeats.
        if (down >= 0 && keys[down].action < THEME) {
            BOOL wasCaps = caps, wasShift = shift;
            if (keys[down].action == BACK)
                startBackspace(h);
            else
                press(keys[down]);
            if (wasCaps != caps || wasShift != shift) {
                RECT r;
                GetClientRect(h, &r);
                layout(r.right, r.bottom);
                InvalidateRect(h, NULL, FALSE);
            }
        } else if (down < 0 || keys[down].action == PHYSICAL || keys[down].action == THEME ||
                   keys[down].action == SETTINGS) {
            if (!edge)
                edge = down < 0 ? MOVE_WINDOW : HEADER_PENDING;
            GetWindowRect(h, &start);
            origin = p;
            ClientToScreen(h, &origin);
            SetTimer(h, 2, 15, NULL);
        }
        redrawKey(h, down);
        return 0;
    case WM_LBUTTONUP: {
        stopBackspace(h);
        if (edge) {
            drag(h, &p);
            return 0;
        }
        int i = down;
        down = -1;
        redrawKey(h, i);
        if (i >= 0 && keys[i].action >= THEME && i == hit(p))
            press(keys[i]);
        return 0;
    }
    case WM_RBUTTONUP:
        if (hit(p) == 0)
            themeMenu();
        else
            menu();
        return 0;
    case PHYSICAL_FEEDBACK:
        if (physicalHook && IsWindowVisible(h)) {
            if (wp && wp < 64) {
                highlightUntil[wp] = GetTickCount() + 115;
                SetTimer(h, LIGHT_TIMER, 120, NULL);
            }
            RECT r;
            GetClientRect(h, &r);
            layout(r.right, r.bottom);
            InvalidateRect(h, NULL, FALSE);
            if (lp >= 1 && lp <= CLICK_COUNT)
                clickSound((int)lp - 1);
        }
        return 0;
    case WM_TIMER:
        if (wp == LEARN_TIMER) {
            features_tick(dialog);
            return 0;
        }
        if (wp == LIGHT_TIMER) {
            KillTimer(h, LIGHT_TIMER);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (wp == 1)
            addTray();
        else if (wp == AUDIO_IDLE)
            closeAudio(h);
        else if (wp == REPEAT_TIMER)
            repeatBackspace(h);
        else if (wp == 2 && edge)
            drag(h, NULL);
        return 0;
    case WM_HOTKEY:
        if (!IsWindowEnabled(h) && !editor) return 0;
        if (editor) {
            if (registered && wp == shortcut)
                toggle();
            return 0;
        }
        if (features_key(wp, recording))
            return 0;
        if (modeId && wp == modeId) {
            if (dialog && recording) {
                showKey(dialog, modeKey);
                return 0;
            }
            if (!IsWindowVisible(h) && !options.trayBind) {
                physicalWanted = FALSE;
                toggle();
                setPhysical(TRUE);
            } else
                setPhysical(!physicalWanted);
            return 0;
        }
        if (!registered || wp != shortcut)
            return 0;
        if (dialog && recording)
            showKey(dialog, shortcut);
        else if (!dialog || IsWindowEnabled(dialog))
            toggle();
        return 0;
    case OPEN_WORDS:
        if (IsWindowEnabled(h) && !editor) vocabulary(h);
        return 0;
    case WM_APP + 2:
        if (!IsWindowVisible(h))
            toggle();
        return 0;
    case TRAY:
        if (!IsWindowEnabled(h)) return 0;
        if (lp == WM_LBUTTONUP)
            toggle();
        if (lp == WM_RBUTTONUP)
            menu();
        return 0;
    case WM_CLOSE:
        if (options.hideOnClose && (added || registered))
            hideKeyboard();
        else
            DestroyWindow(h);
        return 0;
    case WM_ENDSESSION:
        if (wp)
            DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        KillTimer(h, 1);
        KillTimer(h, 2);
        if (foregroundHook) UnhookWinEvent(foregroundHook);
        suspendPhysical();
        features_shutdown();
        setModeKey(0);
        closeAudio(h);
        stopBackspace(h);
        releaseFonts();
        if (headerIcon)
            DestroyIcon(headerIcon);
        if (tips)
            DestroyWindow(tips);
        if (scriptFont)
            RemoveFontMemResourceEx(scriptFont);
        if (added)
            Shell_NotifyIconW(NIM_DELETE, &tray);
        if (tray.hIcon)
            DestroyIcon(tray.hIcon);
        if (registered)
            UnregisterHotKey(h, shortcut);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR args, int show) {
    instance = inst;
#ifndef RK_TEST
    if (FindWindowW(LEGACY_NAME L".Floating.1", NULL)) {
        warn(NULL, L"Exit the previous keyboard from the tray before starting RuKeyboard.");
        return 0;
    }
#endif
    HANDLE mutex = CreateMutexW(NULL, FALSE, L"Local\\" TITLE L".Single.1");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(CLASS, NULL);
        if (other)
            PostMessageW(other, WM_APP + 2, 0, 0);
        return 0;
    }
    INITCOMMONCONTROLSEX init = {sizeof(init), ICC_WIN95_CLASSES};
    InitCommonControlsEx(&init);

    if (GetModuleFileNameW(NULL, exe, MAX_PATH) >= MAX_PATH - 24) {
        warn(NULL, L"Please use a shorter folder path.");
        return 1;
    }
    wsprintfW(command, L"\"%s\" /tray", exe);
    lstrcpyW(ini, exe);
    lstrcpyW(wcsrchr(ini, L'\\') + 1, TITLE L".ini");
    if (!openProfile()) {
        WCHAR folder[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, folder)) &&
            lstrlenW(folder) < MAX_PATH - 24)
            wsprintfW(ini, L"%s\\" TITLE L".ini", folder);
        if (!openProfile())
            warn(NULL, L"Settings cannot be saved here.");
    }
#ifndef RK_TEST
    upgradeStartup();
#endif
    corners = limit(readInt(L"Corners", 2), 0, 2);
    checkSystemTheme();
    options = (Options){limit(readInt(L"Opacity", 100), MIN_OPACITY, 100),
                        limit(readInt(L"LetterSize", 3), 0, 7),
                        limit(readInt(L"Hints", 0), 0, 2),
                        !!readInt(L"Hover", 0),
                        !!readInt(L"LockMove", 0),
                        !!readInt(L"LockSize", 0),
                        !!readInt(L"Snap", 0),
                        !!readInt(L"Sounds", 0),
                        !!readInt(L"HideOnClose", 0),
                        !!readInt(L"Punctuation", 0),
                        !!readInt(L"TrayBind", 0), !!readInt(L"DDNetChat", 0)};
    theme = limit(readInt(L"Theme", 0), 0, SYSTEM_THEME);
    int savedFont = readInt(L"Font", 0);
    for (int i = 0; i < ARRAYSIZE(fontIds); i++)
        if (savedFont == fontIds[i])
            face = i;
    bold = readInt(L"Bold", 0) != 0;
    loadLayout();
    if (damagedLayout)
        warn(NULL, L"Could not read the custom layout. The saved letters were left untouched.");
    loadScript();
    WNDCLASSW wc = {0};
    wc.hInstance = inst;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = CLASS;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&wc))
        return 1;
    mainWin = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, CLASS, TITLE,
                              WS_POPUP, 0, 0, 676, 240, NULL, NULL, inst, NULL);
    if (!mainWin)
        return 1;
    dpi = window_dpi(mainWin);
    place();
    applyOpacity(mainWin);
    shape(mainWin);

    tips = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, NULL,
                           WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, mainWin, NULL, inst,
                           NULL);
    if (tips) {
        SendMessageW(tips, TTM_SETDELAYTIME, TTDT_INITIAL, 750);
    }
    taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize = sizeof(tray);
    tray.hWnd = mainWin;
    tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    tray.uCallbackMessage = TRAY;
    refreshIcons(mainWin);
    lstrcpyW(tray.szTip, TITLE);
    addTray();
    int savedKey = readInt(L"Shortcut", DEFAULT_KEY);
    shortcut = (savedKey & ~0x1fff) || !LOBYTE(savedKey) || modifier(LOBYTE(savedKey))
                   ? DEFAULT_KEY : (WORD)savedKey;
    if (!bindKey(shortcut)) {
        warn(mainWin, L"Shortcut unavailable. Choose a different combination in Settings.");
    }
    int savedMode = readInt(L"ModeKey", MODE_DEFAULT);
    if ((savedMode && (!LOBYTE(savedMode) || modifier(LOBYTE(savedMode)) ||
                       (savedMode & ~0x0fff))) ||
        !setModeKey((WORD)savedMode)) {
        modeKey = 0;
        if (readInt(L"ModeKey", 0))
            warn(mainWin, L"Physical keyboard shortcut unavailable. Use the keyboard button or "
                          L"change the shortcut in Settings > Keyboard.");
    }
    updateTips(mainWin);
    features_init(mainWin, ini, exe);
    syncBindOptions();
    // Register once, after a successful launch. Never restore a removed entry
    // on subsequent runs or take over a different portable installation.
    if (freshProfile &&
        RegGetValueW(HKEY_CURRENT_USER, RUN, TITLE, RRF_RT_ANY, NULL, NULL, NULL) ==
            ERROR_FILE_NOT_FOUND &&
        RegGetValueW(HKEY_CURRENT_USER, RUN, LEGACY_NAME, RRF_RT_ANY, NULL, NULL, NULL) ==
            ERROR_FILE_NOT_FOUND && !setStartup(TRUE))
        warn(mainWin, L"Could not enable Launch on startup. Check Settings > General.");
    if (lstrcmpiW(args, L"/tray") || !registered || !added)
        ShowWindow(mainWin, SW_SHOWNOACTIVATE);
#ifndef RK_TEST
    if (freshProfile && lstrcmpiW(args,L"/tray")) welcome();
#else
    if (!lstrcmpiW(args,L"/welcome")) welcome();
#endif
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (dialog && captureKey(&msg))
            continue;
        if (dialog && !parked && IsDialogMessageW(dialog, &msg))
            continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (smallIcon)
        DestroyIcon(smallIcon);
    return 0;
}
