#pragma once
#include <windows.h>
#define TEXT_LIMIT 8192
typedef struct {
    HWND foreground, focus;
    POINT cursor;
    RECT bounds;
    WCHAR text[TEXT_LIMIT + 1];
} Selection;
void selection_watch(BOOL enabled);
void selection_snapshot(Selection *s);
BOOL selection_current(const Selection *s);
LPCWSTR selection_read(Selection *s, int limit);

BOOL selection_needs_paste(LPCWSTR error);
