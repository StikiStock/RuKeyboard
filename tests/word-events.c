#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <sapi.h>
#include <stdio.h>
#include <wchar.h>

// Use a memory stream so the runner needs neither speakers nor a Russian voice.
#define CHECK(call) do { HRESULT hr = (call); if (FAILED(hr)) { \
    fprintf(stderr, "%s failed: %lx\n", #call, (unsigned long)hr); return 1; } } while (0)
int main(void) {
    CHECK(CoInitialize(NULL));
    ISpVoice *voice = NULL;
    IStream *memory = NULL;
    ISpStream *audio = NULL;
    CHECK(CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_INPROC_SERVER, &IID_ISpVoice, (void **)&voice));
    CHECK(CreateStreamOnHGlobal(NULL, TRUE, &memory));
    CHECK(CoCreateInstance(&CLSID_SpStream, NULL, CLSCTX_INPROC_SERVER, &IID_ISpStream, (void **)&audio));
    WAVEFORMATEX wave = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
    const GUID format = {0xc31adbae,0x527f,0x4ff5,{0xa2,0x30,0xf6,0x2b,0xb6,0x1f,0xf7,0x0c}};
    CHECK(ISpStream_SetBaseStream(audio, memory, &format, &wave));
    CHECK(ISpVoice_SetOutput(voice, (IUnknown *)audio, TRUE));
    CHECK(ISpVoice_SetInterest(voice, SPFEI(SPEI_WORD_BOUNDARY), SPFEI(SPEI_WORD_BOUNDARY)));
    ULONG stream = 0, got;
    CHECK(ISpVoice_Speak(voice, L"One two three.", SPF_ASYNC | SPF_IS_NOT_XML, &stream));
    if (ISpVoice_WaitUntilDone(voice, 15000) != S_OK) return 1;
    SPEVENT event;
    int count = 0, offsets[] = {0, 4, 8}, sizes[] = {3, 3, 5};
    while (ISpVoice_GetEvents(voice, 1, &event, &got) == S_OK && got) {
        if (event.eEventId != SPEI_WORD_BOUNDARY) continue;
        printf("Word %d at %ld length %lu\n", count, (long)event.lParam, (unsigned long)event.wParam);
        if (count >= 3 || event.ulStreamNum != stream || event.lParam != offsets[count] ||
            event.wParam != sizes[count]) return 1;
        count++;
    }
    ISpVoice_Release(voice);
    ISpStream_Release(audio);
    IStream_Release(memory);
    CoUninitialize();
    return count == 3 ? 0 : 1;
}
