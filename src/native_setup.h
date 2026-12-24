// The portable process stays asInvoker. Windows Installer owns the system
// transaction. Never execute a helper or load a layout from the download folder.
#include <msi.h>
#include <bcrypt.h>
#ifdef RK_BUNDLE_NATIVE
#include "../native/out/pins.h"
#endif

#define RK_LAYOUTS L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts"
#define RK_UPGRADE L"{D225574F-5427-4F42-A65D-685C90EEB305}"
#define RK_PRODUCT L"{19BECFD9-6B46-420B-A375-D975A1D55D37}"
static const struct { LPCWSTR key, id, file, title; } profiles[] = {
    {L"A7B10419", L"07b1", L"rkstdru.dll", L"Russian (RuBind Standard)"},
    {L"A7B20419", L"07b2", L"rkphonru.dll", L"Russian (RuBind Phonetic)"}
};
enum SetupState { ABSENT, READY, DAMAGED, OLDER, NEWER, CONFLICT, UNSUPPORTED };
static BOOL installing;

static BOOL regText(HKEY key, LPCWSTR name, WCHAR *out, DWORD count) {
    DWORD bytes = count * sizeof(*out);
    return RegGetValueW(key,NULL,name,RRF_RT_REG_SZ,NULL,out,&bytes)==ERROR_SUCCESS;
}

#ifdef RK_BUNDLE_NATIVE
static BOOL pinned(HANDLE file, int index) {
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BYTE block[4096], result[32];
    BOOL ok = FALSE;
    DWORD n;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file,&size) || size.QuadPart > 1024*1024 ||
        BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,NULL,0) ||
        BCryptCreateHash(alg,&hash,NULL,0,NULL,0,0)) goto done;
    for (;;) {
        if (!ReadFile(file,block,sizeof(block),&n,NULL)) goto done;
        if (!n) break;
        if (BCryptHashData(hash,block,n,0)) goto done;
    }
    ok = !BCryptFinishHash(hash,result,sizeof(result),0) &&
         !memcmp(result,pins[index],sizeof(result));
done:
    if (hash) BCryptDestroyHash(hash);
    if (alg) BCryptCloseAlgorithmProvider(alg,0);
    return ok;
}
#endif

// Check the whole namespace, including alternate KLIDs that claim either id.
// Read only the two files in System32. Missing owned values are repairable.
static enum SetupState setupState(void) {
#ifndef RK_BUNDLE_NATIVE
    return UNSUPPORTED;
#else
    SYSTEM_INFO sys;
    GetNativeSystemInfo(&sys);
    if (sys.wProcessorArchitecture != PROCESSOR_ARCHITECTURE_AMD64) return UNSUPPORTED;
    WCHAR product[39], version[40], other[39], path[MAX_PATH], buffer[256];
    DWORD chars = ARRAYSIZE(version);
    UINT rc = MsiEnumRelatedProductsW(RK_UPGRADE,0,0,product);
    BOOL owned = rc == ERROR_SUCCESS, damaged = FALSE, old = FALSE;
    if (owned) {
        if (MsiEnumRelatedProductsW(RK_UPGRADE,0,1,other)!=ERROR_NO_MORE_ITEMS ||
            MsiGetProductInfoExW(product,NULL,MSIINSTALLCONTEXT_MACHINE,
                                 INSTALLPROPERTY_VERSIONSTRING,version,&chars)) return CONFLICT;
        if (lstrcmpiW(product,RK_PRODUCT) || lstrcmpW(version,L"1.0.1")) {
            if (lstrcmpiW(product,L"{8EE65D27-535F-4F60-960B-2D81D3986A01}") || lstrcmpW(version,L"1.0.0"))
                return NEWER;
            old = TRUE;
        }
    } else if (rc != ERROR_NO_MORE_ITEMS) return CONFLICT;
    HKEY base;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,RK_LAYOUTS,0,KEY_READ,&base)) return CONFLICT;
    BOOL found[2] = {0}, collision = FALSE;
    for (DWORD i=0;!collision;++i) {
        WCHAR key[256], id[32]={0}, dll[256]={0};
        DWORD length=ARRAYSIZE(key);
        LSTATUS status=RegEnumKeyExW(base,i,key,&length,NULL,NULL,NULL,NULL);
        if (status==ERROR_NO_MORE_ITEMS) break;
        HKEY sub;
        if (status || RegOpenKeyExW(base,key,0,KEY_QUERY_VALUE,&sub)) { collision=TRUE; break; }
        BOOL hasId=regText(sub,L"Layout Id",id,ARRAYSIZE(id));
        BOOL hasFile=regText(sub,L"Layout File",dll,ARRAYSIZE(dll));
        for (int j=0;j<2;j++) {
            BOOL sameId = hasId && wcstoul(id,NULL,16)==wcstoul(profiles[j].id,NULL,16);
            BOOL sameFile = hasFile && !lstrcmpiW(dll,profiles[j].file);
            if (lstrcmpiW(key,profiles[j].key)) {
                if (sameId || sameFile) collision=TRUE;
                continue;
            }
            if (!owned || (hasId && !sameId) || (hasFile && !sameFile)) collision=TRUE;
            WCHAR indirect[128], expected[128];
            wsprintfW(expected,L"@%%SystemRoot%%\\system32\\%s,-1000",profiles[j].file);
            DWORD bytes=sizeof(indirect);
            BOOL display=RegGetValueW(sub,NULL,L"Layout Display Name",
                RRF_RT_REG_EXPAND_SZ|RRF_NOEXPAND,NULL,indirect,&bytes)==ERROR_SUCCESS &&
                !lstrcmpiW(indirect,expected);
            found[j] = display && sameId && sameFile && regText(sub,L"Layout Text",buffer,ARRAYSIZE(buffer))
                       && !lstrcmpW(buffer,profiles[j].title);
        }
        RegCloseKey(sub);
    }
    RegCloseKey(base);
    if (collision) return CONFLICT;
    UINT len=GetSystemDirectoryW(path,ARRAYSIZE(path));
    if (!len || len>=MAX_PATH-16) return UNSUPPORTED;
    for (int i=0;i<2;++i) {
        wsprintfW(path+len,L"\\%s",profiles[i].file);
        DWORD attr=GetFileAttributesW(path);
        if (attr==INVALID_FILE_ATTRIBUTES) {
            if (GetLastError()!=ERROR_FILE_NOT_FOUND) return CONFLICT;
            damaged=TRUE;
            continue;
        }
        if (!owned || (attr & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))
            return CONFLICT;
        HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if (f==INVALID_HANDLE_VALUE) return CONFLICT;
        if (!pinned(f,i+1) || !found[i]) damaged=TRUE;
        CloseHandle(f);
    }
    return !owned ? ABSENT : old ? OLDER : damaged ? DAMAGED : READY;
#endif
}

static void languageSettings(HWND owner) {
    if ((INT_PTR)ShellExecuteW(owner,L"open",L"ms-settings:regionlanguage",NULL,NULL,SW_SHOW)<=32)
        warn(owner,L"Open Windows Settings → Time & language → Language.");
}

static int profileIndex(HKL layout) {
    // Match the alternate device id, including when a user adds the keyboard
    // under another language. Never treat every Russian HKL as RuBind.
    WORD device=HIWORD((ULONG_PTR)layout);
    return device==0xf7b1 ? STANDARD : device==0xf7b2 ? PHONETIC : -1;
}

static BOOL loadedProfile(int index, HKL target, HKL *out) {
    HKL list[256];
    int count=GetKeyboardLayoutList(ARRAYSIZE(list),list);
    for (int i=0;i<count;i++) {
        if (target ? list[i]==target : profileIndex(list[i])==index) {
            if (out) *out=list[i];
            return TRUE;
        }
    }
    return FALSE;
}

#ifdef RK_BUNDLE_NATIVE
// Open the canonical local MSI once and deny write/delete for the transaction.
// The package contains only the two verified tables and eight HKLM values.
static UINT runPackage(HWND owner, enum SetupState state, BOOL remove) {
    WCHAR path[MAX_PATH], resolved[MAX_PATH+4];
    lstrcpyW(path,exe);
    lstrcpyW(wcsrchr(path,L'\\')+1,L"RuBind.msi");
    HANDLE f=INVALID_HANDLE_VALUE;
    if (!remove) {
        if (path[1]!=L':' || path[2]!=L'\\') return ERROR_INSTALL_PACKAGE_INVALID;
        f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                      FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if (f==INVALID_HANDLE_VALUE) return ERROR_INSTALL_PACKAGE_OPEN_FAILED;
        DWORD len=GetFinalPathNameByHandleW(f,resolved,ARRAYSIZE(resolved),FILE_NAME_NORMALIZED);
        WCHAR drive[]={path[0],L':',L'\\',0};
        if (len<=4 || len>=ARRAYSIZE(resolved) || lstrcmpiW(resolved+4,path) ||
            GetDriveTypeW(drive)==DRIVE_REMOTE || !pinned(f,0)) {
            CloseHandle(f);
            return ERROR_INSTALL_PACKAGE_INVALID;
        }
    }
    HWND prior=owner;
    INSTALLUILEVEL ui=MsiSetInternalUI(INSTALLUILEVEL_BASIC,&prior);
    UINT result=remove ? MsiConfigureProductExW(RK_PRODUCT,INSTALLLEVEL_DEFAULT,
        INSTALLSTATE_ABSENT,L"REBOOT=ReallySuppress") :
        MsiInstallProductW(path,state==READY || state==DAMAGED ?
            L"RKCHECKED=1 REINSTALL=ALL REINSTALLMODE=amus REBOOT=ReallySuppress" :
            L"RKCHECKED=1 REBOOT=ReallySuppress");
    MsiSetInternalUI(ui,&prior);
    if (f!=INVALID_HANDLE_VALUE) CloseHandle(f);
    return result;
}
#endif

static void manageLayouts(HWND owner, BOOL remove) {
#ifdef RK_BUNDLE_NATIVE
    if (installing) return;
    enum SetupState state=setupState();
    if (state>=NEWER || (remove && state!=READY && state!=DAMAGED)) return;
    if (state!=ABSENT && (loadedProfile(0,NULL,NULL) || loadedProfile(1,NULL,NULL))) {
        warn(owner,L"First switch away with Win+Space and remove both RuBind keyboards in Windows language settings. Sign out if they remain loaded.");
        return;
    }
    LPCWSTR prompt=remove ?
        L"Remove both RuBind layouts for all users? Remove them from each account’s language list first. This leaves your app preferences and vocabulary in place." :
        L"Install or update both RuBind keyboards for all users? Windows Installer will write two unsigned DLLs to System32 and register them. Only continue if you trust this build and verified the ZIP. Your language list stays unchanged.";
    if (MessageBoxW(owner,prompt,TITLE,MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES) return;
    if (setupState()!=state) { warn(owner,L"Installation state changed. Reopen Settings."); return; }
    installing=TRUE;
    EnableWindow(owner,FALSE);
    UINT result=runPackage(owner,state,remove);
    EnableWindow(owner,TRUE);
    installing=FALSE;
    if (result==ERROR_INSTALL_USEREXIT || result==ERROR_CANCELLED)
        warn(owner,L"Windows cancelled setup. Check the status or choose Portable input.");
    else if (result==ERROR_SUCCESS_REBOOT_REQUIRED || result==ERROR_SUCCESS_REBOOT_INITIATED)
        warn(owner,L"Restart Windows to finish changing layouts. Use Portable input until then.");
    else if (result==ERROR_INSTALL_PACKAGE_OPEN_FAILED || result==ERROR_INSTALL_PACKAGE_INVALID)
        warn(owner,L"Missing or unverified RuBind.msi. Extract the entire verified ZIP to a local folder.");
    else if (result || setupState()!=(remove ? ABSENT : READY)) {
        WCHAR reason[240];
        wsprintfW(reason,L"Setup could not be verified (Windows code %u). Check Installed apps, restart if needed, then repair or use Portable input.",result);
        warn(owner,reason);
    } else if (!remove)
        MessageBoxW(owner,L"Open Language settings. Under Russian → Language options → Add a keyboard, choose RuBind Standard or Phonetic. Switch with Win+Space. Sign out if the new choices are missing.",TITLE,MB_OK);
#endif
}
