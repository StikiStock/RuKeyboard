// Exercise the SAPI loop with a scripted voice. No installed voice or audio is needed.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include "../src/speech.h"
static SpeechProgress progress;
static int calls, pauses, resumes, purges, delay, held;
static BOOL stopDuringSpeech;

static DWORD fake_wait(HANDLE cancel, DWORD ms) {
    if (progress.pass == -2) {
        if (!held) {
            progress.paused = TRUE;
            held = 1;
        } else if (progress.paused) {
            progress.paused = FALSE;
            held++;
        } else
            delay += ms;
        if (held == 1)
            delay += ms;
    }
    return WaitForSingleObject(cancel, 0);
}
#define WaitForSingleObject fake_wait
#include "../src/speech.c"
#undef WaitForSingleObject

static HANDLE cancel;
static int applied;
static HRESULT WINAPI rate_voice(ISpVoice *v, long rate) {
    if (rate == 3) return E_NOTIMPL;
    applied = rate;
    return S_OK;
}
static int boundary;
static HRESULT WINAPI track(ISpVoice *v, ULONGLONG interest, ULONGLONG queued) {
    return S_OK;
}
static HRESULT WINAPI events(ISpVoice *v, ULONG count, SPEVENT *event, ULONG *got) {
    if (!boundary) return S_FALSE;
    *event = (SPEVENT){.eEventId = SPEI_WORD_BOUNDARY, .lParam = boundary-1, .wParam = 2};
    *got = 1;
    boundary = 0;
    return S_OK;
}
static HRESULT WINAPI speak(ISpVoice *v, LPCWSTR text, DWORD flags, ULONG *stream) {
    if (!text) {
        assert(flags & SPF_PURGEBEFORESPEAK);
        purges++;
        return S_OK;
    }
    assert((flags & SPF_IS_NOT_XML) && (flags & SPF_ASYNC));
    if (!pauses) boundary = 1;
    calls++;
    return S_OK;
}
static HRESULT WINAPI pause_voice(ISpVoice *v) {
    assert(progress.word == MAKELONG(0, 2));
    pauses++;
    progress.rateDelta = 2;
    progress.paused = FALSE;
    return S_OK;
}
static HRESULT WINAPI resume_voice(ISpVoice *v) {
    assert(progress.word == MAKELONG(0, 2) && boundary == 4);
    resumes++;
    return S_OK;
}
static HRESULT WINAPI wait_voice(ISpVoice *v, ULONG ms) {
    assert(progress.pass == calls);
    if (stopDuringSpeech) {
        SetEvent(cancel);
        return S_FALSE;
    }
    if (!pauses) {
        boundary = 4; // The following word is already queued when Pause is pressed.
        progress.paused = TRUE;
        return S_FALSE;
    }
    if (resumes && calls == 1 && progress.rateDelta == 2)
        assert(progress.word == MAKELONG(3, 2));
    return S_OK;
}
static SPAUDIOSTATE state;
static BOOL stopOnPause;
static HRESULT WINAPI status_audio(ISpAudio *a, SPAUDIOSTATUS *status) {
    status->State = state;
    return S_OK;
}
static HRESULT WINAPI set_audio(ISpAudio *a, SPAUDIOSTATE next, ULONGLONG reserved) {
    assert(!reserved);
    if (next == SPAS_PAUSE) {
        assert(state == SPAS_RUN && progress.word == MAKELONG(0, 2));
        ++pauses;
        if (stopOnPause)
            SetEvent(cancel);
        else
            progress.paused = FALSE;
    } else if (next == SPAS_RUN) {
        assert(state == SPAS_PAUSE && progress.pauseApplied && boundary == 4);
        ++resumes;
    } else {
        assert(next == SPAS_STOP);
    }
    state = next;
    return S_OK;
}
int main(void) {
    ISpVoiceVtbl methods = {
        .SetRate = rate_voice, .SetInterest = track, .GetEvents = events,
        .Speak = speak, .Pause = pause_voice, .Resume = resume_voice, .WaitUntilDone = wait_voice};
    ISpVoice voice = {&methods};
    Speech config = {.repeats = 2, .pause = 100};
    cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(cancel);
    assert(play(&voice, NULL, &config, L"да да", cancel, &progress));
    assert(applied == 2);
    assert(calls == 2 && pauses == 1 && resumes == 1 && held == 2 && delay == 100 && !purges);
    calls = 0;
    progress.rateDelta = 3;
    assert(play(&voice, NULL, &config, L"Привет", cancel, &progress));
    assert(progress.deferred && applied == 2);
    calls = 0;
    stopDuringSpeech = TRUE;
    assert(!play(&voice, NULL, &config, L"Привет", cancel, &progress));
    assert(calls == 1 && purges == 1);
    ISpAudioVtbl audioMethods = {.GetStatus = status_audio, .SetState = set_audio};
    ISpAudio audio = {&audioMethods};
    config.repeats = 1;
    for (int i = 0; i < 3; i++) {
        ResetEvent(cancel);
        calls = pauses = resumes = purges = 0;
        ZeroMemory(&progress, sizeof(progress));
        state = SPAS_RUN;
        stopDuringSpeech = i == 1;
        stopOnPause = i == 2;
        BOOL ok = play(&voice, &audio, &config, L"да да", cancel, &progress);
        if (!i) {
            assert(ok && state == SPAS_RUN && pauses == 1 && resumes == 1);
            assert(!progress.pauseApplied && progress.word == MAKELONG(3, 2));
        } else {
            assert(!ok && state == SPAS_STOP && purges == 1 && !resumes);
        }
    }
    if (!tiny_available()) {
        ResetEvent(cancel);
        ZeroMemory(&progress, sizeof(progress));
        config.backend = TINY_FEMALE;
        config.fallback = FALSE;
        LPCWSTR problem = speech_run(&config, L"Привет", cancel, NULL, &progress);
        assert(problem && wcsstr(problem, L"TinyVoca") && !progress.pass);
    }
    CloseHandle(cancel);
    puts("Simulated speech controls passed.");
    return 0;
}
