#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "../src/external.c"

// The test doubles as an external engine with no audio device or model.
static int child(int argc, char **argv) {
    if (argc != 3 || strcmp(argv[2], "model file"))
        return 1;
    if (!strcmp(argv[1], "wait"))
        Sleep(10000);
    char line[128];
    if (!fgets(line, sizeof(line), stdin) || strcmp(line, "Привет! \"&\"  мир\n"))
        return 2;
    BYTE audio[8192] = {42, 10};
    DWORD wrote;
    for (int i = 0; i < 16; i++)
        if (!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), audio, sizeof(audio), &wrote, NULL))
            return 3;
    return strcmp(argv[1], "ok") != 0;
}

static DWORD WINAPI stop(void *event) {
    Sleep(200);
    SetEvent(event);
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1)
        return child(argc, argv);
    Engine e = {.hz = 22050};
    assert(!engine_valid(&e));
    GetModuleFileNameW(NULL, e.exe, MAX_PATH);
    assert(engine_valid(&e));
    BYTE *pcm = malloc(CAPACITY);
    HANDLE cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(pcm && cancel);
    LPCWSTR text = L"Привет! \"&\"\r\nмир";
    wcscpy(e.args, L"ok \"model file\"");
    assert(render(&e, text, pcm, cancel) == 131072);
    assert(pcm[0] == 42 && pcm[1] == 10);
    wcscpy(e.args, L"fail \"model file\"");
    assert(!render(&e, text, pcm, cancel));
    wcscpy(e.args, L"wait \"model file\"");
    DWORD start = GetTickCount();
    HANDLE thread = CreateThread(NULL, 0, stop, cancel, 0, NULL);
    assert(thread && !render(&e, text, pcm, cancel) && GetTickCount() - start < 5000);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    CloseHandle(cancel);
    free(pcm);
    puts("External engine input, audio, failure and cancellation checks passed.");
    return 0;
}
