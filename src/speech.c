#define COBJMACROS
#include "speech.h"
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
// All COM objects stay in the calling worker apartment.
LPCWSTR speech_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list) {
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
    for (int n = 0; n < config->repeats; n++) {
        if (WaitForSingleObject(cancel, n ? config->pause : 0) != WAIT_TIMEOUT)
            break;
        if (FAILED(ISpVoice_Speak(voice, text, SPF_ASYNC | SPF_IS_NOT_XML, NULL)))
            goto done;
        HRESULT hr;
        while ((hr = ISpVoice_WaitUntilDone(voice, 35)) == S_FALSE) {
            if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT) {
                ISpVoice_Speak(voice, NULL, SPF_PURGEBEFORESPEAK | SPF_ASYNC, NULL);
                goto done;
            }
        }
        if (FAILED(hr))
            goto done;
    }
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
