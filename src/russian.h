#pragma once
#include <windows.h>
BOOL russian_text(LPCWSTR text);
BOOL russian_word(LPCWSTR text, WCHAR word[128], char key[384]);
void unstress(WCHAR *s);
