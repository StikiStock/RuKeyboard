// Exercise the real callback with synthetic events. No hook or real input is used.
// From the repository root run tests\check.cmd to build with all keyboard modules.
#include <windows.h>
#include <assert.h>
#include <stdio.h>
static UINT modifierDown, inserted, calls, lastFlags;
static UINT inject(UINT count, INPUT *keys, int size) {
    calls++;
    lastFlags = keys[0].ki.dwFlags;
    return min(count, inserted);
}
#define SendInput inject
#define CallNextHookEx(...) 0
#define GetForegroundWindow() ((HWND)1)
#define GetAsyncKeyState(vk) ((vk) == modifierDown ? 0x8000 : 0)
#define IsWindowVisible(h) TRUE
#define PostMessageW(...) TRUE
#include "../src/keyboard.c"

static int event(UINT flags) {
    KBDLLHOOKSTRUCT k = {.vkCode = 'A', .scanCode = 30, .flags = flags};
    return (int)translatePhysical(HC_ACTION, 0, (LPARAM)&k);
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
    inserted = 2;
    UINT modifiers[] = {VK_CONTROL, VK_MENU, VK_LWIN, VK_RWIN};
    for (int i = 0; i < ARRAYSIZE(modifiers); ++i) {
        assert(event(0) && event(0));
        modifierDown = modifiers[i];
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
    puts("Input routing checks passed.");
    return 0;
}
