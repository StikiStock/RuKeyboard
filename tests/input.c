// Exercise the real callback with synthetic events. No hook or real input is used.
// From the repository root run tests\check.cmd to build with all keyboard modules.
#include <windows.h>
#include <assert.h>
#include <stdio.h>
static WCHAR emitted;
static UINT modifierDown, inserted, calls, lastFlags;
static UINT inject(UINT count, INPUT *keys, int size) {
    emitted = keys[0].ki.wScan;
    calls++;
    lastFlags = keys[0].ki.dwFlags;
    return min(count, inserted);
}
#define SendInput inject
#define CallNextHookEx(...) 0
#define GetForegroundWindow() ((HWND)1)
#define GetAsyncKeyState(vk) ((vk) == modifierDown ? 0x8000 : 0)
static BOOL shown = TRUE;
#define IsWindowVisible(h) shown
static int soundsSent;
static BOOL posted(UINT msg, LPARAM sound) {
    if (msg == WM_APP + 10 && sound == 1) ++soundsSent;
    return TRUE;
}
#define PostMessageW(h,msg,key,value) posted(msg,value)
#include "../src/keyboard.c"

static int event(UINT flags) {
    KBDLLHOOKSTRUCT k = {.vkCode = 'A', .scanCode = 30, .flags = flags};
    return (int)translatePhysical(HC_ACTION, 0, (LPARAM)&k);
}
static void gameKey(UINT vk, UINT scan) {
    KBDLLHOOKSTRUCT k = {.vkCode=vk,.scanCode=scan};
    assert(!translatePhysical(0,0,(LPARAM)&k));
    assert(!translatePhysical(0,0,(LPARAM)&k)); // repeat cannot reopen or close chat
    k.flags=LLKHF_UP;
    assert(!translatePhysical(0,0,(LPARAM)&k));
}
int main(void) {
    for (int pass = 0; pass < 3; pass++) {
        options.hideOnClose = pass == 1;
        layout(676, 240);
        POINT dash = {676 - pad - header - header / 2, header / 2};
        POINT close = {676 - pad - header / 2, header / 2};
        assert(hit(dash) >= 0 && hit(close) >= 0);
        assert(keys[hit(dash)].action == (options.hideOnClose ? SETTINGS : HIDE));
        assert(keys[hit(close)].action == QUIT && keys[4].action == PHYSICAL);
    }
    physicalHook = (HHOOK)1;
    layout(676, 240);
    int hintsFound = 0;
    for (int i = 0; i < count; ++i) {
        if (keys[i].action != LETTER) continue;
        if (!wcscmp(keys[i].text, L",")) {
            assert(!wcscmp(keys[i].latin, L"S+/"));
            ++hintsFound;
        }
        if (!wcscmp(keys[i].text, L".")) {
            assert(!wcscmp(keys[i].latin, L"/"));
            ++hintsFound;
        }
    }
    assert(hintsFound == 2);
    KBDLLHOOKSTRUCT left = {.vkCode = VK_LSHIFT, .scanCode = 0x2a};
    KBDLLHOOKSTRUCT right = {.vkCode = VK_RSHIFT, .scanCode = 0x36};
    for (int i = 0; i < 10; ++i)
        translatePhysical(HC_ACTION, 0, (LPARAM)&left);
    assert(hardwareShift && soundsSent == 1);
    translatePhysical(HC_ACTION, 0, (LPARAM)&right);
    left.flags = right.flags = LLKHF_UP;
    translatePhysical(HC_ACTION, 0, (LPARAM)&left);
    assert(hardwareShift && soundsSent == 2);
    translatePhysical(HC_ACTION, 0, (LPARAM)&right);
    assert(!hardwareShift && soundsSent == 2);
    inserted = 2;
    KBDLLHOOKSTRUCT punctuation = {.vkCode = VK_OEM_2, .scanCode = 0x35};
    for (int i = STANDARD; i <= CUSTOM; i++) {
        mapping.selected = i;
        for (int shifted = 0; shifted < 2; shifted++) {
            hardwareShift = shifted;
            hardwareCaps = TRUE;
            punctuation.flags = 0;
            assert(translatePhysical(0, 0, (LPARAM)&punctuation));
            assert(emitted == (shifted ? ',' : '.'));
            punctuation.flags = LLKHF_UP;
            assert(translatePhysical(0, 0, (LPARAM)&punctuation));
        }
    }
    KBDLLHOOKSTRUCT six = {.vkCode = '6', .scanCode = 0x07};
    hardwareShift = TRUE;
    assert(translatePhysical(0, 0, (LPARAM)&six) && emitted == '?');
    six.flags = LLKHF_UP;
    assert(translatePhysical(0, 0, (LPARAM)&six));
    hardwareShift = hardwareCaps = FALSE;
    six.flags = 0;
    assert(!translatePhysical(0, 0, (LPARAM)&six));
    six.flags = LLKHF_UP;
    assert(!translatePhysical(0, 0, (LPARAM)&six));
    BYTE numbers[] = {2, 5, 8};
    for (int i = 0; i < 3; ++i) {
        KBDLLHOOKSTRUCT key = {.vkCode = '0'+numbers[i]-1, .scanCode = numbers[i]};
        hardwareShift = TRUE;
        options.punctuation = FALSE;
        assert(!translatePhysical(0, 0, (LPARAM)&key));
        key.flags = LLKHF_UP;
        assert(!translatePhysical(0, 0, (LPARAM)&key));
        options.punctuation = TRUE;
        key.flags = 0;
        assert(translatePhysical(0, 0, (LPARAM)&key) && emitted == L"!;:"[i]);
        key.flags = LLKHF_UP;
        assert(translatePhysical(0, 0, (LPARAM)&key));
    }
    hardwareShift = options.punctuation = FALSE;
    mapping.selected = STANDARD;
    punctuation = (KBDLLHOOKSTRUCT){.vkCode = VK_OEM_5, .scanCode = 0x2b};
    calls = 0;
    assert(translatePhysical(0, 0, (LPARAM)&punctuation) && emitted == 0x301);
    assert(translatePhysical(0, 0, (LPARAM)&punctuation) && calls == 1);
    punctuation.flags = LLKHF_UP;
    assert(translatePhysical(0, 0, (LPARAM)&punctuation));
    UINT modifiers[] = {VK_CONTROL, VK_MENU, VK_LWIN, VK_RWIN};
    for (int i = 0; i < ARRAYSIZE(modifiers); ++i) {
        assert(event(0) && event(0));
        modifierDown = modifiers[i];
        punctuation.flags = 0;
        assert(!translatePhysical(0, 0, (LPARAM)&punctuation));
        punctuation.flags = LLKHF_UP;
        assert(!translatePhysical(0, 0, (LPARAM)&punctuation));
        assert(!event(0));
        modifierDown = 0;
        assert(!event(0) && !event(LLKHF_UP));
        modifierDown = modifiers[i];
        assert(!event(0));
        modifierDown = 0;
        assert(!event(0) && !event(LLKHF_UP));
        assert(event(0));
        modifierDown = modifiers[i];
        assert(event(LLKHF_UP));
        modifierDown = 0;
    }
    assert(!event(LLKHF_INJECTED) && !event(LLKHF_EXTENDED));
    assert(event(0));
    inserted = 0;
    assert(!event(0) && !event(LLKHF_UP));
    calls = 0;
    inserted = 1;
    assert(event(0) && calls == 2 && (lastFlags & KEYEVENTF_KEYUP));
    assert(event(LLKHF_UP));
    inserted = 2;
    shown = FALSE;
    assert(!event(0) && !event(LLKHF_UP));
    options.trayBind = TRUE;
    assert(event(0) && event(LLKHF_UP));
    options.ddnet = TRUE;
    gameWindow = (HWND)1;
    calls = 0;
    for (int i=0; i<50; i++) assert(!event(0));
    gameKey('T', 0x14);
    assert(gameChat && !event(0) && !event(LLKHF_UP) && !calls);
    assert(event(0) && calls==1);
    gameKey(VK_RETURN, 0x1c);
    assert(!gameChat && event(0) && event(LLKHF_UP) && calls==1);
    assert(!event(0) && !event(LLKHF_UP));
    gameKey('Y', 0x15);
    assert(gameChat && event(0) && event(LLKHF_UP));
    gameKey(VK_ESCAPE, 1);
    assert(!gameChat && !event(0) && !event(LLKHF_UP));
    gameKey(VK_RETURN, 0x1c);
    assert(gameChat);
    gameKey(VK_RETURN, 0x1c);
    assert(!gameChat);
    gameWindow=NULL;
    assert(event(0) && event(LLKHF_UP));
    puts("Input routing checks passed.");
    return 0;
}
