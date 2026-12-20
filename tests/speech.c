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
static HRESULT WINAPI no_events(ISpVoice *v, ULONGLONG interest, ULONGLONG queued) {
    return E_NOTIMPL;
}
static HRESULT WINAPI speak(ISpVoice *v, LPCWSTR text, DWORD flags, ULONG *stream) {
    if (!text) {
        assert(flags & SPF_PURGEBEFORESPEAK);
        purges++;
        return S_OK;
    }
    assert((flags & SPF_IS_NOT_XML) && (flags & SPF_ASYNC));
    calls++;
    return S_OK;
}
static HRESULT WINAPI pause_voice(ISpVoice *v) {
    pauses++;
    progress.rateDelta = 2;
    progress.paused = FALSE;
    return S_OK;
}
static HRESULT WINAPI resume_voice(ISpVoice *v) {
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
        progress.paused = TRUE;
        return S_FALSE;
    }
    return S_OK;
}
int main(void) {
    ISpVoiceVtbl methods = {
        .SetRate = rate_voice, .SetInterest = no_events,
        .Speak = speak, .Pause = pause_voice, .Resume = resume_voice, .WaitUntilDone = wait_voice};
    ISpVoice voice = {&methods};
    Speech config = {.repeats = 2, .pause = 100};
    cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(cancel);
    assert(play(&voice, &config, L"Привет", cancel, &progress));
    assert(applied == 2);
    assert(calls == 2 && pauses == 1 && resumes == 1 && held == 2 && delay == 100 && !purges);
    calls = 0;
    progress.rateDelta = 3;
    assert(play(&voice, &config, L"Привет", cancel, &progress));
    assert(progress.deferred && applied == 2);
    calls = 0;
    stopDuringSpeech = TRUE;
    assert(!play(&voice, &config, L"Привет", cancel, &progress));
    assert(calls == 1 && purges == 1);
    CloseHandle(cancel);
    puts("Simulated speech controls passed.");
    return 0;
}
