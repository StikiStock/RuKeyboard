// Included by popup.c. Only the UI thread touches this notebook.
// Keep the exact reading, including its examples, even if a pack is removed.
typedef struct {
    Analysis entry;
    BOOL saved, recent;
} StudyWord;
enum { RECENTS = 100, SAVED = 1000 };
static StudyWord *words;
static int wordCount;
static BOOL remember, damagedWords, reviewing;
static WCHAR notebook[MAX_PATH], wordProfile[MAX_PATH];
static HWND shelf, wordOwner;
static int wordCapacity;
static BOOL reserve_words(int needed) {
    if (needed<=wordCapacity) return TRUE;
    int count=max(needed, min(RECENTS+SAVED+1,max(16,wordCapacity*2)));
    StudyWord *next=realloc(words,count*sizeof(*words));
    if (!next) return FALSE;
    ZeroMemory(next+wordCapacity,(count-wordCapacity)*sizeof(*words));
    words=next;
    wordCapacity=count;
    return TRUE;
}

static int word_index(const Analysis *a) {
    for (int i = 0; i < wordCount; ++i) {
        const Analysis *b = &words[i].entry;
        if (!wcscmp(a->field[FORM], b->field[FORM]) && !wcscmp(a->field[LEMMA], b->field[LEMMA]) &&
            !wcscmp(a->field[GRAMMAR], b->field[GRAMMAR]) && !wcscmp(a->field[GLOSS], b->field[GLOSS]))
            return i;
    }
    return -1;
}
static BOOL starred(const Analysis *a) {
    int i = word_index(a);
    return i >= 0 && words[i].saved;
}
static BOOL transfer_words(HANDLE f, void *p, DWORD bytes, BOOL save) {
    DWORD n;
    return (save ? WriteFile(f,p,bytes,&n,NULL) : ReadFile(f,p,bytes,&n,NULL)) && n == bytes;
}
static BOOL word_file(HANDLE f, BOOL save) {
    DWORD header[] = {0x31574b52, (DWORD)wordCount};
    if (!transfer_words(f,header,sizeof(header),save) || header[0]!=0x31574b52 ||
        header[1] > RECENTS + SAVED) return FALSE;
    if (!reserve_words(header[1])) return FALSE;
    int fav = 0, hist = 0;
    for (DWORD i=0; i<header[1]; i++) {
        StudyWord *w = words+i;
        BYTE flags = w->saved + 2*w->recent;
        if (!transfer_words(f,&flags,1,save) || !flags || flags>3) return FALSE;
        w->saved = flags & 1;
        w->recent = !!(flags & 2);
        fav += w->saved;
        hist += w->recent;
        if (fav>SAVED || hist>RECENTS) return FALSE;
        for (int j=0; j<FIELDS; j++) {
            WCHAR *s = w->entry.field[j];
            WORD n = save ? (WORD)wcslen(s) : 0;
            if (!transfer_words(f,&n,2,save) || n>=512 || !transfer_words(f,s,n*2,save)) return FALSE;
            s[n]=0;
            if (wcslen(s)!=n) return FALSE;
        }
        if (!*w->entry.field[FORM]) return FALSE;
    }
    if (!save) wordCount = header[1];
    return TRUE;
}
void words_init(HWND owner,LPCWSTR path) {
    wordOwner=owner;
    free(words);
    words = NULL;
    wordCapacity = 0;
    wordCount = 0;
    lstrcpynW(wordProfile,path,MAX_PATH);
    remember = GetPrivateProfileIntW(L"Dictionary",L"Remember",0,path) == 1;
    damagedWords = FAILED(StringCchPrintfW(notebook,MAX_PATH-5,L"%s.words",path));
    if (damagedWords) return;
    HANDLE f = CreateFileW(notebook,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (f == INVALID_HANDLE_VALUE) {
        damagedWords = GetLastError()!=ERROR_FILE_NOT_FOUND;
        return;
    }
    damagedWords = !word_file(f,FALSE);
    CloseHandle(f);
}
static BOOL store_words(void) {
    if (damagedWords) return FALSE;
    WCHAR tmp[MAX_PATH],dir[MAX_PATH];
    wcscpy(dir,notebook);
    WCHAR *leaf=wcsrchr(dir,L'\\');
    if (!leaf) return FALSE;
    leaf[1]=0;
    if (!GetTempFileNameW(dir,L"rkw",0,tmp)) return FALSE;
    HANDLE f = CreateFileW(tmp,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f == INVALID_HANDLE_VALUE) { DeleteFileW(tmp); return FALSE; }
    BOOL ok = word_file(f,TRUE) && FlushFileBuffers(f);
    CloseHandle(f);
    if (ok && MoveFileExW(tmp,notebook,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return TRUE;
    DeleteFileW(tmp);
    return FALSE;
}
static void save_words(void) {
    if (!store_words()) {
        WCHAR path[MAX_PATH];
        lstrcpynW(path,wordProfile,MAX_PATH);
        words_init(wordOwner,path);
        popup_message(L"Could not save vocabulary. Check permissions and the .words file.");
    }
    for (Card *p=lookups; p; p=p->next) InvalidateRect(p->h,NULL,FALSE);
    if (shelf) SendMessageW(shelf,WM_APP+30,0,0);
}
static void trim_words(BOOL clear) {
    int recent=0, out=0;
    for (int i=0; i<wordCount; i++) {
        if (clear || (words[i].recent && ++recent>RECENTS)) words[i].recent=FALSE;
        if (words[i].recent || words[i].saved) {
            if (i!=out) words[out]=words[i];
            ++out;
        }
    }
    if (out<wordCount) SecureZeroMemory(words+out,(wordCount-out)*sizeof(*words));
    wordCount=out;
}
static void note_word(const Analysis *a, BOOL star) {
    if (!star && (!remember || reviewing)) return;
    if (damagedWords) {
        if (star) popup_message(L"Cannot open the local vocabulary file.");
        return;
    }
    int i=word_index(a);
    if (star && (i<0 || !words[i].saved)) {
        int n=0;
        for (int j=0;j<wordCount;j++) n+=words[j].saved;
        if (n>=SAVED) { popup_message(L"Unstar a word before saving more than 1,000 readings."); return; }
    }
    StudyWord item={.entry=*a};
    if (i>=0) {
        item=words[i];
        if (*a->field[FA_GLOSS] || !*item.entry.field[FA_GLOSS]) item.entry=*a;
    } else {
        if (!reserve_words(wordCount+1)) {
            popup_message(L"Not enough memory to save this reading.");
            return;
        }
        i=wordCount++;
    }
    if (star) item.saved=!item.saved;
    else item.recent=TRUE;
    if (!star) {
        memmove(words+1,words,i*sizeof(*words));
        i=0;
    }
    words[i]=item;
    trim_words(FALSE);
    save_words();
}
static int selection_index(HWND h) {
    LRESULT n=SendDlgItemMessageW(h,602,LB_GETCURSEL,0,0);
    if (n==LB_ERR) return -1;
    int i=(int)SendDlgItemMessageW(h,602,LB_GETITEMDATA,n,0);
    return i>=0 && i<wordCount ? i : -1;
}
static BOOL contains_term(const Analysis *a, LPCWSTR query) {
    if (!*query) return TRUE;
    for (int j=0;j<FIELDS;j++) {
        WCHAR key[512];
        wcscpy(key,a->field[j]);
        unstress(key);
        CharLowerBuffW(key,lstrlenW(key));
        if (wcsstr(key,query)) return TRUE;
    }
    return FALSE;
}
static void refresh_list(HWND h) {
    WCHAR query[128], label[1100];
    GetDlgItemTextW(h,601,query,128);
    CharLowerBuffW(query,lstrlenW(query));
    unstress(query);
    BOOL stars=IsDlgButtonChecked(h,600);
    SendDlgItemMessageW(h,602,LB_RESETCONTENT,0,0);
    int total=0;
    for (int i=0; i<wordCount; i++) {
        StudyWord *w=words+i;
        if (!(stars ? w->saved : w->recent)) continue;
        WCHAR (*f)[512]=w->entry.field;
        if (!contains_term(&w->entry,query)) continue;
        Display *display=(Display*)GetWindowLongPtrW(h,DWLP_USER);
        LPCWSTR meaning=display->language==LANG_EN ? f[GLOSS] : f[FA_GLOSS];
        if (!*meaning && (display->language==LANG_BOTH || display->fallback)) meaning=f[GLOSS];
        StringCchPrintfW(label,1100,L"%s%s    %s",w->saved?L"★  ":L"",f[FORM],
                          meaning);
        int row=(int)SendDlgItemMessageW(h,602,LB_ADDSTRING,0,(LPARAM)label);
        if (row>=0) { SendDlgItemMessageW(h,602,LB_SETITEMDATA,row,i); ++total; }
    }
    if (total) SendDlgItemMessageW(h,602,LB_SETCURSEL,0,0);
    EnableWindow(GetDlgItem(h,IDOK),total!=0);
    EnableWindow(GetDlgItem(h,605),total!=0);
    SetDlgItemTextW(h,606,damagedWords ? L"Cannot read the vocabulary file." : total ?
        L"Double-click a reading to review it." : stars ? L"Click ☆ on any RuHover card to save a reading." :
        L"No matches. History records direct lookups when enabled.");
}
static INT_PTR CALLBACK word_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrW(h,DWLP_USER,lp);
        shelf=h;
        CheckDlgButton(h,603,remember);
        CheckDlgButton(h,600,!remember);
        SendDlgItemMessageW(h,601,EM_SETLIMITTEXT,127,0);
        refresh_list(h);
        return TRUE;
    }
    if (msg==WM_DESTROY) shelf=NULL;
    if (msg==WM_APP+30) { refresh_list(h); return TRUE; }
    if (msg!=WM_COMMAND) return FALSE;
    int id=LOWORD(wp), i=selection_index(h);
    if (id==IDCANCEL) EndDialog(h,0);
    else if (id==600 || (id==601 && HIWORD(wp)==EN_CHANGE)) refresh_list(h);
    else if (id==603) {
        BOOL on=IsDlgButtonChecked(h,603);
        if (WritePrivateProfileStringW(L"Dictionary",L"Remember",on?L"1":L"0",wordProfile)) remember=on;
        else { CheckDlgButton(h,603,remember); popup_message(L"Cannot save history preference."); }
        if (remember) CheckDlgButton(h,600,FALSE);
        refresh_list(h);
    } else if (id==604 && !damagedWords && MessageBoxW(h,L"Clear recent lookups? Starred words will stay saved.",
                 L"RuHover",MB_YESNO|MB_DEFBUTTON2)==IDYES) { trim_words(TRUE); save_words(); }
    else if (i>=0 && id==605) note_word(&words[i].entry,TRUE);
    else if (i>=0 && (id==IDOK || (id==602 && HIWORD(wp)==LBN_DBLCLK))) {
        Results *r=calloc(1,sizeof(*r));
        if (!r) return TRUE;
        r->count=1; r->entries[0]=words[i].entry;
        Display d=*(Display*)GetWindowLongPtrW(h,DWLP_USER);
        d.pinned=d.stress=d.grammar=d.examples=d.transcription=TRUE;

        POINT pt; GetCursorPos(&pt);
        reviewing=TRUE;
        popup_result(r,r->entries[0].field[FORM],pt,pt.y,d);
        reviewing=FALSE;
    } else return FALSE;
    return TRUE;
}
void words_open(HWND owner,Display d) {
    if (shelf) { SetForegroundWindow(shelf); return; }
    DialogBoxParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(106),owner,word_proc,(LPARAM)&d);
}
