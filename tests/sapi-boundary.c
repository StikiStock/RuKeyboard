#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <sapi.h>
#include <stdio.h>

int main(void) {
    if (FAILED(CoInitialize(NULL)))
        return 1;
    ISpVoice *voice = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_INPROC_SERVER,
                                  &IID_ISpVoice, (void **)&voice);
    SPEVENTENUM event = (SPEVENTENUM)0;
    if (SUCCEEDED(hr)) {
        ISpVoice_GetAlertBoundary(voice, &event);
        printf("Default SAPI boundary %d\n", (int)event);
        hr = ISpVoice_SetAlertBoundary(voice, SPEI_WORD_BOUNDARY);
        if (SUCCEEDED(hr))
            hr = ISpVoice_GetAlertBoundary(voice, &event);
        ISpVoice_Release(voice);
    }
    CoUninitialize();
    printf("Requested word boundary %d, received %d, HRESULT %lx\n",
           (int)SPEI_WORD_BOUNDARY, (int)event, (unsigned long)hr);
    return FAILED(hr) || event != SPEI_WORD_BOUNDARY;
}
