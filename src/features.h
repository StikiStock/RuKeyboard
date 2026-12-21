#pragma once
#include "popup.h"
#define LEARN_TIMER 71
void features_init(HWND h, LPCWSTR path, LPCWSTR exe);
void features_dialog(HWND h, BOOL reset);
void features_command(HWND h, int id);
BOOL features_prepare(HWND h, WORD keyboard, WORD physical);
void features_rollback(void);
BOOL features_stage(LPCWSTR path);
void features_commit(void);
BOOL features_key(WPARAM key, BOOL recording);
void features_tick(HWND dialog);
void features_shutdown(void);
void features_menu(HMENU menu);
void features_manual(void);
void vocabulary(HWND owner);
