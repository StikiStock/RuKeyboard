#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "../src/piper.c"

int main(void) {
    VoiceList voices = {0};
    piper_list(&voices);
    Speech config = {0};
    wcscpy(config.voice.name, VOICE);
    SpeechProgress progress = {0};
    HANDLE cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(cancel);
    if (!voices.count) {
        assert(piper_run(&config, L"Привет!", cancel, &progress));
        puts("Missing pack handled. Place Piper beside test EXE for inference checks.");
    } else {
        WCHAR dir[MAX_PATH];
        assert(voices.count == 1 && pack(dir));
        assert(!wcscmp(voices.items[0].name, VOICE));
        SHORT *samples = malloc(CAPACITY);
        assert(samples);
        DWORD pid = 0;
        for (int pass = 0; pass < 3; pass++) {
            DWORD start = GetTickCount();
            DWORD size = render(dir, L"Привет!\r\nЯ изучаю русский язык.", (BYTE *)samples, cancel);
            printf("Piper PCM %lu bytes in %lu ms\n", size, GetTickCount() - start);
            fflush(stdout);
            assert(size > 24000 && size <= CAPACITY && !(size & 1));
            if (!pid)
                pid = GetProcessId(process);
            assert(pid && pid == GetProcessId(process));
            int peak = 0;
            for (DWORD i = 0; i < size / 2; i++)
                peak = max(peak, abs(samples[i]));
            assert(peak > 100);
        }
        SetEvent(cancel);
        assert(!render(dir, L"Привет!", (BYTE *)samples, cancel));
        assert(!process);
        free(samples);
    }
    CloseHandle(cancel);
    return 0;
}
