// Run beside the optional pack to exercise real synthesis without an audio device.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "../src/silero.c"

int main(void) {
    VoiceList voices = {0};
    silero_list(&voices);
    Speech config = {0};
    wcscpy(config.voice.name, L"Silero - Xenia");
    SpeechProgress progress = {0};
    HANDLE cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(cancel);
    if (!voices.count) {
        assert(silero_run(&config, L"Привет!", cancel, &progress));
        puts("Missing pack handled. Place Silero beside test EXE for inference checks.");
    } else {
        WCHAR dir[MAX_PATH];
        assert(voices.count == 5 && pack(dir));
        assert(!wcscmp(voices.items[0].name, config.voice.name));
        SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
        HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, CAPACITY, NULL);
        assert(mapping);
        DWORD *data = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, CAPACITY);
        assert(data);
        wcscpy((WCHAR *)(data + 1), L"Привет! Я изучаю русский язык.");
        SetEvent(cancel);
        assert(render(dir, 0, 100, mapping, cancel) != 0);
        ResetEvent(cancel);
        DWORD result = render(dir, 0, 100, mapping, cancel);
        printf("Worker exit %lu, PCM bytes %lu\n", result, *data);
        assert(!result && *data > 24000 && *data <= CAPACITY - 4 && !(*data & 1));
        SHORT *samples = (SHORT *)(data + 1);
        int peak = 0;
        for (DWORD i = 0; i < *data / 2; i++)
            peak = max(peak, abs(samples[i]));
        assert(peak > 100);
        UnmapViewOfFile(data);
        CloseHandle(mapping);
    }
    CloseHandle(cancel);
    return 0;
}
