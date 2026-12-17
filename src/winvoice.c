// Windows.Media.SpeechSynthesis, called only on RuSpeak's MTA worker.
#define COBJMACROS
#define WIDL_using_Windows_Media_SpeechSynthesis
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "speech.h"
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>
#include <asyncinfo.h>
#include <windows.media.speechsynthesis.h>
#include <shcore.h>
#include <mmsystem.h>
#include <string.h>

static BOOL russian(LPCWSTR language) {
    return language && (language[0] == L'r' || language[0] == L'R') &&
           (language[1] == L'u' || language[1] == L'U') &&
           (!language[2] || language[2] == L'-');
}

static BOOL voice_name(IVoiceInformation *info, Voice *item) {
    HSTRING lang = NULL, display = NULL;
    BOOL ok = FALSE;
    if (SUCCEEDED(IVoiceInformation_get_Language(info, &lang)) &&
        russian(WindowsGetStringRawBuffer(lang, NULL)) &&
        SUCCEEDED(IVoiceInformation_get_DisplayName(info, &display))) {
        UINT32 len;
        LPCWSTR name = WindowsGetStringRawBuffer(display, &len);
        if (len && len <= ARRAYSIZE(item->name) - ARRAYSIZE(WINRT_PREFIX) &&
            wcslen(name) == len) {
            wcscpy(item->name, WINRT_PREFIX);
            wcscat(item->name, name);
            ok = TRUE;
        }
    }
    WindowsDeleteString(display);
    WindowsDeleteString(lang);
    return ok;
}

// Only accept complete, uncompressed PCM frames. Additional RIFF chunks may
// contain word boundaries, so do not assume the audio starts at byte 44.
static DWORD word32(const BYTE *p) {
    DWORD n;
    memcpy(&n, p, sizeof(n));
    return n;
}
static BOOL parse_wave(BYTE *bytes, DWORD size, WAVEFORMATEX *fmt, WAVEHDR *audio) {
    if (size < 12 || memcmp(bytes, "RIFF", 4) || memcmp(bytes + 8, "WAVE", 4))
        return FALSE;
    DWORD length = word32(bytes + 4);
    if (length < 4 || length > size - 8)
        return FALSE;
    size = length + 8;
    BOOL haveFormat = FALSE;
    for (DWORD pos = 12; size - pos >= 8;) {
        BYTE *chunk = bytes + pos;
        DWORD n = word32(chunk + 4);
        pos += 8;
        if (n > size - pos || (n & 1) > size - pos - n)
            return FALSE;
        if (!memcmp(chunk, "fmt ", 4)) {
            if (n < 16)
                return FALSE;
            memcpy(fmt, bytes + pos, 16);
            fmt->cbSize = 0;
            if (fmt->wFormatTag != WAVE_FORMAT_PCM ||
                (fmt->nChannels != 1 && fmt->nChannels != 2) ||
                (fmt->wBitsPerSample != 16 && fmt->wBitsPerSample != 8) ||
                fmt->nBlockAlign != fmt->nChannels * fmt->wBitsPerSample / 8 ||
                !fmt->nSamplesPerSec || fmt->nSamplesPerSec > 192000 ||
                fmt->nAvgBytesPerSec != fmt->nSamplesPerSec * fmt->nBlockAlign)
                return FALSE;
            haveFormat = TRUE;
        } else if (!memcmp(chunk, "data", 4) && haveFormat && n && !(n % fmt->nBlockAlign)) {
            audio->lpData = (LPSTR)(bytes + pos);
            audio->dwBufferLength = n;
            return TRUE;
        }
        pos += n + (n & 1);
    }
    return FALSE;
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

static BOOL read_audio(ISpeechSynthesisStream *stream, const Speech *config, HANDLE cancel,
                       SpeechProgress *progress) {
    IStream *input = NULL;
    if (FAILED(CreateStreamOverRandomAccessStream((IUnknown *)stream, &IID_IStream,
                                                 (void **)&input)))
        return FALSE;
    BOOL ok = FALSE;
    STATSTG stat;
    LARGE_INTEGER start = {0};
    BYTE *data = NULL;
    if (FAILED(IStream_Stat(input, &stat, STATFLAG_NONAME)) || !stat.cbSize.QuadPart ||
        stat.cbSize.QuadPart > 128 * 1024 * 1024 ||
        FAILED(IStream_Seek(input, start, STREAM_SEEK_SET, NULL)))
        goto done;
    DWORD size = stat.cbSize.LowPart;
    data = malloc(size);
    if (!data)
        goto done;
    for (DWORD offset = 0; offset < size;) {
        ULONG got = 0;
        if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT ||
            FAILED(IStream_Read(input, data + offset, min(size - offset, 65536), &got)) || !got)
            goto done;
        offset += got;
    }
    WAVEFORMATEX fmt = {0};
    WAVEHDR audio = {0};
    if (parse_wave(data, size, &fmt, &audio))
        ok = play_wave(config, cancel, progress, &fmt, &audio);
done:
    free(data);
    IStream_Release(input);
    return ok;
}

static BOOL configure(ISpeechSynthesizer *synth, const Speech *config) {
    ISpeechSynthesizer2 *extended = NULL;
    ISpeechSynthesizerOptions *options = NULL;
    ISpeechSynthesizerOptions2 *controls = NULL;
    BOOL ok = FALSE;
    if (SUCCEEDED(ISpeechSynthesizer_QueryInterface(synth, &IID_ISpeechSynthesizer2,
                                                    (void **)&extended)) &&
        SUCCEEDED(ISpeechSynthesizer2_get_Options(extended, &options)) && options &&
        SUCCEEDED(ISpeechSynthesizerOptions_QueryInterface(options, &IID_ISpeechSynthesizerOptions2,
                                                           (void **)&controls))) {
        double rate = config->rate < 0 ? 1.0 + config->rate * .05 : 1.0 + config->rate * .1;
        ok = SUCCEEDED(ISpeechSynthesizerOptions2_put_SpeakingRate(controls, rate)) &&
             SUCCEEDED(ISpeechSynthesizerOptions2_put_AudioVolume(controls, config->volume / 100.0));
    }
    if (controls)
        ISpeechSynthesizerOptions2_Release(controls);
    if (options)
        ISpeechSynthesizerOptions_Release(options);
    if (extended)
        ISpeechSynthesizer2_Release(extended);
    return ok;
}

static LPCWSTR speak(HSTRING cls, IVoiceInformation *voice, const Speech *config, LPCWSTR text,
                     HANDLE cancel, SpeechProgress *progress) {
    IInspectable *object = NULL;
    ISpeechSynthesizer *synth = NULL;
    IAsyncOperation_SpeechSynthesisStream *op = NULL;
    IAsyncInfo *info = NULL;
    ISpeechSynthesisStream *stream = NULL;
    HSTRING phrase = NULL;
    LPCWSTR error = L"Could not synthesize Russian speech. Try another installed voice.";
    if (FAILED(RoActivateInstance(cls, &object)) || !object ||
        FAILED(IInspectable_QueryInterface(object, &IID_ISpeechSynthesizer, (void **)&synth)) ||
        FAILED(ISpeechSynthesizer_put_Voice(synth, voice)))
        goto done;
    if (!configure(synth, config)) {
        error = L"Windows voice controls unavailable. Choose a desktop SAPI voice.";
        goto done;
    }
    if (FAILED(WindowsCreateString(text, lstrlenW(text), &phrase)) ||
        FAILED(ISpeechSynthesizer_SynthesizeTextToStreamAsync(synth, phrase, &op)) || !op ||
        FAILED(IAsyncOperation_SpeechSynthesisStream_QueryInterface(op, &IID_IAsyncInfo,
                                                                    (void **)&info)))
        goto done;
    DWORD start = GetTickCount();
    AsyncStatus status;
    for (;;) {
        if (FAILED(IAsyncInfo_get_Status(info, &status)))
            goto done;
        if (status != Started)
            break;
        if (WaitForSingleObject(cancel, 35) != WAIT_TIMEOUT || GetTickCount() - start > 120000) {
            IAsyncInfo_Cancel(info);
            goto done;
        }
    }
    if (status == Completed &&
        SUCCEEDED(IAsyncOperation_SpeechSynthesisStream_GetResults(op, &stream)) && stream)
        error = read_audio(stream, config, cancel, progress) ? NULL :
                L"Cannot play this Windows voice. Check the audio output or try shorter text.";
done:
    if (stream)
        ISpeechSynthesisStream_Release(stream);
    if (info)
        IAsyncInfo_Release(info);
    if (op)
        IAsyncOperation_SpeechSynthesisStream_Release(op);
    if (synth)
        ISpeechSynthesizer_Release(synth);
    if (object)
        IInspectable_Release(object);
    WindowsDeleteString(phrase);
    return error;
}

LPCWSTR winvoice_run(const Speech *config, LPCWSTR text, HANDLE cancel, VoiceList *list,
                     SpeechProgress *progress, LPCWSTR missing) {
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED)))
        return missing;
    LPCWSTR error = missing;
    LPCWSTR className = L"Windows.Media.SpeechSynthesis.SpeechSynthesizer";
    HSTRING cls = NULL;
    IInstalledVoicesStatic *factory = NULL;
    IVectorView_VoiceInformation *voices = NULL;
    UINT32 count = 0;
    if (FAILED(WindowsCreateString(className, lstrlenW(className), &cls)) ||
        FAILED(RoGetActivationFactory(cls, &IID_IInstalledVoicesStatic, (void **)&factory)) ||
        FAILED(IInstalledVoicesStatic_get_AllVoices(factory, &voices)) || !voices ||
        FAILED(IVectorView_VoiceInformation_get_Size(voices, &count)))
        goto done;
    for (UINT32 i = 0; i < count && (!list || list->count < VOICES); i++) {
        if (WaitForSingleObject(cancel, 0) != WAIT_TIMEOUT)
            break;
        IVoiceInformation *voice = NULL;
        if (FAILED(IVectorView_VoiceInformation_GetAt(voices, i, &voice)) || !voice)
            continue;
        Voice item = {0};
        BOOL chosen = FALSE;
        if (voice_name(voice, &item)) {
            if (list) {
                list->items[list->count++] = item;
                error = NULL;
            } else if (!*config->voice.name || !wcscmp(item.name, config->voice.name)) {
                error = speak(cls, voice, config, text, cancel, progress);
                chosen = TRUE;
            }
        }
        IVoiceInformation_Release(voice);
        if (chosen)
            break;
    }
done:
    if (voices)
        IVectorView_VoiceInformation_Release(voices);
    if (factory)
        IInstalledVoicesStatic_Release(factory);
    WindowsDeleteString(cls);
    RoUninitialize();
    return error;
}
