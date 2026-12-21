#pragma once
#include "dictionary.h"

enum { SNAP_DISTANCE = 10 }; // Logical pixels at 96 DPI.
typedef struct {
    LPCWSTR name;
    COLORREF base, ink, line, hover, selected, accent;
} Palette;
enum { LANG_EN, LANG_FA, LANG_BOTH };
enum { FOLLOW_LANGUAGE, FORCE_EN, FORCE_FA };
typedef struct {
    BOOL stress, grammar, examples, pinned, pronounce, transcription;
    int language, grammarLanguage, exampleLanguage;
    BOOL fallback;
} Display;
const Palette *palette(void);
UINT window_dpi(HWND h);
void shape(HWND h);
void pronounce(LPCWSTR text);
void playback_stop(void);
void playback_closed(void);
void popup_refresh(void);
void popup_close(void);
void popup_message(LPCWSTR msg);
void popup_result(Results *data, LPCWSTR input, POINT point, LONG top, Display settings);
typedef enum {
    PLAYER_STARTING,
    PLAYER_SPEAKING,
    PLAYER_WAITING,
    PLAYER_PAUSING,
    PLAYER_PAUSED,
    PLAYER_STOPPING,
    PLAYER_STOPPED,
    PLAYER_FINISHED,
    PLAYER_FAILED
} PlayerState;
void playback_pause(void);
void playback_speed(int rate);
void playback_seek(LPCWSTR text, UINT begin, UINT end);
BOOL playback_lookup(LPCWSTR word);
void playback_leave(void);
void popup_deferred(BOOL deferred);
void popup_inline(Results *data, LPCWSTR word, POINT cursor, Display settings);
void popup_options(BOOL fullText, int rate);
void popup_settings(BOOL enabled, Display settings);
void popup_player(LPCWSTR text, PlayerState state, int pass, int total);

void popup_word(LPCWSTR text, UINT offset, UINT length);
void popup_neural(BOOL enabled);
#define OPEN_WORDS (WM_APP + 43)
void words_init(HWND owner,LPCWSTR path);
void words_open(HWND owner, Display d);
