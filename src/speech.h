#pragma once
#include <windows.h>
#define VOICES 32
typedef struct {
    WCHAR name[128];
} Voice;
typedef struct {
    BOOL enabled;
    WCHAR exe[MAX_PATH], args[512];
    int hz;
} Engine;
typedef struct {
    Engine engine;
    Voice voice;
    int rate, volume, repeats, pause;
} Speech;
typedef struct {
    Voice items[VOICES];
    int count;
} VoiceList;
// Shared via Interlocked operations. A negative pass means the wait before that pass.
typedef struct {
    volatile LONG paused, pauseApplied; // UI request and worker acknowledgement
    volatile LONG pass, rateDelta, deferred, word; // LOWORD = UTF-16 offset, HIWORD = length
} SpeechProgress;
LPCWSTR speech_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list,
                   SpeechProgress *progress);
BOOL speech_wait(const Speech *config, HANDLE cancel, SpeechProgress *progress, int pass);
BOOL engine_valid(const Engine *engine);
LPCWSTR external_run(const Speech *config, LPCWSTR text, HANDLE cancel, SpeechProgress *progress);
