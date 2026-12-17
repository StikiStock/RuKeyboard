#pragma once
#include <windows.h>
#define VOICES 32
typedef struct {
    WCHAR name[128];
} Voice;
typedef struct {
    Voice voice;
    int rate, volume, repeats, pause;
} Speech;
typedef struct {
    Voice items[VOICES];
    int count;
} VoiceList;
// Shared via Interlocked operations. A negative pass means the wait before that pass.
typedef struct {
    volatile LONG paused, pass;
} SpeechProgress;
LPCWSTR speech_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list,
                   SpeechProgress *progress);

#define WINRT_PREFIX L"[WinRT] "
BOOL speech_wait(const Speech *config, HANDLE cancel, SpeechProgress *progress, int pass);
LPCWSTR winvoice_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list,
                     SpeechProgress *progress, LPCWSTR missing);
