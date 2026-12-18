#pragma once
#include <wchar.h>

// Empty for unsupported spellings or uncertain stress.
#define TRANSCRIPTION_SIZE 772
void transcribe(const wchar_t *form, wchar_t out[TRANSCRIPTION_SIZE]);
