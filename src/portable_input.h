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
static int observed = -1;
static BOOL bindActive(void) { return observed>=0 || (!nativeEngine && physicalHook); }
static void bindTip(void) {
    lstrcpyW(tray.szTip,observed==STANDARD ? TITLE L"  ·  Windows · Standard" :
        observed==PHONETIC ? TITLE L"  ·  Windows · Phonetic" :
        nativeEngine ? TITLE L"  ·  Windows input" :
        physicalHook ? TITLE L"  ·  RuBind Portable ON" : TITLE);
    if (added) Shell_NotifyIconW(NIM_MODIFY, &tray);
}
// This callback translates letters, punctuation and the combining stress mark. No text is collected.
// Rendering and audio are dispatched after the hook returns.
static LRESULT CALLBACK translatePhysical(int code, WPARAM event, LPARAM data) {
    if (code != HC_ACTION || nativeEngine || !physicalHook)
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
    // Check synchronously on every down. A queued language notification or a
    // display timer may lag behind Win+Space, especially with per-app layouts.
    DWORD tid = fg ? GetWindowThreadProcessId(fg,NULL) : 0;
    HKL target = tid ? GetKeyboardLayout(tid) : NULL;
    BOOL native = profileIndex(target)>=0;
    BOOL skip = native || !target || menuActive || recording || !fg || fg == mainWin || fg == dialog ||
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
    bindTip();
    shiftsHeld = 0;
    hardwareShift = hardwareCaps = backHeld = FALSE;
    ZeroMemory(routes, sizeof(routes));
    ZeroMemory(highlightUntil, sizeof(highlightUntil));
    KillTimer(mainWin, LIGHT_TIMER);
}
static void setPhysical(BOOL on) {
    suspendPhysical();
    physicalWanted = on && !nativeEngine;
    if (on && !nativeEngine) {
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
    refreshLayout();
}
