#include "speech.h"
#include <mmsystem.h>
#include <stdio.h>

#define VOICE L"Piper - Denis"
#define MODEL L"ru_RU-denis-medium.onnx"
#define CAPACITY (32 * 1024 * 1024)

// Only the serialized speech worker accesses these handles. When the keyboard
// exits, the last writer closes and Piper sees EOF on its standard input.
static HANDLE process, input, output;

static BOOL pack(WCHAR *dir) {
    DWORD n = GetModuleFileNameW(NULL, dir, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return FALSE;
    WCHAR *tail = wcsrchr(dir, L'\\');
    if (!tail || tail - dir > MAX_PATH - 48)
        return FALSE;
    wcscpy(tail, L"\\Piper\\");
    tail += 7;
    LPCWSTR required[] = {L"piper.exe", MODEL, MODEL L".json", L"onnxruntime.dll",
                          L"espeak-ng.dll", L"piper_phonemize.dll", L"espeak-ng-data\\ru_dict"};
    for (int i = 0; i < ARRAYSIZE(required); i++) {
        wcscpy(tail, required[i]);
        if (GetFileAttributesW(dir) == INVALID_FILE_ATTRIBUTES)
            return FALSE;
    }
    *tail = 0;
    return TRUE;
}

void piper_list(VoiceList *list) {
    WCHAR dir[MAX_PATH];
    if (pack(dir) && list->count < VOICES)
        wcscpy(list->items[list->count++].name, VOICE);
}

static void stop_engine(void) {
    if (input)
        CloseHandle(input);
    if (output)
        CloseHandle(output);
    if (process) {
        TerminateProcess(process, 1);
        CloseHandle(process);
    }
    input = output = process = NULL;
}

static BOOL launch(WCHAR *dir) {
    if (process && WaitForSingleObject(process, 0) == WAIT_TIMEOUT)
        return TRUE;
    stop_engine();
    WCHAR exe[MAX_PATH], cmd[] = L"piper.exe -q -m " MODEL L" --json-input --output_raw";
    wcscpy(exe, dir);
    wcscat(exe, L"piper.exe");
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    STARTUPINFOEXW si = {0};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    HANDLE err = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_READ,
                             &sa, OPEN_EXISTING, 0, NULL);
    if (err == INVALID_HANDLE_VALUE)
        return FALSE;
    si.StartupInfo.hStdError = err;
    if (!CreatePipe(&si.StartupInfo.hStdInput, &input, &sa, 8192) ||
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
    if (!process)
        stop_engine();
    return process != NULL;
}

// Raw output is binary PCM with no length prefix. Follow each request with
// an empty utterance to the Windows null device. Piper flushes the path and
// newline after the preceding audio thread has joined. The pinned Windows
// build writes "NUL\n" after the final 200 ms of digital silence.
static DWORD phrase(LPCWSTR text, int length, BYTE *pcm, DWORD space, HANDLE cancel) {
    char utf8[1024], line[2200] = "{\"text\":\"";
    static const char end[] = "\"}\n{\"text\":\"\",\"output_file\":\"NUL\"}\n";
    int n = WideCharToMultiByte(CP_UTF8, 0, text, length, utf8, sizeof(utf8), NULL, NULL);
    if (!n || WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT)
        return 0;
    DWORD len = strlen(line);
    for (int i = 0; i < n; i++) {
        unsigned char c = utf8[i];
        if (c == '"' || c == '\\')
            line[len++] = '\\';
        line[len++] = c < 32 ? ' ' : c;
    }
    memcpy(line + len, end, sizeof(end) - 1);
    len += sizeof(end) - 1;
    DWORD wrote;
    if (!WriteFile(input, line, len, &wrote, NULL) || wrote != len)
        return 0;
    DWORD used = 0, start = GetTickCount();
    while (used < space && GetTickCount() - start < 60000 &&
           WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT) {
        DWORD avail, got;
        if (!PeekNamedPipe(output, NULL, 0, NULL, &avail, NULL))
            return 0;
        if (!avail) {
            WaitForSingleObject(cancel, 10);
            continue;
        }
        if (!ReadFile(output, pcm + used, min(avail, space - used), &got, NULL) || !got)
            return 0;
        used += got;
        if (used >= 4 && !(used & 1) && !memcmp(pcm + used - 4, "NUL\n", 4)) {
            static const BYTE silence[64] = {0};
            if (used == 4 || (used >= 68 && !memcmp(pcm + used - 68, silence, 64)))
                return used - 4;
        }
    }
    return 0;
}

static DWORD render(WCHAR *dir, LPCWSTR text, BYTE *pcm, HANDLE cancel) {
    if (!launch(dir))
        return 0;
    DWORD used = 0;
    while (*text) {
        while (*text && *text <= L' ')
            text++;
        if (!*text)
            break;
        int n = 0, split = 0;
        while (text[n] && n < 220) {
            if (text[n++] <= L' ')
                split = n;
        }
        if (text[n] && split)
            n = split;
        DWORD bytes = phrase(text, n, pcm + used, CAPACITY - used, cancel);
        if (!bytes) {
            stop_engine();
            return 0;
        }
        used += bytes;
        text += n;
    }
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
    for (int pass = 1; pass <= config->repeats; pass++) {
        if (!speech_wait(config, cancel, progress, pass))
            goto reset;
        ResetEvent(events[1]);
        if (waveOutWrite(device, audio, sizeof(*audio)))
            goto reset;
        InterlockedExchange(&progress->pass, pass);
        BOOL paused = FALSE;
        for (;;) {
            DWORD result = WaitForMultipleObjects(2, events, FALSE, 35);
            if (result == WAIT_OBJECT_0 || result == WAIT_FAILED)
                goto reset;
            BOOL requested = InterlockedCompareExchange(&progress->paused, 0, 0);
            if (requested != paused) {
                if (requested ? waveOutPause(device) : waveOutRestart(device))
                    goto reset;
                paused = requested;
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

LPCWSTR piper_run(const Speech *config, LPCWSTR text, HANDLE cancel, SpeechProgress *progress) {
    WCHAR dir[MAX_PATH];
    if (wcscmp(config->voice.name, VOICE) || !pack(dir))
        return L"Extract the Piper folder beside the keyboard EXE, or select a desktop voice.";
    if (!text || !*text || wcslen(text) > 8192)
        return L"Select up to 8192 characters of Russian text.";
    SHORT *audio = malloc(CAPACITY);
    if (!audio)
        return L"Insufficient memory for Piper.";
    LPCWSTR error = L"Piper failed. Check the voice pack and x64 Visual C++ runtime, or try shorter text.";
    DWORD bytes = render(dir, text, (BYTE *)audio, cancel);
    if (bytes) {
        for (DWORD i = 0; i < bytes / 2; i++)
            audio[i] = audio[i] * config->volume / 100;
        DWORD rate = 22050 + config->rate * 882;
        WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, rate, rate * 2, 2, 16, 0};
        WAVEHDR hdr = {.lpData = (LPSTR)audio, .dwBufferLength = bytes};
        error = play_wave(config, cancel, progress, &fmt, &hdr) ? NULL :
                L"Cannot play Piper audio. Check the Windows output device.";
    }
    free(audio);
    return WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT ? error : NULL;
}
