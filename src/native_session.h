// A registered KLID is not necessarily loaded for this interactive session.
// The only caller is the explicit Load now action in the focused settings UI.
// Leave account language lists, substitutes and built-in keyboards untouched.
enum SessionResult { SESSION_OK, SESSION_FOCUS, SESSION_FAILED, SESSION_WRONG,
                     SESSION_UNLISTED, SESSION_TRANSLATION, SESSION_INACTIVE };

static BOOL matchesLetters(HKL layout, int index) {
    BYTE keys[256]={0};
    WCHAR text[8];
    // Two distinguishing US positions from the actual preset, with no change
    // to the user's dead-key state (ToUnicodeEx bit 2, Windows 10 1607+).
    const int row[]={0,2}, col[]={2,3};
    for (int i=0;i<2;i++) {
        UINT sc=scans[row[i]][col[i]];
        UINT vk=MapVirtualKeyExW(sc,MAPVK_VSC_TO_VK_EX,layout);
        if (!vk || ToUnicodeEx(vk,sc,keys,text,ARRAYSIZE(text),4,layout)!=1 ||
            text[0]!=presets[index].letters[rowStart[row[i]]+col[i]]) return FALSE;
    }
    return TRUE;
}

static enum SessionResult loadForSession(HWND owner, int index, DWORD *error) {
    *error=0;
    if (GetForegroundWindow()!=owner || !GetFocus() ||
        GetAncestor(GetFocus(),GA_ROOT)!=owner) return SESSION_FOCUS;
    HKL before=GetKeyboardLayout(0), target=NULL;
    if (!loadedProfile(index,NULL,&target)) {
        // No KLF_REPLACELANG, KLF_REORDER or KLF_SUBSTITUTE_OK. A different
        // Russian keyboard must never masquerade as the requested one.
        SetLastError(0);
        target=LoadKeyboardLayoutW(profiles[index].key,KLF_ACTIVATE);
        *error=GetLastError();
        if (!target) return SESSION_FAILED;
    }
    enum SessionResult result=SESSION_OK;
    if (profileIndex(target)!=index) result=SESSION_WRONG;
    else if (!loadedProfile(index,target,NULL)) result=SESSION_UNLISTED;
    else if (!matchesLetters(target,index)) result=SESSION_TRANSLATION;
    else if (GetKeyboardLayout(0)!=target) {
        SetLastError(0);
        ActivateKeyboardLayout(target,0);
        *error=GetLastError();
        if (GetKeyboardLayout(0)!=target) result=SESSION_INACTIVE;
    }
    if (result!=SESSION_OK && before && GetKeyboardLayout(0)!=before &&
        GetForegroundWindow()==owner) ActivateKeyboardLayout(before,0);
    return result;
}
