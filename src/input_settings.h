// The engine choice is a draft until the existing INI transaction commits.
// Machine maintenance is explicit and independent of Save/Cancel.
static BOOL nativeEngine, highlight = TRUE;
static int nativePreset;
static void configureEngine(BOOL changed);
static void maintainInput(HWND h,BOOL remove);
static void selectInputPage(HWND h, BOOL visible) {
    BOOL native = SendDlgItemMessageW(h,243,CB_GETCURSEL,0,0)==1;
    int portableOnly[]={212,238,239,242};
    int nativeOnly[]={244,245,246,247,248,250};
    for (int i=0;i<ARRAYSIZE(portableOnly);i++)
        ShowWindow(GetDlgItem(h,portableOnly[i]),visible && !native ? SW_SHOWNA : SW_HIDE);
    for (int i=0;i<ARRAYSIZE(nativeOnly);i++)
        ShowWindow(GetDlgItem(h,nativeOnly[i]),visible && native ? SW_SHOWNA : SW_HIDE);
    if (!visible) return;
    SetDlgItemTextW(h,213,native ? L"Shortcut layout" : L"Layout");
    SetDlgItemTextW(h,225,native ? L"Request a Windows layout switch" : L"Toggle Portable input");
    if (!native) return;
    enum SetupState state=setupState();
    LPCWSTR status[]={L"Not installed",L"Installed  ·  1.0",L"Repair needed",L"Update available",
                      L"Newer version installed",L"Conflicting installation",L"Unavailable in this build or on this PC"};
    SetDlgItemTextW(h,245,status[state]);
    SetDlgItemTextW(h,246,state==ABSENT ? L"Install…" : state==OLDER ? L"Update…" : L"Repair…");
    EnableWindow(GetDlgItem(h,246),state<NEWER);
    EnableWindow(GetDlgItem(h,247),state==READY || state==DAMAGED);
    SetDlgItemTextW(h,250,state==READY ?
        L"Add a keyboard in Language settings. Win+Space works after exit." :
        L"Setup changes Windows separately. Cancel keeps those changes.");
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
