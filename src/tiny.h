// Included by external.c to share its restricted handle inheritance and pipe setup.
// Only the single speech thread uses this process. The worker exits on EOF or idle.
#include "speech_text.h"

typedef struct {
    DWORD sample;
    WORD offset, length;
} WordMark;
static PipeChild tiny;

static BOOL voice_path(WCHAR path[MAX_PATH], LPCWSTR file) {
    DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH || !wcsrchr(path, L'\\')) return FALSE;
    wcsrchr(path, L'\\')[1] = 0;
    if (wcslen(path) + wcslen(file) >= MAX_PATH) return FALSE;
    wcscat(path, file);
    return !(GetFileAttributesW(path) & FILE_ATTRIBUTE_DIRECTORY);
}

BOOL tiny_available(void) {
    WCHAR path[MAX_PATH];
    return voice_path(path, L"TinyVoca\\python.exe") &&
           voice_path(path, L"TinyVoca\\worker.py") &&
           voice_path(path, L"TinyVoca\\model\\model.onnx") &&
           voice_path(path, L"TinyVoca\\model\\model.json") &&
           voice_path(path, L"TinyVoca\\model\\omograph.onnx");
}

static void drop_tiny(void) {
    if (!tiny.process) return;
    CloseHandle(tiny.input);
    CloseHandle(tiny.output);
    TerminateProcess(tiny.process, 1);
    CloseHandle(tiny.process);
    tiny = (PipeChild){0};
}

static BOOL send_tiny(const Speech *config, LPCWSTR text, int rate, HANDLE cancel) {
    BYTE request[32768 + 8];
    DWORD size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (int)wcslen(text),
                                     (char *)request + 8, 32768, NULL, NULL);
    if (!size) return FALSE;
    memcpy(request, &size, 4);
    request[4] = config->backend;
    request[5] = tiny_percent(rate);
    request[6] = (BYTE)config->pitch;
    request[7] = !!config->context;
    DWORD wrote;
    for (int attempt = 0; attempt < 2; attempt++) {
        if (tiny.process && WaitForSingleObject(tiny.process, 0) != WAIT_TIMEOUT) drop_tiny();
        if (!tiny.process) {
            Engine worker = {.args = L"-I -B worker.py", .hz = 24000};
            if (!voice_path(worker.exe, L"TinyVoca\\python.exe") || !launch(&worker, cancel, &tiny))
                return FALSE;
        }
        // One bounded request at a time, smaller than the empty input pipe.
        if (WriteFile(tiny.input, request, size + 8, &wrote, NULL) && wrote == size + 8)
            return TRUE;
        drop_tiny();
    }
    return FALSE;
}

static BOOL receive_tiny(void *dest, DWORD bytes, HANDLE cancel) {
    DWORD start = GetTickCount();
    BYTE *data = dest;
    while (bytes) {
        DWORD avail, got;
        if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT || GetTickCount()-start > 120000 ||
            !PeekNamedPipe(tiny.output, NULL, 0, NULL, &avail, NULL))
            return FALSE;
        if (!avail) {
            if (WaitForSingleObject(tiny.process, 0) != WAIT_TIMEOUT) return FALSE;
            WaitForSingleObject(cancel, 5);
            continue;
        }
        if (!ReadFile(tiny.output, data, min(bytes, avail), &got, NULL) || !got) return FALSE;
        bytes -= got;
        data += got;
    }
    return TRUE;
}

static DWORD played_samples(HWAVEOUT device) {
    MMTIME clock = {.wType = TIME_SAMPLES};
    if (waveOutGetPosition(device, &clock, sizeof(clock))) return 0;
    if (clock.wType == TIME_SAMPLES) return clock.u.sample;
    if (clock.wType == TIME_BYTES) return clock.u.cb / 2;
    if (clock.wType == TIME_MS) return clock.u.ms * 24;
    return 0;
}

// Return 2 to re-synthesize from the current word at a different tempo.
static int speak_chunk(SHORT *pcm, DWORD bytes, WordMark *marks, DWORD count, HANDLE cancel,
                       SpeechProgress *p, int pass, int delta, DWORD base, DWORD *resume) {
    WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, 24000, 48000, 2, 16, 0};
    WAVEHDR hdr = {.lpData = (LPSTR)pcm, .dwBufferLength = bytes};
    HWAVEOUT device;
    if (waveOutOpen(&device, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL)) return 0;
    int result = 0;
    DWORD next = 0;
    BOOL paused = FALSE;
    if (waveOutPrepareHeader(device, &hdr, sizeof(hdr))) goto close;
    if (InterlockedCompareExchange(&p->paused, 0, 0)) {
        if (waveOutPause(device)) goto reset;
        paused = TRUE;
    }
    InterlockedExchange(&p->pauseApplied, paused);
    if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT ||
        waveOutWrite(device, &hdr, sizeof(hdr))) goto reset;
    InterlockedExchange(&p->pass, pass);
    if (count) *resume = base + marks[0].offset;
    for (;;) {
        if (WaitForSingleObject(cancel, 5) != WAIT_TIMEOUT) break;
        BOOL request = InterlockedCompareExchange(&p->paused, 0, 0);
        if (request != paused) {
            if (request ? waveOutPause(device) : waveOutRestart(device)) break;
            paused = request;
            InterlockedExchange(&p->pauseApplied, paused);
        }
        if (paused) continue;
        DWORD sample = played_samples(device);
        while (next < count && marks[next].sample <= sample) {
            *resume = base + marks[next].offset;
            InterlockedExchange(&p->word, MAKELONG(*resume, marks[next].length));
            ++next;
        }
        if (hdr.dwFlags & WHDR_DONE) { result = 1; break; }
        if (count && InterlockedCompareExchange(&p->rateDelta, 0, 0) != delta) {
            result = 2;
            break;
        }
    }
reset:
    waveOutReset(device);
    waveOutUnprepareHeader(device, &hdr, sizeof(hdr));
close:
    waveOutClose(device);
    return result;
}

BOOL tiny_run(const Speech *config, LPCWSTR text, HANDLE cancel, SpeechProgress *p) {
    if (!text || !*text || wcslen(text) > 8192 || !tiny_available()) return FALSE;
    unsigned positions[8193];
    DWORD length = reading_text(text, positions);
    BOOL ok = FALSE;
    for (int pass = 1; pass <= config->repeats; ++pass) {
        InterlockedExchange(&p->word, 0);
        if (!speech_wait(config, cancel, p, pass)) goto end;
        DWORD base = 0, resume = 0;
        BOOL played = FALSE;
restart:
        if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT) goto end;
        int delta = InterlockedCompareExchange(&p->rateDelta, 0, 0);
        if (!send_tiny(config, text + positions[base], config->rate + delta, cancel)) goto end;
        for (;;) {
            DWORD header[2];
            if (!receive_tiny(header, sizeof(header), cancel)) goto end;
            DWORD bytes = header[0], count = header[1];
            if (!bytes && !count && played) break;
            if (!bytes || bytes > 1600000 || (bytes & 1) || count > 8192) goto end;
            WordMark *marks = calloc(count + 1, sizeof(*marks));
            SHORT *pcm = malloc(bytes);
            int result = 0;
            if (marks && pcm && receive_tiny(marks, count * sizeof(*marks), cancel) &&
                receive_tiny(pcm, bytes, cancel)) {
                for (DWORD i = 0; i < count; i++) {
                    if (marks[i].sample >= bytes / 2 || !marks[i].length ||
                        base + marks[i].offset + marks[i].length > length ||
                        (i && marks[i].sample < marks[i-1].sample)) goto cleanup;
                }
                for (DWORD i = 0; i < bytes/2; i++) pcm[i] = pcm[i] * config->volume / 100;
                result = speak_chunk(pcm, bytes, marks, count, cancel, p, pass, delta, base, &resume);
            }
cleanup:
            free(pcm);
            free(marks);
            if (!result) goto end;
            if (result == 2) {
                drop_tiny();
                base = resume;
                goto restart;
            }
            played = TRUE;
        }
    }
    ok = TRUE;
end:
    if (!ok) drop_tiny();
    return ok;
}
