#include "speech.h"
#include <mmsystem.h>
#include <stdio.h>

static const WCHAR *names[] = {L"Silero - Xenia", L"Silero - Aidar", L"Silero - Baya",
                               L"Silero - Kseniya", L"Silero - Eugene"};
#define CAPACITY (32 * 1024 * 1024)

static BOOL pack(WCHAR *dir) {
    DWORD n = GetModuleFileNameW(NULL, dir, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return FALSE;
    WCHAR *tail = wcsrchr(dir, L'\\');
    if (!tail || tail - dir > MAX_PATH - 32)
        return FALSE;
    wcscpy(tail, L"\\Silero\\");
    tail += 8;
    LPCWSTR required[] = {L"python.exe", L"speak.py", L"v4_ru.pt", L"torch\\lib\\torch_cpu.dll"};
    for (int i = 0; i < ARRAYSIZE(required); i++) {
        wcscpy(tail, required[i]);
        if (GetFileAttributesW(dir) == INVALID_FILE_ATTRIBUTES)
            return FALSE;
    }
    *tail = 0;
    return TRUE;
}

void silero_list(VoiceList *list) {
    WCHAR dir[MAX_PATH];
    if (pack(dir))
        for (int i = 0; i < ARRAYSIZE(names) && list->count < VOICES; i++)
            wcscpy(list->items[list->count++].name, names[i]);
}

// Limit inheritance to the anonymous mapping. No user text in the process command line.
static DWORD render(WCHAR *dir, int index, int volume, HANDLE mapping, HANDLE cancel) {
    WCHAR exe[MAX_PATH], cmd[2 * MAX_PATH];
    wcscpy(exe, dir);
    wcscat(exe, L"python.exe");
    swprintf(cmd, ARRAYSIZE(cmd), L"\"%ls\" -I -B speak.py %lu %d %d", exe,
             HandleToULong(mapping), index, volume);
    STARTUPINFOEXW si = {0};
    si.StartupInfo.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    si.lpAttributeList = malloc(size);
    DWORD code = 1;
    if (si.lpAttributeList && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size)) {
        if (UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                      &mapping, sizeof(mapping), NULL, NULL) &&
            CreateProcessW(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
                           NULL, dir, &si.StartupInfo, &pi)) {
            CloseHandle(pi.hThread);
            HANDLE events[] = {cancel, pi.hProcess};
            if (WaitForMultipleObjects(2, events, FALSE, 180000) == WAIT_OBJECT_0 + 1)
                GetExitCodeProcess(pi.hProcess, &code);
            else {
                TerminateProcess(pi.hProcess, 1);
                WaitForSingleObject(pi.hProcess, 2000);
            }
            CloseHandle(pi.hProcess);
        }
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);
    return code;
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

LPCWSTR silero_run(const Speech *config, LPCWSTR text, HANDLE cancel, SpeechProgress *progress) {
    WCHAR dir[MAX_PATH];
    int i = 0;
    while (i < ARRAYSIZE(names) && wcscmp(config->voice.name, names[i]))
        i++;
    if (i == ARRAYSIZE(names) || !pack(dir))
        return L"Extract the Silero folder beside the keyboard EXE, or select a desktop voice.";
    if (!text || !*text || wcslen(text) > 8192)
        return L"Select up to 8192 characters of Russian text.";
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, CAPACITY, NULL);
    if (!mapping)
        return L"Insufficient memory for Silero.";
    DWORD *buffer = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, CAPACITY);
    LPCWSTR error = L"Silero failed. Check the voice pack and x64 Visual C++ runtime, or try shorter text.";
    if (buffer) {
        wcscpy((WCHAR *)(buffer + 1), text);
        DWORD result = render(dir, i, config->volume, mapping, cancel);
        if (!result && *buffer && *buffer <= CAPACITY - 4 && !(*buffer & 1)) {
            DWORD rate = 24000 + config->rate * 960;
            WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, rate, rate * 2, 2, 16, 0};
            WAVEHDR audio = {.lpData = (LPSTR)(buffer + 1), .dwBufferLength = *buffer};
            error = play_wave(config, cancel, progress, &fmt, &audio) ? NULL :
                    L"Cannot play Silero audio. Check the Windows output device.";
        }
        UnmapViewOfFile(buffer);
    }
    CloseHandle(mapping);
    return WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT ? error : NULL;
}
