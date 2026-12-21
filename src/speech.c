#define COBJMACROS
#include "speech.h"
#include "speech_text.h"
#include <initguid.h>
#include <sapi.h>

static LPCWSTR missing(void) {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN
               ? L"Нет русского голоса SAPI. Установите голос для русского языка в параметрах "
                 L"Windows → Время и язык → Речь. Обновите список голосов."
               : L"No Russian SAPI voice. Install Russian speech in Windows Settings → Time & "
                 L"language → Speech, then refresh voices. Some Windows voices are unavailable to "
                 L"desktop SAPI.";
}
BOOL speech_wait(const Speech *config, HANDLE cancel, SpeechProgress *progress, int n) {
    DWORD remaining = n > 1 ? config->pause : 0;
    if (remaining)
        InterlockedExchange(&progress->pass, -n);
    while (remaining || InterlockedCompareExchange(&progress->paused, 0, 0)) {
        BOOL paused = InterlockedCompareExchange(&progress->paused, 0, 0);
        InterlockedExchange(&progress->pauseApplied, paused);
        DWORD tick = paused ? 35 : min(remaining, 35);
        if (WaitForSingleObject(cancel, tick) != WAIT_TIMEOUT)
            return FALSE;
        if (!paused)
            remaining -= tick;
    }
    InterlockedExchange(&progress->pauseApplied, FALSE);
    return WaitForSingleObject(cancel, 0) == WAIT_TIMEOUT;
}

// Word events carry offsets into the exact (unstressed) buffer sent to SAPI.
static void poll_words(ISpVoice *voice, ULONG stream, size_t length, SpeechProgress *progress) {
    SPEVENT event;
    ULONG got;
    while (ISpVoice_GetEvents(voice, 1, &event, &got) == S_OK && got == 1) {
        if (event.eEventId == SPEI_WORD_BOUNDARY && event.ulStreamNum == stream &&
            event.lParam >= 0 && (size_t)event.lParam < length &&
            event.wParam && event.wParam <= length - (size_t)event.lParam)
            InterlockedExchange(&progress->word, MAKELONG(event.lParam, event.wParam));
    }
}

// Use only the output of this private voice. A stream or a third-party
// provider may have no audio interface, so keep the SAPI boundary fallback.
static BOOL running(ISpAudio *audio) {
    SPAUDIOSTATUS status;
    return audio && ISpAudio_GetStatus(audio, &status) == S_OK && status.State == SPAS_RUN;
}
static void halt(ISpVoice *voice, ISpAudio *audio, BOOL devicePaused) {
    if (devicePaused || running(audio))
        ISpAudio_SetState(audio, SPAS_STOP, 0);
    ISpVoice_Speak(voice, NULL, SPF_PURGEBEFORESPEAK | SPF_ASYNC, NULL);
}
static BOOL play(ISpVoice *voice, ISpAudio *audio, const Speech *config, LPCWSTR text, HANDLE cancel,
                 SpeechProgress *progress) {
    const ULONGLONG words = SPFEI(SPEI_WORD_BOUNDARY);
    BOOL tracked = SUCCEEDED(ISpVoice_SetInterest(voice, words, words));
    int rate = config->rate;
    size_t length = wcslen(text);
    for (int n = 1; n <= config->repeats; n++) {
        ULONG stream = 0;
        InterlockedExchange(&progress->word, 0);
        if (!speech_wait(config, cancel, progress, n))
            break;
        if (FAILED(ISpVoice_Speak(voice, text, SPF_ASYNC | SPF_IS_NOT_XML, &stream)))
            return FALSE;
        InterlockedExchange(&progress->pass, n);
        BOOL paused = FALSE, devicePaused = FALSE;
        for (;;) {
            if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT) {
                halt(voice, audio, devicePaused);
                return FALSE;
            }
            BOOL requested = InterlockedCompareExchange(&progress->paused, 0, 0);
            if (requested != paused) {
                HRESULT hr = S_OK;
                if (requested) {
                    devicePaused = running(audio) &&
                                   ISpAudio_SetState(audio, SPAS_PAUSE, 0) == S_OK;
                    if (!devicePaused)
                        hr = ISpVoice_Pause(voice);
                } else if (devicePaused) {
                    hr = ISpAudio_SetState(audio, SPAS_RUN, 0);
                    if (hr == S_OK) devicePaused = FALSE;
                } else {
                    hr = ISpVoice_Resume(voice);
                }
                if (FAILED(hr)) {
                    halt(voice, audio, devicePaused);
                    return FALSE;
                }
                paused = requested;
                if (!paused) InterlockedExchange(&progress->pauseApplied, FALSE);
            }
            if (paused) {
                // A fallback voice may finish speaking up to its pause boundary.
                // Never drain future word events once output has stopped.
                if (!devicePaused && !InterlockedCompareExchange(&progress->pauseApplied, 0, 0)
                    && running(audio)) {
                    if (tracked) poll_words(voice, stream, length, progress);
                } else {
                    InterlockedExchange(&progress->pauseApplied, TRUE);
                }
                WaitForSingleObject(cancel, 10);
                continue;
            }
            int target = config->rate + InterlockedCompareExchange(&progress->rateDelta, 0, 0);
            if (target != rate) {
                HRESULT changed = ISpVoice_SetRate(voice, target);
                InterlockedExchange(&progress->deferred, FAILED(changed));
                rate = target;
            }
            if (tracked)
                poll_words(voice, stream, length, progress);
            HRESULT hr = ISpVoice_WaitUntilDone(voice, 5);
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
                   SpeechProgress *progress) {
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
    error = L"Cannot play this Russian voice. Check voice and audio settings.";
    if (FAILED(CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_INPROC_SERVER, &IID_ISpVoice,
                                (void **)&voice)) ||
        FAILED(ISpVoice_SetVoice(voice, chosen)) || FAILED(ISpVoice_SetRate(voice, config->rate)) ||
        FAILED(ISpVoice_SetVolume(voice, (USHORT)config->volume)))
        goto done;
    // Pause follows the voice's alert boundary. Keep the engine default if
    // word events are unsupported, so playback remains available.
    ISpVoice_SetAlertBoundary(voice, SPEI_WORD_BOUNDARY);
    ISpStreamFormat *output = NULL;
    ISpAudio *audio = NULL;
    if (ISpVoice_GetOutputStream(voice, &output) == S_OK && output) {
        ISpStreamFormat_QueryInterface(output, &IID_ISpAudio, (void **)&audio);
        ISpStreamFormat_Release(output);
    }
    BOOL ok = play(voice, audio, config, text, cancel, progress);
    if (audio) ISpAudio_Release(audio);
    if (!ok) goto done;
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

LPCWSTR speech_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list,
                   SpeechProgress *progress) {
    if (list)
        return sapi_run(config, text, cancel, list, progress);
    if (!config->engine.enabled && config->backend != WINDOWS_SAPI) {
        if (tiny_run(config, text, cancel, progress) ||
            WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT)
            return NULL;
        // Never repeat a partially spoken passage in a different voice.
        if (progress->pass || !config->fallback)
            return tiny_available()
                ? L"Tiny-Voca playback failed. Check audio and the x64 Visual C++ runtime. See Guide.txt."
                : L"Extract the TinyVoca folder beside RuKeyboard.exe or select Windows SAPI.";
    }
    WCHAR plain[8193];
    if (!text || wcslen(text) >= ARRAYSIZE(plain)) return L"Invalid speech selection.";
    wcscpy(plain, text);
    prepare_speech_text(plain);
    LPCWSTR error = config->engine.enabled ? external_run(config, plain, cancel, progress)
                                           : sapi_run(config, plain, cancel, NULL, progress);
    SecureZeroMemory(plain, sizeof(plain));
    return error;
}
