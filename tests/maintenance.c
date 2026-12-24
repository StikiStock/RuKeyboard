// Exercise the application's exact MSI verification and status on a throwaway VM.
#define RK_BUNDLE_NATIVE
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#define TITLE L"RuBind fixture"
static WCHAR exe[MAX_PATH];
static void warn(HWND h,LPCWSTR text) { fputws(text,stderr); }
enum { STANDARD, PHONETIC };
#include "../src/native_setup.h"

int main(int argc, char **argv) {
    if (argc!=2 || !GetModuleFileNameW(NULL,exe,MAX_PATH)) return 1;
    enum SetupState state=setupState();
    printf("Setup state %d, expected %s\n",state,argv[1]);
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
