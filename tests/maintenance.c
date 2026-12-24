// Exercise the application's exact MSI verification and status on a throwaway VM.
#define RK_BUNDLE_NATIVE
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#define TITLE L"RuBind fixture"
static WCHAR exe[MAX_PATH];
static void warn(HWND h,LPCWSTR text) { fputws(text,stderr); }
static WCHAR ini[MAX_PATH];
static int readInt(LPCWSTR key,int fallback) { return fallback; }
#include "../src/layout.h"
#include "../src/native_setup.h"

#include "../src/native_session.h"

static int checkProfiles(void) {
    for (int i=0;i<2;i++) {
        WCHAR path[160], title[256];
        wsprintfW(path,RK_LAYOUTS L"\\%s",profiles[i].key);
        HKEY key;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,path,0,KEY_READ,&key)) return 1;
        LONG err=RegLoadMUIStringW(key,L"Layout Display Name",title,sizeof(title),NULL,0,NULL);
        RegCloseKey(key);
        printf("Layout %ls display lookup %lu: %ls\n",profiles[i].key,err,err ? L"" : title);
        if (err || lstrcmpW(title,profiles[i].title)) return 2;
    }
    HWND h=CreateWindowW(L"EDIT",L"",WS_VISIBLE|WS_OVERLAPPEDWINDOW|ES_MULTILINE,
                         20,20,360,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    if (!h) return 3;
    SetForegroundWindow(h);
    SetFocus(h);
    HKL old=GetKeyboardLayout(0);
    HKL builtin=LoadKeyboardLayoutW(L"00000419",KLF_ACTIVATE);
    if (!old || !builtin || profileIndex(builtin)>=0) return 4;
    DWORD error;
    if (loadForSession(NULL,PHONETIC,&error)!=SESSION_FOCUS) return 5;
    HKL target[2]={0};
    for (int i=0;i<2;i++) {
        if (loadedProfile(i,NULL,NULL)) return 6;
        for (int pass=0;pass<2;pass++) {
            ActivateKeyboardLayout(builtin,0);
            enum SessionResult result=loadForSession(h,i,&error);
            printf("Session %ls pass %d, result %d, error %lu, active %p, built-in %p\n",
                   profiles[i].key,pass,result,error,GetKeyboardLayout(0),builtin);
            fflush(stdout);
            if (result!=SESSION_OK || !loadedProfile(i,NULL,&target[i]) ||
                GetKeyboardLayout(0)!=target[i] || !loadedProfile(-1,builtin,NULL) ||
                matchesLetters(target[i],1-i)) return 7;
        }
    }
    if (!loadedProfile(-1,target[0],NULL)) return 8;
    ActivateKeyboardLayout(old,0);
    for (int i=0;i<2;i++) UnloadKeyboardLayout(target[i]);
    UnloadKeyboardLayout(builtin);
    DestroyWindow(h);
    return 0;
}

int main(int argc, char **argv) {
    if (argc!=2 || !GetModuleFileNameW(NULL,exe,MAX_PATH)) return 1;
    enum SetupState state=setupState();
    printf("Setup state %d, expected %s\n",state,argv[1]);
    if (!strcmp(argv[1],"profiles")) {
        if (!getenv("RUNNER_ENVIRONMENT") || strcmp(getenv("RUNNER_ENVIRONMENT"),"github-hosted") ||
            state!=READY) return 1;
        return checkProfiles();
    }
    if (!strcmp(argv[1],"install") || !strcmp(argv[1],"remove")) {
        BOOL remove=!strcmp(argv[1],"remove");
        if (!getenv("RUNNER_ENVIRONMENT") || strcmp(getenv("RUNNER_ENVIRONMENT"),"github-hosted") ||
            state!=(remove ? READY : ABSENT)) return 1;
        UINT result=runPackage(NULL,state,remove);
        printf("MSI result %u\n",result);
        return result || setupState()!=(remove ? ABSENT : READY);
    }
    return state!=atoi(argv[1]);
}
