// The packaged worker, real pipes, and a deterministic waveOut device clock.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <windows.h>
#include <mmsystem.h>
#include "../src/speech.h"
static DWORD samples, limit, writes, resets, pauses, restarts;
static BOOL frozen, stopTest;
static WAVEHDR *buffer;
static SpeechProgress p;
static HANDLE cancel;
static MMRESULT submit(WAVEHDR *wave) {
    buffer = wave;
    limit = wave->dwBufferLength / 2;
    samples = 0;
    writes++;
    assert(limit > 1000);
    return 0;
}
static MMRESULT clock_position(MMTIME *clock) {
    assert(!frozen);
    clock->u.sample = samples += 1000;
    if (p.word && !pauses) p.paused = TRUE;
    if (stopTest && p.word) SetEvent(cancel);
    if (samples >= limit) buffer->dwFlags |= WHDR_DONE;
    return 0;
}
static MMRESULT freeze(void) {
    pauses++;
    frozen = TRUE;
    p.paused = FALSE;
    return 0;
}
#define waveOutOpen(d,...) (*(d)=(HWAVEOUT)1,0)
#define waveOutPrepareHeader(...) 0
#define waveOutWrite(dev,hdr,size) submit(hdr)
#define waveOutGetPosition(dev,pos,size) clock_position(pos)
#define waveOutPause(dev) freeze()
#define waveOutRestart(dev) (frozen=FALSE, restarts++, 0)
#define waveOutReset(...) (resets++)
#define waveOutUnprepareHeader(...) 0
#define waveOutClose(...) 0
#include "../src/external.c"

int main(void) {
    cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    Speech config = {.volume=90,.context=TRUE,.repeats=1};
    assert(cancel && tiny_available());
    LPCWSTR s = L"Уро́к. Я гуля́ю с друзья́ми.";
    assert(tiny_run(&config, s, cancel, &p));
    assert(writes==2 && resets==2 && pauses==1 && restarts==1);
    assert(LOWORD(p.word)==16 && HIWORD(p.word)==8);
    assert(tiny.process);
    p = (SpeechProgress){0};
    stopTest = TRUE;
    assert(!tiny_run(&config, s, cancel, &p));
    assert(writes==3 && resets==3 && !tiny.process);
    CloseHandle(cancel);
    puts("Timed neural playback, pause, resume and stop passed.");
}
