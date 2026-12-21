// Exercise the actual resource dialog, language paths and upgrade behavior.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include "../src/features.c"

const Palette *palette(void) { static Palette p; return &p; }
UINT window_dpi(HWND window) { return 96; }
void shape(HWND window) {}
static INT_PTR CALLBACK dialog(HWND h, UINT m, WPARAM w, LPARAM l) { return FALSE; }

int main(void) {
    WCHAR ini[MAX_PATH], exe[MAX_PATH], tmp[MAX_PATH], path[MAX_PATH];
    assert(GetTempPathW(MAX_PATH, tmp) && GetTempFileNameW(tmp, L"rkp", 0, ini));
    assert(GetModuleFileNameW(NULL, exe, MAX_PATH));
    INITCOMMONCONTROLSEX init = {sizeof(init), ICC_WIN95_CLASSES};
    assert(InitCommonControlsEx(&init));
    HWND h = CreateDialogW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(101), NULL, dialog);
    assert(h);
    features_init(h, ini, exe);
    features_dialog(h, FALSE);
    assert(selected(h, 337) == TINY_FEMALE && selected(h, 313) == LANG_EN);
    assert(neural.context && neural.fallback && !editing.enabled);
    SetDlgItemTextW(h, 302, L"C:\\custom.dict");
    SendDlgItemMessageW(h, 313, CB_SETCURSEL, LANG_FA, 0);
    features_command(h, 313);
    GetDlgItemTextW(h, 302, path, MAX_PATH);
    assert(!wcscmp(path, faPath) && wcsstr(path, L"RuKeyboard.fa.dict"));
    CheckDlgButton(h, 314, FALSE);
    SendDlgItemMessageW(h, 337, CB_SETCURSEL, TINY_MALE, 0);
    assert(read_dialog(h) && features_stage(ini));
    features_init(h, ini, exe);
    assert(!wcscmp(active.file,L"C:\\custom.dict") && !wcscmp(active.fa,faPath));
    assert(!active.display.fallback && active.display.language == LANG_FA);
    assert(active.speech.backend == TINY_MALE);
    WritePrivateProfileStringW(L"Speech",L"Backend",NULL,ini);
    WritePrivateProfileStringW(L"Speech",L"Voice",L"Legacy",ini);
    features_init(h, ini, exe);
    assert(active.speech.backend == WINDOWS_SAPI);
    features_dialog(h, TRUE);
    assert(read_dialog(h) && draft.speech.backend == TINY_FEMALE && draft.display.language == LANG_EN);
    features_shutdown();
    DestroyWindow(h);
    DeleteFileW(ini);
    puts("Default engine, explicit SAPI migration, reset, FA selection and pack paths passed.");
}
