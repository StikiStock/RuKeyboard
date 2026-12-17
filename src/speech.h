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
LPCWSTR speech_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list);
