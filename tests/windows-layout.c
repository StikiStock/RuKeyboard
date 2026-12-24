// Disposable Windows runner only. Both machine registrations must already exist.
// Exercise the OS translator, never manually load a keyboard DLL.
#undef NDEBUG
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
static WCHAR ini[MAX_PATH];
static int readInt(LPCWSTR key, int fallback) { return fallback; }
#include "../src/layout.h"

static WCHAR character(HKL layout, UINT scan, BOOL shift, BOOL caps) {
    BYTE state[256] = {0};
    state[VK_SHIFT] = shift ? 0x80 : 0;
    state[VK_CAPITAL] = caps ? 1 : 0;
    UINT vk = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, layout);
    WCHAR text[8];
    int n = ToUnicodeEx(vk, scan, state, text, ARRAYSIZE(text), 4, layout);
    if (n != 1) fprintf(stderr, "scan=%x vk=%x count=%d\n", scan,vk,n);
    assert(n == 1);
    return text[0];
}
int main(void) {
    HWND h = CreateWindowW(L"EDIT", L"", WS_VISIBLE | WS_OVERLAPPEDWINDOW | ES_MULTILINE,
                           20,20,360,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    assert(h);
    SetForegroundWindow(h);
    SetFocus(h);
    DWORD session;
    ProcessIdToSessionId(GetCurrentProcessId(),&session);
    printf("Session %ld, active %d, focus %d, foreground %d, loaded %d\n",
           session,GetActiveWindow()==h,GetFocus()==h,GetForegroundWindow()==h,GetKeyboardLayoutList(0,NULL));
    HKL old = GetKeyboardLayout(0);
    for (int i=0; i<2; ++i) {
        SetLastError(0);
        HKL layout = LoadKeyboardLayoutW(i ? L"A7B20419" : L"A7B10419", KLF_ACTIVATE);
        printf("Layout %d HKL %p, last error %ld\n",i,layout,GetLastError());
        fflush(stdout);
        if (!layout) {
            HKL control = LoadKeyboardLayoutW(L"00000419",KLF_ACTIVATE);
            printf("Built-in Russian control HKL %p, last error %ld\n",control,GetLastError());
            if (control) {
                ActivateKeyboardLayout(old,0);
                UnloadKeyboardLayout(control);
            }
            return 2;
        }
        assert(HIWORD((ULONG_PTR)layout)==0xf7b1+i);
        for (int r=0;r<3;r++) {
            for (int col=0;scans[r][col];col++) {
                for (int mask=0;mask<4;mask++) {
                    WCHAR want = presets[i].letters[rowStart[r]+col];
                    if (mask==1 || mask==2) CharUpperBuffW(&want,1);
                    assert(character(layout,scans[r][col],mask&1,mask&2)==want);
                }
            }
        }
        assert(MapVirtualKeyExW(0x1e,MAPVK_VSC_TO_VK_EX,layout)=='A');
        assert(MapVirtualKeyExW(0x2e,MAPVK_VSC_TO_VK_EX,layout)=='C');
        assert(MapVirtualKeyExW(0x2f,MAPVK_VSC_TO_VK_EX,layout)=='V');
        assert(character(layout,53,0,1)=='.' && character(layout,53,1,1)==',');
        assert(character(layout,7,1,0)=='?' && character(layout,5,1,0)==';');
        SetWindowTextW(h,L"молоко");
        int end = GetWindowTextLengthW(h);
        SendMessageW(h,EM_SETSEL,end,end);
        for (int n=0;n<2;n++) {
            WCHAR acute = character(layout,43,0,n);
            assert(acute==0x301);
            SendMessageW(h, WM_CHAR, acute, 1);
        }
        WCHAR text[32];
        GetWindowTextW(h,text,ARRAYSIZE(text));
        printf("After insertion: length=%d last two U+%04X U+%04X\n",GetWindowTextLengthW(h),text[6],text[7]); fflush(stdout);
        assert(!wcscmp(text,L"молоко\x0301\x0301"));
        SendMessageW(h,WM_CHAR,VK_BACK,1);
        printf("Edit length after Backspace: %d\n", GetWindowTextLengthW(h));
        assert(GetWindowTextLengthW(h)<8);
        ActivateKeyboardLayout(old,0);
        UnloadKeyboardLayout(layout);
    }
    DestroyWindow(h);
    puts("Windows layout APIs and EDIT passed");
}
