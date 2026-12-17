#include "../src/winvoice.c"
#include <assert.h>
#include <stdio.h>

int main(void) {
    assert(russian(L"ru") && russian(L"RU-ru"));
    assert(!russian(NULL) && !russian(L"rus") && !russian(L"en-RU"));
    BYTE wave[] = {
        'R','I','F','F',48,0,0,0,'W','A','V','E',
        'J','U','N','K',1,0,0,0,42,0,
        'f','m','t',' ',16,0,0,0,1,0,1,0,0x80,0x3e,0,0,0,0x7d,0,0,2,0,16,0,
        'd','a','t','a',2,0,0,0,0,0
    };
    WAVEFORMATEX fmt = {0};
    WAVEHDR audio = {0};
    assert(parse_wave(wave, sizeof(wave), &fmt, &audio));
    assert(audio.lpData == (LPSTR)wave + 54 && audio.dwBufferLength == 2);
    assert(fmt.nSamplesPerSec == 16000);
    for (DWORD i = 0; i < sizeof(wave); i++)
        assert(!parse_wave(wave, i, &fmt, &audio));
    wave[50] = 1; // partial frame
    assert(!parse_wave(wave, sizeof(wave), &fmt, &audio));
    wave[50] = 2;
    wave[30] = 3; // float
    assert(!parse_wave(wave, sizeof(wave), &fmt, &audio));
    wave[30] = 1;
    memset(wave + 16, 255, 4);
    assert(!parse_wave(wave, sizeof(wave), &fmt, &audio));

    assert(SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED)));
    HANDLE cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    assert(cancel);
    Speech config = {0};
    VoiceList list = {0};
    SpeechProgress progress = {0};
    LPCWSTR error = speech_run(&config, NULL, cancel, &list, &progress);
    assert((error == NULL) == (list.count > 0) && list.count <= VOICES);
    wcscpy(config.voice.name, WINRT_PREFIX L"Missing test voice");
    assert(speech_run(&config, L"Тест", cancel, NULL, &progress));
    assert(!progress.pass);
    SetEvent(cancel);
    assert(!speech_wait(&config, cancel, &progress, 1));
    CloseHandle(cancel);
    CoUninitialize();
    printf("WinRT checks passed (%d installed Russian voices).\n", list.count);
    return 0;
}
