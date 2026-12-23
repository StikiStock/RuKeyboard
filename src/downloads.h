// The bundled helper receives two integers. No user text, paths or URLs
// are interpolated into its command line.
static HANDLE packProcess;
static WCHAR packProgress[MAX_PATH], packCancel[MAX_PATH];
static BOOL has_pack(int index) {
    if (index==2) return tiny_available();
    WCHAR path[MAX_PATH];
    wcscpy(path,exe);
    wcscpy(wcsrchr(path,L'\\')+1,index ? L"RuKeyboard.fa.dict" : L"RuKeyboard.dict");
    return !(GetFileAttributesW(path)&FILE_ATTRIBUTE_DIRECTORY);
}
static int pack_index(HWND h) { return (int)SendDlgItemMessageW(h,701,CB_GETCURSEL,0,0); }
static void pack_controls(HWND h) {
    int index=pack_index(h);
    BOOL found=has_pack(index);
    SetDlgItemTextW(h,702,index==2 ? (found? L"Installed   ·   Tiny-Voca female and male voices":L"Missing   ·   Both Russian voices and their local runtime") :
        index==1 ? (found?L"Installed   ·   RuKeyboard.fa.dict":L"Missing   ·   Persian and English meanings, grammar and examples"):
                   (found?L"Installed   ·   RuKeyboard.dict":L"Missing   ·   Russian words, English meanings and grammar"));
    SetDlgItemTextW(h,IDOK,index==2?L"Repair":found?L"Reinstall":L"Install");
    SetDlgItemTextW(h,IDCANCEL,packProcess?L"Cancel":L"Close");
    EnableWindow(GetDlgItem(h,701),!packProcess);
    EnableWindow(GetDlgItem(h,IDOK),!packProcess);
    EnableWindow(GetDlgItem(h,706),!packProcess && found);
    SendDlgItemMessageW(h,703,PBM_SETPOS,0,0);
}
static BOOL start_pack(int index,BOOL check) {
    HRSRC res=FindResourceW(instance,MAKEINTRESOURCEW(108),RT_RCDATA);
    DWORD bytes=res?SizeofResource(instance,res):0;
    if (!bytes || bytes>30000) return FALSE;
    const char *source=LockResource(LoadResource(instance,res));
    WCHAR *cmd=calloc(bytes+256,sizeof(WCHAR));
    if (!source || !cmd) { free(cmd); return FALSE; }
    int n=wsprintfW(cmd,L"powershell.exe -NoProfile -NonInteractive -Command \"$pack=%d; $checkOnly=%d;\n",index,!!check);
    int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,source,bytes,cmd+n,bytes);
    if (!len || wcschr(cmd+n,L'"')) { free(cmd); return FALSE; }
    cmd[n+len]=L'"';
    WCHAR host[MAX_PATH]={0},dir[MAX_PATH];
    if (GetSystemDirectoryW(host,MAX_PATH)>=MAX_PATH-48 || !*host) { free(cmd); return FALSE; }
    wcscat(host,L"\\WindowsPowerShell\\v1.0\\powershell.exe");
    wcscpy(dir,exe); wcsrchr(dir,L'\\')[1]=0;
    if (wcslen(dir)>MAX_PATH-40) { free(cmd); return FALSE; }
    STARTUPINFOW si={.cb=sizeof(si)};
    PROCESS_INFORMATION pi;
    BOOL ok=CreateProcessW(host,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,dir,&si,&pi);
    free(cmd);
    if (!ok) return FALSE;
    CloseHandle(pi.hThread);
    packProcess=pi.hProcess;
    wsprintfW(packProgress,L"%srkpack-%lu.progress",dir,pi.dwProcessId);
    wsprintfW(packCancel,L"%s.cancel",packProgress);
    return TRUE;
}
static INT_PTR CALLBACK downloads_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        choices(h,701,L"Russian → English");
        choices(h,701,L"Russian → فارسی   +   English");
        choices(h,701,L"Repair bundled voices   ·   Tiny-Voca");
        SendDlgItemMessageW(h,701,CB_SETCURSEL,lp,0);
        pack_controls(h);
        SetDlgItemTextW(h,704,L"Choose a dictionary and select Install. Use Repair only if speech files are missing.");
        return TRUE;
    }
    if (msg==WM_TIMER && packProcess) {
        if (WaitForSingleObject(packProcess,0)==WAIT_TIMEOUT) {
            char buf[6]={0}; DWORD got;
            HANDLE f=CreateFileW(packProgress,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
            if (f!=INVALID_HANDLE_VALUE) {
                if (ReadFile(f,buf,5,&got,NULL) && got) {
                    int n=atoi(buf);
                    SendDlgItemMessageW(h,703,PBM_SETPOS,n,0);
                    if (n>=92) SetDlgItemTextW(h,704,n>=95?L"Installing verified files…":L"Verifying SHA-256…");
                }
                CloseHandle(f);
            }
            return TRUE;
        }
        KillTimer(h,1);
        DWORD code=1;
        GetExitCodeProcess(packProcess,&code);
        CloseHandle(packProcess); packProcess=NULL;
        DeleteFileW(packProgress); DeleteFileW(packCancel);
        pack_controls(h);
        LPCWSTR result[]={L"Installed. Select the pack in Settings if you use a custom path.",
            L"Could not run the installer. Check Windows PowerShell and folder permissions.",
            L"Download unavailable. Check your connection to GitHub and try again.",
            L"Installation failed. Close other copies, stop speech and check folder permissions.",
            L"Cancelled. No changes were installed.",L"The recorded version matches this app.",
            L"Different or unknown version. You can keep it or install the version for this app.",
            L"Checksum mismatch. The download was discarded."};
        SetDlgItemTextW(h,704,result[code<ARRAYSIZE(result)?code:1]);
        if (!code || code==5) SendDlgItemMessageW(h,703,PBM_SETPOS,100,0);
        return TRUE;
    }
    if (msg!=WM_CLOSE && msg!=WM_COMMAND) return FALSE;
    int id=msg==WM_CLOSE?IDCANCEL:LOWORD(wp);
    if (id==IDCANCEL) {
        if (!packProcess) EndDialog(h,0);
        else {
            HANDLE f=CreateFileW(packCancel,GENERIC_WRITE,0,NULL,CREATE_NEW,0,NULL);
            if (f!=INVALID_HANDLE_VALUE) CloseHandle(f);
            SetDlgItemTextW(h,704,L"Waiting for the current operation to finish safely…");
        }
    } else if (!packProcess && id==701 && HIWORD(wp)==CBN_SELCHANGE) {
        pack_controls(h); SetDlgItemTextW(h,704,L"");
    } else if (!packProcess && (id==IDOK || id==706)) {
        int i=pack_index(h);
        if (i<0 || i>2) return TRUE;
        if (id==IDOK && has_pack(i) && MessageBoxW(h,L"Replace this local pack with the verified version for this app?",
            TITLE,MB_YESNO|MB_DEFBUTTON2)!=IDYES) return TRUE;
        if (!start_pack(i,id==706)) SetDlgItemTextW(h,704,L"Cannot start Windows PowerShell. Check the app folder and permissions.");
        else {
            pack_controls(h);
            SetDlgItemTextW(h,704,id==706?L"Checking the local version…":L"Downloading from GitHub…");
            SetTimer(h,1,160,NULL);
        }
    } else return FALSE;
    return TRUE;
}
static void downloads(HWND owner,int index) {
    if (!packProcess) DialogBoxParamW(instance,MAKEINTRESOURCEW(107),owner,downloads_proc,index);
}
