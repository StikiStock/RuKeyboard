// Exercise the same selection reader as both learning shortcuts. Only run
// against the disposable local fixture in the Windows CI session.
#include "../src/selection.h"
#include <stdio.h>
#include <objbase.h>

static int check(LPCWSTR title, LPCWSTR expected, int limit) {
    DWORD start = GetTickCount();
    while (GetTickCount() - start < 15000) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(100);
        Selection s = {0};
        selection_snapshot(&s);
        WCHAR name[256] = {0}, cls[64] = {0};
        GetWindowTextW(s.foreground, name, ARRAYSIZE(name));
        GetClassNameW(s.foreground, cls, ARRAYSIZE(cls));
        if (!wcsstr(name, title) || wcscmp(cls, L"MozillaWindowClass") || !s.focus)
            continue;
        RECT rect;
        GetWindowRect(s.foreground, &rect);
        s.cursor = (POINT){(rect.left+rect.right)/2, (rect.top+rect.bottom)/2};
        if (!expected) {
            Sleep(2000);
            if (!selection_current(&s) || GetAncestor(WindowFromPoint(s.cursor), GA_ROOT) != s.foreground ||
                !SetCursorPos(s.cursor.x, s.cursor.y)) return 1;
            INPUT click[2] = {0};
            click[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
            click[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
            wprintf(L"Firefox clicking fixture\n");
            return SendInput(2, click, sizeof(INPUT)) != 2;
        }
        Sleep(350);
        DWORD sequence = GetClipboardSequenceNumber();
        LPCWSTR error = selection_read(&s, limit);
        if (error) {
            wprintf(L"%ls failed: %ls\n", title, error);
            return 1;
        }
        if (wcscmp(s.text, expected) || sequence != GetClipboardSequenceNumber()) {
            wprintf(L"%ls returned unexpected text or changed the clipboard.\n", title);
            return 1;
        }
        wprintf(L"%ls passed\n", title);
        return 0;
    }
    wprintf(L"%ls never became foreground.\n", title);
    return 1;
}
int main(void) {
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return 1;
    selection_watch(TRUE);
    int bad = check(L"RuKeyboard ready fixture", NULL, 0);
    if (!bad) bad = check(L"RuKeyboard page fixture", L"друзьями", 127);
    else return 1;
    bad |= check(L"RuKeyboard repeat fixture", L"друзьями", 127);
    bad |= check(L"RuKeyboard input fixture", L"Я гуляю с друзьями.", TEXT_LIMIT);
    selection_watch(FALSE);
    CoUninitialize();
    return bad;
}
