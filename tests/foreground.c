// Talk to a separate test-app process through the same WM_HOTKEY path used
// after registration. No keyboard events, focus attachment or input injection.
#undef NDEBUG
#include <windows.h>
#include <stdio.h>
#include <assert.h>

static void pump(DWORD duration) {
    ULONGLONG until=GetTickCount64()+duration;
    MSG msg;
    do {
        while (PeekMessageW(&msg,NULL,0,0,PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(5);
    } while (GetTickCount64()<until);
}
static BOOL request(HWND app, HWND field, HKL want) {
    if (GetForegroundWindow()!=field || GetFocus()!=field) return FALSE;
    if (!PostMessageW(app,WM_HOTKEY,0x3000,MAKELPARAM(MOD_CONTROL|MOD_ALT,'R'))) return FALSE;
    pump(900);
    printf("Target %p, actual %p, keyboard visible %d\n",want,GetKeyboardLayout(0),IsWindowVisible(app));
    fflush(stdout);
    return GetKeyboardLayout(0)==want;
}
int main(void) {
    HWND h=CreateWindowW(L"EDIT",L"",WS_VISIBLE|WS_OVERLAPPEDWINDOW|ES_MULTILINE,
                         40,40,360,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    assert(h);
    SetForegroundWindow(h);
    SetFocus(h);
    HKL old=GetKeyboardLayout(0);
    HKL persian=LoadKeyboardLayoutW(L"00050429",KLF_ACTIVATE);
    HKL builtin=LoadKeyboardLayoutW(L"00000419",KLF_ACTIVATE);
    assert(builtin && HIWORD((ULONG_PTR)builtin)==0x0419);
    HKL ru=LoadKeyboardLayoutW(L"A7B20419",KLF_ACTIVATE);
    assert(old && persian && ru && HIWORD((ULONG_PTR)ru)==0xf7b2);
    HWND app=FindWindowW(L"RuKeyboardTest.Floating.1",NULL);
    assert(app);
    for (int pass=0;pass<2;pass++) {
        HKL previous=pass ? persian : old;
        ActivateKeyboardLayout(previous,0);
        pump(350);
        if (pass) {
            PostMessageW(app,WM_CLOSE,0,0);
            pump(250);
            assert(!IsWindowVisible(app));
        }
        assert(request(app,h,ru));
        assert(request(app,h,previous));
    }
    ActivateKeyboardLayout(old,0);
    UnloadKeyboardLayout(ru);
    UnloadKeyboardLayout(builtin);
    UnloadKeyboardLayout(persian);
    DestroyWindow(h);
    puts("Foreground switching and return to English/Persian passed");
}
