#define COBJMACROS
#include "speech.h"
#include <initguid.h>
#include <sapi.h>

static LPCWSTR missing(void) {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN
               ? L"Нет русского голоса. Установите голос для русского языка в параметрах "
                 L"Windows → Время и язык → Речь. Обновите список голосов."
               : L"No Russian voice. Install Russian speech in Windows Settings → Time & "
                 L"language → Speech, then refresh voices.";
}
BOOL speech_wait(const Speech *config, HANDLE cancel, SpeechProgress *progress, int n) {
    DWORD remaining = n > 1 ? config->pause : 0;
    if (remaining)
        InterlockedExchange(&progress->pass, -n);
    while (remaining || InterlockedCompareExchange(&progress->paused, 0, 0)) {
        BOOL paused = InterlockedCompareExchange(&progress->paused, 0, 0);
        DWORD tick = paused ? 35 : min(remaining, 35);
        if (WaitForSingleObject(cancel, tick) != WAIT_TIMEOUT)
            return FALSE;
        if (!paused)
            remaining -= tick;
    }
    return WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT;
}

static BOOL play(ISpVoice *voice, const Speech *config, LPCWSTR text, HANDLE cancel,
                 SpeechProgress *progress) {
    for (int n = 1; n <= config->repeats; n++) {
        if (!speech_wait(config, cancel, progress, n))
            return FALSE;
        if (FAILED(ISpVoice_Speak(voice, text, SPF_ASYNC | SPF_IS_NOT_XML, NULL)))
            return FALSE;
        InterlockedExchange(&progress->pass, n);
        BOOL paused = FALSE;
        for (;;) {
            if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT) {
                ISpVoice_Speak(voice, NULL, SPF_PURGEBEFORESPEAK | SPF_ASYNC, NULL);
                return FALSE;
            }
            BOOL requested = InterlockedCompareExchange(&progress->paused, 0, 0);
            if (requested != paused) {
                HRESULT hr = requested ? ISpVoice_Pause(voice) : ISpVoice_Resume(voice);
                if (FAILED(hr))
                    return FALSE;
                paused = requested;
            }
            if (paused) {
                WaitForSingleObject(cancel, 35);
                continue;
            }
            HRESULT hr = ISpVoice_WaitUntilDone(voice, 35);
            if (FAILED(hr))
                return FALSE;
            if (hr != S_FALSE)
                break;
        }
    }
    return TRUE;
}

// All COM objects stay in the calling worker apartment.
static LPCWSTR sapi_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list,
                       SpeechProgress *progress, BOOL *found) {
    ISpObjectTokenCategory *cat = NULL;
    IEnumSpObjectTokens *tokens = NULL;
    ISpObjectToken *token = NULL, *chosen = NULL;
    ISpVoice *voice = NULL;
    LPCWSTR error = missing();
    if (FAILED(CoCreateInstance(&CLSID_SpObjectTokenCategory, NULL, CLSCTX_INPROC_SERVER,
                                &IID_ISpObjectTokenCategory, (void **)&cat)))
        return error;
    if (FAILED(ISpObjectTokenCategory_SetId(
            cat, L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices", FALSE)) ||
        FAILED(ISpObjectTokenCategory_EnumTokens(cat, L"Language=419", NULL, &tokens)) || !tokens)
        goto done;
    ULONG got;
    while (WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT &&
           IEnumSpObjectTokens_Next(tokens, 1, &token, &got) == S_OK) {
        LPWSTR name = NULL;
        if (SUCCEEDED(ISpObjectToken_GetStringValue(token, NULL, &name)) && name && *name &&
            wcslen(name) < 128) {
            if (list) {
                wcscpy(list->items[list->count++].name, name);
                error = NULL;
            } else if (!config->voice.name[0] || !wcscmp(config->voice.name, name)) {
                chosen = token;
                token = NULL;
            }
        }
        CoTaskMemFree(name);
        if (token)
            ISpObjectToken_Release(token);
        if (chosen || (list && list->count == VOICES))
            break;
    }
    if (!chosen || list)
        goto done;
    *found = TRUE;
    error = L"Cannot play this Russian voice. Check voice and audio settings.";
    if (FAILED(CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_INPROC_SERVER, &IID_ISpVoice,
                                (void **)&voice)) ||
        FAILED(ISpVoice_SetVoice(voice, chosen)) || FAILED(ISpVoice_SetRate(voice, config->rate)) ||
        FAILED(ISpVoice_SetVolume(voice, (USHORT)config->volume)))
        goto done;
    if (!play(voice, config, text, cancel, progress))
        goto done;
    error = NULL;
done:
    if (voice)
        ISpVoice_Release(voice);
    if (chosen)
        ISpObjectToken_Release(chosen);
    if (tokens)
        IEnumSpObjectTokens_Release(tokens);
    ISpObjectTokenCategory_Release(cat);
    return error;
}


// Keep existing SAPI names and automatic selection compatible with old profiles.
// Never restart a phrase on a different engine after playback has begun.
LPCWSTR speech_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list,
                   SpeechProgress *progress) {
    LPCWSTR name = config->voice.name;
    if (!list && !wcsncmp(name, WINRT_PREFIX, ARRAYSIZE(WINRT_PREFIX) - 1))
        return winvoice_run(config, text, cancel, NULL, progress,
                            L"Selected Windows voice unavailable. Refresh voices in Settings.");
    BOOL found = FALSE;
    LPCWSTR error = sapi_run(config, text, cancel, list, progress, &found);
    if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT)
        return NULL;
    if (list) {
        if (list->count < VOICES)
            winvoice_run(config, text, cancel, list, progress, missing());
        return list->count ? NULL : missing();
    }
    if (!*name && !found)
        return winvoice_run(config, text, cancel, NULL, progress, missing());
    return error;
}
