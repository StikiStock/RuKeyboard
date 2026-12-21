#include "speech.h"
#include <mmsystem.h>
#include <stdio.h>

#define CAPACITY (32 * 1024 * 1024)

BOOL engine_valid(const Engine *engine) {
    LPCWSTR path = engine->exe;
    size_t n = wcslen(path);
    return n > 6 && path[1] == ':' && path[2] == L'\\' &&
           !lstrcmpiW(path + n - 4, L".exe") && !wcschr(path, L'"') &&
           engine->hz >= 8000 && engine->hz <= 96000 &&
           !(GetFileAttributesW(path) & FILE_ATTRIBUTE_DIRECTORY);
}

// Child stdin/stdout are private to the speech worker. Never use a shell.
typedef struct {
    HANDLE process, input, output;
} PipeChild;
static BOOL launch(const Engine *engine, HANDLE cancel, PipeChild *child) {
    WCHAR dir[MAX_PATH], cmd[800];
    LPCWSTR exe = engine->exe;
    if (!engine_valid(engine) || WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT)
        return 0;
    wcscpy(dir, exe);
    wcsrchr(dir, L'\\')[1] = 0;
    swprintf(cmd, ARRAYSIZE(cmd), L"\"%ls\" %ls", exe, engine->args);
    HANDLE process = NULL, input = NULL, output = NULL;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    STARTUPINFOEXW si = {0};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    HANDLE err = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_READ,
                             &sa, OPEN_EXISTING, 0, NULL);
    if (err == INVALID_HANDLE_VALUE)
        return 0;
    si.StartupInfo.hStdError = err;
    if (!CreatePipe(&si.StartupInfo.hStdInput, &input, &sa, 65536) ||
        !CreatePipe(&output, &si.StartupInfo.hStdOutput, &sa, 65536) ||
        !SetHandleInformation(input, HANDLE_FLAG_INHERIT, 0) ||
        !SetHandleInformation(output, HANDLE_FLAG_INHERIT, 0))
        goto done;
    HANDLE inherit[] = {si.StartupInfo.hStdInput, si.StartupInfo.hStdOutput, err};
    PROCESS_INFORMATION pi;
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    si.lpAttributeList = malloc(size);
    if (si.lpAttributeList && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size)) {
        if (UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                      inherit, sizeof(inherit), NULL, NULL) &&
            CreateProcessW(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
                           NULL, dir, &si.StartupInfo, &pi)) {
            CloseHandle(pi.hThread);
            process = pi.hProcess;
        }
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);
done:
    CloseHandle(err);
    if (si.StartupInfo.hStdInput)
        CloseHandle(si.StartupInfo.hStdInput);
    if (si.StartupInfo.hStdOutput)
        CloseHandle(si.StartupInfo.hStdOutput);
    if (!process) {
        if (input) CloseHandle(input);
        if (output) CloseHandle(output);
        return FALSE;
    }
    *child = (PipeChild){process, input, output};
    return TRUE;
}

#include "tiny.h"

// One child per request. No shell, no selection in the command line.
static DWORD render(const Engine *engine, LPCWSTR text, BYTE *pcm, HANDLE cancel) {
    char line[32768];
    int len = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, line, sizeof(line), NULL, NULL);
    if (len <= 1)
        return 0;
    for (int i = 0; i < len - 1; i++)
        if ((unsigned char)line[i] < 32)
            line[i] = ' ';
    line[len - 1] = '\n';
    PipeChild child;
    if (!launch(engine, cancel, &child))
        return 0;
    HANDLE process = child.process, input = child.input, output = child.output;
    DWORD used = 0;
    if (process) {
        DWORD wrote, start = GetTickCount();
        BOOL sent = WriteFile(input, line, len, &wrote, NULL) && wrote == len;
        CloseHandle(input);
        input = NULL;
        BOOL success = FALSE;
        while (sent && used < CAPACITY && GetTickCount() - start < 120000 &&
               WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT) {
            DWORD avail = 0, got;
            BOOL exited = WaitForSingleObject(process, 0) == WAIT_OBJECT_0;
            BOOL open = PeekNamedPipe(output, NULL, 0, NULL, &avail, NULL);
            if (!avail) {
                if (exited) {
                    DWORD code;
                    success = GetExitCodeProcess(process, &code) && !code && !(used & 1);
                    break;
                }
                WaitForSingleObject(cancel, 15);
                continue;
            }
            if (!open || !ReadFile(output, pcm + used, min(avail, CAPACITY - used), &got, NULL) || !got)
                break;
            used += got;
        }
        if (!success) {
            TerminateProcess(process, 1);
            used = 0;
        }
        CloseHandle(process);
    }
    if (input)
        CloseHandle(input);
    if (output)
        CloseHandle(output);
    return used;
}

static BOOL play_wave(const Speech *config, HANDLE cancel, SpeechProgress *progress,
                      WAVEFORMATEX *fmt, WAVEHDR *audio) {
    HWAVEOUT device = NULL;
    HANDLE events[] = {cancel, CreateEventW(NULL, FALSE, FALSE, NULL)};
    BOOL ok = FALSE;
    if (!events[1])
        return FALSE;
    if (waveOutOpen(&device, WAVE_MAPPER, fmt, (DWORD_PTR)events[1], 0, CALLBACK_EVENT))
        goto done;
    if (waveOutPrepareHeader(device, audio, sizeof(*audio)))
        goto close;
    int delta = 0;
    for (int pass = 1; pass <= config->repeats; pass++) {
        if (!speech_wait(config, cancel, progress, pass))
            goto reset;
        ResetEvent(events[1]);
        if (waveOutWrite(device, audio, sizeof(*audio)))
            goto reset;
        InterlockedExchange(&progress->pass, pass);
        BOOL paused = FALSE;
        for (;;) {
            DWORD result = WaitForMultipleObjects(2, events, FALSE, 10);
            if (result == WAIT_OBJECT_0 || result == WAIT_FAILED)
                goto reset;
            int target = InterlockedCompareExchange(&progress->rateDelta, 0, 0);
            if (target != delta) {
                // Some drivers only support a new sample rate on the next replay.
                int base = 100 + 4 * config->rate;
                MMRESULT result = waveOutSetPlaybackRate(device, MulDiv(65536, base + 4 * target, base));
                InterlockedExchange(&progress->deferred, result != MMSYSERR_NOERROR);
                delta = target;
            }
            BOOL requested = InterlockedCompareExchange(&progress->paused, 0, 0);
            if (requested != paused) {
                if (requested ? waveOutPause(device) : waveOutRestart(device))
                    goto reset;
                paused = requested;
                InterlockedExchange(&progress->pauseApplied, paused);
            }
            if (!paused && (audio->dwFlags & WHDR_DONE))
                break;
        }
    }
    ok = TRUE;
reset:
    waveOutReset(device);
    waveOutUnprepareHeader(device, audio, sizeof(*audio));
close:
    waveOutClose(device);
done:
    CloseHandle(events[1]);
    return ok;
}

LPCWSTR external_run(const Speech *config, LPCWSTR text, HANDLE cancel, SpeechProgress *progress) {
    if (!text || !*text || wcslen(text) > 8192)
        return L"Select up to 8192 characters of Russian text.";
    SHORT *audio = malloc(CAPACITY);
    if (!audio)
        return L"Insufficient memory for external speech.";
    LPCWSTR error = L"External speech failed. Check the program, arguments and raw PCM output.";
    DWORD bytes = render(&config->engine, text, (BYTE *)audio, cancel);
    if (bytes) {
        for (DWORD i = 0; i < bytes / 2; i++)
            audio[i] = audio[i] * config->volume / 100;
        DWORD rate = config->engine.hz * (100 + config->rate * 4) / 100;
        WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, rate, rate * 2, 2, 16, 0};
        WAVEHDR hdr = {.lpData = (LPSTR)audio, .dwBufferLength = bytes};
        error = play_wave(config, cancel, progress, &fmt, &hdr) ? NULL :
                L"Cannot play external speech audio. Check the Windows output device.";
    }
    free(audio);
    return WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT ? error : NULL;
}
