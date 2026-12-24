// Reuse the normal preferences transaction so validation and rollback agree.
static int welcomeStep;
static int pick(HWND h,int id) {
    return (int)SendDlgItemMessageW(h,id,CB_GETCURSEL,0,0);
}
static void welcome_banner(DRAWITEMSTRUCT *item) {
    LPCWSTR title[]={L"Choose your dictionary",L"Hear Russian aloud",L"Make it yours"};
    LPCWSTR steps[]={L"01    DICTIONARY",L"02    SPEECH",L"03    SHORTCUTS"};
    const Palette *p=palette();
    HDC dc=item->hDC;
    int saved=SaveDC(dc);
    RECT r=item->rcItem;
    int w=r.right, y=r.bottom;
    SetDCBrushColor(dc,p->base);
    FillRect(dc,&r,GetStockObject(DC_BRUSH));
    SetBkMode(dc,TRANSPARENT);
    for (int j=0;j<2;j++) {
        HFONT font=CreateFontW(-y*(j?29:15)/100,0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,
                               CLEARTYPE_QUALITY,0,L"Segoe UI");
        HFONT old=SelectObject(dc,font);
        SetTextColor(dc,j?p->ink:p->accent);
        RECT pos={w/20,j?y*37/100:y/7,w-5,y};
        DrawTextW(dc,j?title[welcomeStep]:steps[welcomeStep],-1,&pos,DT_SINGLELINE|DT_NOPREFIX);
        SelectObject(dc,old);
        DeleteObject(font);
    }
    for (int j=0;j<3;j++) {
        RECT line={j*w/3,y-4,(j+1)*w/3-2,y};
        SetDCBrushColor(dc,j<=welcomeStep?p->accent:p->line);
        FillRect(dc,&line,GetStockObject(DC_BRUSH));
    }
    RestoreDC(dc,saved);
}
static void welcome_page(HWND h,int step) {
    welcomeStep=step;
    InvalidateRect(GetDlgItem(h,800),NULL,FALSE);
    int control[]={802,803,804,805,806,807,810,811,812,203,211,808,813};
    BOOL visible[]={!step,step==1,step==1,step!=2,step!=2,!step,step==2,step==2,
                    step==2,step==2,step==2,step>0,step==2};
    for (int i=0;i<ARRAYSIZE(control);i++)
        ShowWindow(GetDlgItem(h,control[i]),visible[i]?SW_SHOWNA:SW_HIDE);
    SetDlgItemTextW(h,IDOK,step==2?L"Finish":L"Next");
    BOOL override=!IsWindowEnabled(GetDlgItem(dialog,337));
    EnableWindow(GetDlgItem(h,803),!override);
    EnableWindow(GetDlgItem(h,804),!override);
    LPCWSTR subtitle[]={L"Select a Russian word to see meanings, stress and examples in RuHover.",
        L"Preview the voice for RuSpeak and dictionary examples. Try listening to «Привет! Я изучаю русский язык.»",
        L"Portable works immediately. Native adds Windows layouts after approval. You can review setup without installing anything."};
    SetDlgItemTextW(h,801,subtitle[step]);
    if (step==0) {
        int i=pick(h,802)!=0;
        BOOL available=has_pack(i) || (!i && has_pack(1));
        WCHAR path[MAX_PATH];
        GetDlgItemTextW(dialog,302,path,MAX_PATH);
        if (pick(dialog,313)==pick(h,802) && !(GetFileAttributesW(path)&FILE_ATTRIBUTE_DIRECTORY))
            available=TRUE;
        ShowWindow(GetDlgItem(h,806),available ? SW_HIDE : SW_SHOWNA);
        SetDlgItemTextW(h,805,available ? (i?L"Ready    ·    уро́к   —   درس     /     кни́га   —   کتاب":L"Ready    ·    уро́к   —   lesson     /     кни́га   —   book") :
            L"Dictionary missing. Choose Open downloads, then Install. Typing and speech work without a dictionary.");
    } else if (step==1) {
        ShowWindow(GetDlgItem(h,806),has_pack(2) || override || pick(h,803)==2 ? SW_HIDE : SW_SHOWNA);
        SetDlgItemTextW(h,805,override?L"An external program is active. Change it in Speech → Advanced." :
            pick(h,803)==2?L"Uses your installed Windows Russian voice." : has_pack(2)?
            L"Ready    ·    Runs offline. The first preview loads the model.":
            L"Voice files missing. Choose Open downloads, then Repair, or use Windows SAPI.");
    }
}
static INT_PTR CALLBACK welcome_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_DRAWITEM && wp==800) { welcome_banner((DRAWITEMSTRUCT*)lp); return TRUE; }
    if (msg==WM_INITDIALOG) {
        choices(h,802,L"Russian → English");
        choices(h,802,L"Russian → فارسی");
        choices(h,802,L"Russian → فارسی + English");
        choices(h,803,L"Tiny-Voca   ·   Female");
        choices(h,803,L"Tiny-Voca   ·   Male");
        choices(h,803,L"Windows SAPI");
        SendDlgItemMessageW(h,802,CB_SETCURSEL,pick(dialog,313),0);
        SendDlgItemMessageW(h,803,CB_SETCURSEL,pick(dialog,337),0);
        CheckDlgButton(h,807,GetPrivateProfileIntW(L"Dictionary",L"Remember",0,ini)==1);
        CheckDlgButton(h,203,IsDlgButtonChecked(dialog,203));
        CheckDlgButton(h,211,IsDlgButtonChecked(dialog,211));
        LPCWSTR actions[]={L"RuBind     ·     Switch typing",L"RuHover   ·     Look up a word",L"RuSpeak   ·     Read a selection"};
        int ids[]={234,301,321};
        for (int j=0;j<3;j++) {
            WCHAR label[220],key[110];
            WORD k=SendDlgItemMessageW(dialog,ids[j],HKM_GETHOTKEY,0,0);
            shortcutText(k?k:j==0?MODE_DEFAULT:MAKEWORD(j==1?'D':'S',HOTKEYF_ALT|HOTKEYF_CONTROL),key,FALSE);
            wsprintfW(label,L"%s     (%s)",actions[j],key);
            SetDlgItemTextW(h,810+j,label);
            CheckDlgButton(h,810+j,j?IsDlgButtonChecked(dialog,j==1?300:320):!!k);
        }
        welcome_page(h,0);
        return TRUE;
    }
    if (msg==WM_CLOSE) { EndDialog(h,0); return TRUE; }
    if (msg!=WM_COMMAND) return FALSE;
    int id=LOWORD(wp);
    if (id==IDCANCEL) EndDialog(h,0);
    else if (id==808 || (id==IDOK && welcomeStep<2)) {
        welcome_page(h,welcomeStep+(id==808?-1:1));
        SetFocus(GetDlgItem(h,IDOK));
    } else if ((id==802 || id==803) && HIWORD(wp)==CBN_SELCHANGE) welcome_page(h,welcomeStep);
    else if (id==806) {
        downloads(h,welcomeStep==1?2:pick(h,802)!=0);
        welcome_page(h,welcomeStep);
    } else if (id==804) {
        SendDlgItemMessageW(dialog,337,CB_SETCURSEL,pick(h,803),0);
        features_command(dialog,324);
    } else if (id==IDOK) {
        SendDlgItemMessageW(dialog,313,CB_SETCURSEL,pick(h,802),0);
        features_command(dialog,313);
        SendDlgItemMessageW(dialog,337,CB_SETCURSEL,pick(h,803),0);
        CheckDlgButton(dialog,300,IsDlgButtonChecked(h,811));
        CheckDlgButton(dialog,320,IsDlgButtonChecked(h,812));
        CheckDlgButton(dialog,203,IsDlgButtonChecked(h,203));
        CheckDlgButton(dialog,211,IsDlgButtonChecked(h,211));
        int ids[]={234,301,321};
        for (int j=0;j<3;j++) {
            WORD k=SendDlgItemMessageW(dialog,ids[j],HKM_GETHOTKEY,0,0);
            if (!j && !IsDlgButtonChecked(h,810)) k=0;
            else if (!k && IsDlgButtonChecked(h,810+j))
                k=j==0?MODE_DEFAULT:MAKEWORD(j==1?'D':'S',HOTKEYF_ALT|HOTKEYF_CONTROL);
            SendDlgItemMessageW(dialog,ids[j],HKM_SETHOTKEY,k,0);
        }
        SendMessageW(dialog,WM_COMMAND,IDOK,0);
        if (!dialog) {
            if (!WritePrivateProfileStringW(L"Dictionary",L"Remember",IsDlgButtonChecked(h,807)?L"1":L"0",ini))
                warn(h,L"Could not save your history preference.");
            words_init(mainWin,ini);
            EndDialog(h,IsDlgButtonChecked(h,813)?2:1);
        }
    } else return FALSE;
    return TRUE;
}
static void welcome(void) {
    if (dialog || editor) { settings(); return; }
    returnFocus=GetForegroundWindow();
    if (!CreateDialogW(instance,MAKEINTRESOURCEW(101),mainWin,preferences)) return;
    INT_PTR action=DialogBoxParamW(instance,MAKEINTRESOURCEW(109),mainWin,welcome_proc,0);
    if (dialog) finishSettings(dialog,FALSE);
    if (action==2) {
        settings();
        if (dialog) {
            SendDlgItemMessageW(dialog,243,CB_SETCURSEL,1,0);
            TabCtrl_SetCurSel(GetDlgItem(dialog,200),1);
            showTab(dialog,1);
        }
    }
}
