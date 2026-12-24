// The engine choice is a draft until the existing INI transaction commits.
// Machine maintenance is explicit and independent of Save/Cancel.
static BOOL nativeEngine, highlight = TRUE;
static int nativePreset;
static void configureEngine(BOOL changed);
static void maintainInput(HWND h,BOOL remove);
static int draftPreset(HWND h) {
    return SendDlgItemMessageW(h,244,CB_GETCURSEL,0,0)==PHONETIC ? PHONETIC : STANDARD;
}
static void updateSessionStatus(HWND h) {
    enum SetupState state=setupState();
    int index=draftPreset(h);
    BOOL loaded=state==READY && loadedProfile(index,NULL,NULL);
    LPCWSTR status[]={L"Not installed",L"Installed  ·  Not loaded",L"Repair needed",L"Update available",
                      L"Newer version installed",L"Conflicting installation",L"Unavailable on this PC"};
    SetDlgItemTextW(h,245,loaded ? L"Installed  ·  Loaded in Windows" : status[state]);
    SetDlgItemTextW(h,246,state==ABSENT ? L"Install…" : state==OLDER ? L"Update…" : L"Repair…");
    EnableWindow(GetDlgItem(h,246),state<NEWER);
    EnableWindow(GetDlgItem(h,247),state==READY || state==DAMAGED);
    EnableWindow(GetDlgItem(h,252),state==READY);
    SetDlgItemTextW(h,252,loaded ? L"Use now" : L"Load now");
    SetDlgItemTextW(h,250,state!=READY ?
        L"Setup changes Windows separately. Cancel keeps those changes." :
        loaded ? L"Try Win+Space. Use now selects this keyboard in Windows." :
        L"Missing from Win+Space? Load now for this session.");
}
static void useSessionLayout(HWND h) {
    if (setupState()!=READY) { updateSessionStatus(h); return; }
    int index=draftPreset(h);
    DWORD code;
    enum SessionResult result=loadForSession(h,index,&code);
    configureEngine(FALSE);
    updateSessionStatus(h);
    if (result==SESSION_OK) {
        SetDlgItemTextW(h,250,index==PHONETIC ?
            L"Phonetic verified here. Save, then try Win+Space in Notepad." :
            L"Standard verified here. Save, then try Win+Space in Notepad.");
        return;
    }
    LPCWSTR reason[]={L"",L"Click the Settings window first.",L"Windows could not load the layout.",
        L"Windows returned a different layout.",L"The layout is absent from the session list.",
        L"The layout failed its letter check.",L"Windows did not select this layout."};
    WCHAR text[380],detail[64]=L"";
    if (code && (result==SESSION_FAILED || result==SESSION_INACTIVE))
        wsprintfW(detail,L" Windows error %lu.",code);
    wsprintfW(text,L"%s%s\nRuBind %s (%s), check %d.\nKeep your other keyboards. Check Language settings, then sign out and back in if needed.",
        reason[result],detail,index==PHONETIC ? L"Phonetic" : L"Standard",
        profiles[index].key,result);
    warn(h,text);
}
static void selectInputPage(HWND h, BOOL visible) {
    BOOL native = SendDlgItemMessageW(h,243,CB_GETCURSEL,0,0)==1;
    int portableOnly[]={212,238,239,242};
    int nativeOnly[]={244,245,246,247,248,250,252};
    for (int i=0;i<ARRAYSIZE(portableOnly);i++)
        ShowWindow(GetDlgItem(h,portableOnly[i]),visible && !native ? SW_SHOWNA : SW_HIDE);
    for (int i=0;i<ARRAYSIZE(nativeOnly);i++)
        ShowWindow(GetDlgItem(h,nativeOnly[i]),visible && native ? SW_SHOWNA : SW_HIDE);
    if (!visible) return;
    SetDlgItemTextW(h,213,native ? L"Shortcut layout" : L"Layout");
    SetDlgItemTextW(h,225,native ? L"Request a Windows layout switch" : L"Toggle Portable input");
    if (native) updateSessionStatus(h);
}
static void initInputSettings(HWND h) {
    choices(h,243,L"Portable input  ·  No installation");
    choices(h,243,L"Native Windows input  ·  Recommended");
    choices(h,244,L"Standard (ЙЦУКЕН)");
    choices(h,244,L"Phonetic (QWERTY)");
    SendDlgItemMessageW(h,243,CB_SETCURSEL,nativeEngine,0);
    SendDlgItemMessageW(h,244,CB_SETCURSEL,nativePreset,0);
    CheckDlgButton(h,249,highlight);
}
static BOOL nativeChoice(HWND h) {
    return SendDlgItemMessageW(h,243,CB_GETCURSEL,0,0)==1;
}
static void commitInput(HWND h) {
    BOOL changed=nativeEngine!=nativeChoice(h);
    nativeEngine=nativeChoice(h);
    nativePreset=SendDlgItemMessageW(h,244,CB_GETCURSEL,0,0)==PHONETIC;
    highlight=IsDlgButtonChecked(h,249)==BST_CHECKED;
    configureEngine(changed);
}
static void loadInput(void) {
    // All v2 profiles stay portable. Never infer consent from installed DLLs.
    nativeEngine=readInt(L"InputEngine",0)==1;
    nativePreset=readInt(L"NativePreset",mapping.selected==PHONETIC)==PHONETIC;
    highlight=readInt(L"Highlight",1)!=0;
}
