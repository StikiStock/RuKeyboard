#include "features.h"
#include "speech.h"
#include "speech_text.h"
#include "selection.h"
#include "russian.h"
#include <commctrl.h>
#include <commdlg.h>

typedef struct {
    int enabled[2];
    WORD key[2];
    WCHAR file[MAX_PATH], fa[MAX_PATH];
    Display display;
    Speech speech;
    BOOL controller, fullText;
} Preferences;
static Preferences active, draft;
static Engine editing, approved;
static Speech neural;
static WCHAR editedFiles[2][MAX_PATH];
static int fileIndex;
static HWND mainWindow;
static LPCWSTR profile;
static WCHAR defaultPath[MAX_PATH], faPath[MAX_PATH];
static int bound[2], pending[2];
static LPCWSTR section[] = {L"Dictionary", L"Speech"};
#define HOT(k) MAKEWORD(k, HOTKEYF_CONTROL | HOTKEYF_ALT)
static Preferences defaults(void) {
    Preferences p = {.key = {HOT('D'), HOT('S')},
                     .display = {TRUE, TRUE, TRUE, FALSE, TRUE, TRUE, .fallback = TRUE},
                     .speech = {.engine = {.hz = 22050}, .volume = 100, .context = TRUE, .fallback = TRUE, .pause = 1500, .repeats = 1},
                     .controller = TRUE, .fullText = TRUE};
    wcscpy(p.file, defaultPath);
    wcscpy(p.fa, faPath);
    return p;
}
static int read_value(int i, LPCWSTR key, int def, int low, int high) {
    int v = (int)GetPrivateProfileIntW(section[i], key, def, profile);
    return v >= low && v <= high ? v : def;
}
static BOOL put(LPCWSTR path, int i, LPCWSTR key, int v) {
    WCHAR s[24];
    wsprintfW(s, L"%d", v);
    return WritePrivateProfileStringW(section[i], key, s, path);
}
static BOOL register_key(int id, WORD k) {
    BYTE f = HIBYTE(k);
    if (!LOBYTE(k) || !(f & (HOTKEYF_CONTROL | HOTKEYF_ALT)) || (f & ~15))
        return FALSE;
    return RegisterHotKey(mainWindow, id,
                          MOD_NOREPEAT | ((f & HOTKEYF_ALT) ? MOD_ALT : 0) |
                              ((f & HOTKEYF_CONTROL) ? MOD_CONTROL : 0) |
                              ((f & HOTKEYF_SHIFT) ? MOD_SHIFT : 0),
                          LOBYTE(k));
}
void features_init(HWND h, LPCWSTR path, LPCWSTR exe) {
    mainWindow = h;
    profile = path;
    words_init(h,path);
    lstrcpynW(defaultPath, exe, MAX_PATH);
    WCHAR *leaf = wcsrchr(defaultPath, L'\\');
    if (!leaf || leaf-defaultPath + 1 + ARRAYSIZE(L"RuKeyboard.dict") > MAX_PATH)
        wcscpy(defaultPath, L".\\RuKeyboard.dict");
    else wcscpy(leaf + 1, L"RuKeyboard.dict");
    wcscpy(faPath, defaultPath);
    WCHAR *name = wcsrchr(faPath, L'\\') + 1;
    if (name-faPath + ARRAYSIZE(L"RuKeyboard.fa.dict") <= MAX_PATH)
        wcscpy(name, L"RuKeyboard.fa.dict");
    else faPath[0] = 0;
    active = defaults();
    for (int i = 0; i < 2; i++) {
        active.enabled[i] = read_value(i, L"Enabled", 0, 0, 1);
        active.key[i] = read_value(i, L"Shortcut", active.key[i], 1, 4095);
        if (active.enabled[i]) {
            int id = 0x3100 + 2 * i;
            if (register_key(id, active.key[i]))
                bound[i] = id;
            else
                MessageBoxW(
                    h, L"Learning shortcut unavailable. Choose a different shortcut in Settings.",
                    section[i], MB_ICONWARNING);
        }
    }
    Display *d = &active.display;
    d->stress = read_value(0, L"ShowStress", 1, 0, 1);
    d->transcription = read_value(0, L"ShowTranscription", 1, 0, 1);
    d->grammar = read_value(0, L"ShowGrammar", 1, 0, 1);
    d->examples = read_value(0, L"ShowExamples", 1, 0, 1);
    d->pinned = read_value(0, L"Pinned", 0, 0, 1);
    d->pronounce = read_value(0, L"Pronounce", 1, 0, 1);
    GetPrivateProfileStringW(section[0], L"File", defaultPath, active.file, MAX_PATH, profile);
    if (!*active.file || !lstrcmpiW(active.file, L"RuKeyboard.dict"))
        wcscpy(active.file, defaultPath);
    GetPrivateProfileStringW(section[0], L"PersianFile", faPath, active.fa, MAX_PATH, profile);
    if (!*active.fa || !lstrcmpiW(active.fa, L"RuKeyboard.fa.dict")) wcscpy(active.fa, faPath);
    d->language = read_value(0, L"Language", LANG_EN, LANG_EN, LANG_BOTH);
    d->fallback = read_value(0, L"EnglishFallback", TRUE, 0, 1);
    d->grammarLanguage = read_value(0, L"GrammarLanguage", FOLLOW_LANGUAGE, 0, FORCE_FA);
    d->exampleLanguage = read_value(0, L"ExampleLanguage", FOLLOW_LANGUAGE, 0, FORCE_FA);
    Speech *s = &active.speech;
    GetPrivateProfileStringW(section[1], L"Voice", L"", s->voice.name, 128, profile);
    if (!wcsncmp(s->voice.name, L"Silero - ", 9) || !wcscmp(s->voice.name, L"Piper - Denis"))
        s->voice.name[0] = 0;
    s->backend = read_value(1, L"Backend", *s->voice.name ? WINDOWS_SAPI : TINY_FEMALE, 0, WINDOWS_SAPI);
    s->pitch = read_value(1, L"Pitch", 0, -6, 6);
    s->context = read_value(1, L"Context", TRUE, 0, 1);
    s->fallback = read_value(1, L"SapiFallback", TRUE, 0, 1);
    Engine *e = &s->engine;
    e->enabled = read_value(1, L"External", 0, 0, 1);
    e->hz = read_value(1, L"SampleRate", 22050, 8000, 96000);
    GetPrivateProfileStringW(section[1], L"Program", L"", e->exe, MAX_PATH, profile);
    // A prefix preserves outer quotes when reading arguments from an INI file.
    WCHAR args[513];
    GetPrivateProfileStringW(section[1], L"Arguments", L"", args, ARRAYSIZE(args), profile);
    if (*args == L':')
        wcscpy(e->args, args + 1);
    s->rate = read_value(1, L"Rate", 0, -10, 10);
    s->volume = read_value(1, L"Volume", 100, 0, 100);
    s->repeats = read_value(1, L"RepeatCount", 1, 1, 20);
    s->pause = read_value(1, L"PauseMs", 1500, 0, 60000);
    active.fullText = read_value(1, L"FullText", 1, 0, 1);
    active.controller = read_value(1, L"ShowController", 1, 0, 1);
    selection_watch(bound[0] || bound[1]);
}

enum Task { LOOKUP, MANUAL, READ, PLAY, LIST, TEST };
typedef struct {
    enum Task task;
    HANDLE thread, cancel;
    DWORD started;
    Preferences prefs;
    Selection selection;
    WCHAR plain[TEXT_LIMIT + 1];
    Results *data;
    VoiceList voices;
    SpeechProgress progress;
    LPCWSTR error;
    BOOL discarded, inlineLookup;
} Job;
// One selection provider and one synthesizer at most. A hung provider cannot
// block Stop, keyboard input, or cause a new worker on every key press.
static Job *reader, *speaker;
static BOOL controller;
// Keep only the most recent seek while the old worker drains.
static struct {
    WCHAR text[TEXT_LIMIT + 1];
} pendingSeek;
static BOOL pausedForLookup;
static void cancel_seek(void) {
    SecureZeroMemory(&pendingSeek, sizeof(pendingSeek));
}
void playback_speed(int rate) {
    active.speech.rate = rate;
    if (!put(profile, 1, L"Rate", rate))
        popup_message(L"Speed changed for this session only. Could not save settings.");
    if (speaker && speaker->task == PLAY && !speaker->discarded)
        InterlockedExchange(&speaker->progress.rateDelta, rate - speaker->prefs.speech.rate);
}
void playback_closed(void) {
    cancel_seek();
    playback_leave();
    controller = FALSE;
}
static DWORD WINAPI run(void *param) {
    Job *job = param;
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) {
        job->error = L"Windows COM unavailable.";
        return 0;
    }
    Selection *s = &job->selection;
    if (job->task == READ || job->task == LOOKUP || job->task == MANUAL) {
        if (job->task != MANUAL)
            job->error = selection_read(s, job->task == LOOKUP ? 127 : TEXT_LIMIT);
        if (!job->error && !russian_text(s->text))
            job->error = L"Select Russian text first.";
        if (!job->error && job->task != READ &&
            WaitForSingleObject(job->cancel, 0) == WAIT_TIMEOUT) {
            job->data = calloc(1, sizeof(Results));
            Display *d = &job->prefs.display;
            BOOL useFA = d->language != LANG_EN || d->grammarLanguage == FORCE_FA ||
                         d->exampleLanguage == FORCE_FA;
            LPCWSTR file = useFA ? job->prefs.fa : job->prefs.file;
            if (!useFA && !lstrcmpiW(file, defaultPath) &&
                GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES &&
                GetFileAttributesW(job->prefs.fa) != INVALID_FILE_ATTRIBUTES)
                file = job->prefs.fa;
            job->error = job->data ? dictionary_lookup(file, s->text, job->data) : L"Out of memory.";
            if (useFA && job->data && ((!job->error && !job->data->multilingual) ||
                GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES))
                job->error = L"Choose RuKeyboard.fa.dict in Dictionary settings to use Persian.";
        }
    } else
        job->error = speech_run(&job->prefs.speech, s->text, job->cancel,
                                job->task == LIST ? &job->voices : NULL, &job->progress);
    CoUninitialize();
    return 0;
}
static void release(Job *j) {
    if (j->thread)
        CloseHandle(j->thread);
    if (j->cancel)
        CloseHandle(j->cancel);
    free(j->data);
    SecureZeroMemory(j, sizeof(*j));
    free(j);
}
static void cancel(Job *j) {
    if (j) {
        j->discarded = TRUE;
        SetEvent(j->cancel);
    }
}
static void start(enum Task task, LPCWSTR text, Preferences prefs) {
    Job **slot = task == LOOKUP || task == MANUAL || task == READ ? &reader : &speaker;
    if (*slot) {
        popup_message(L"Still busy. Try again shortly.");
        return;
    }
    // A voice preview must never silently demonstrate the fallback voice.
    if (task == TEST) prefs.speech.fallback = FALSE;
    Engine *e = &prefs.speech.engine;
    if ((task == PLAY || task == TEST) && e->enabled &&
        (!approved.enabled || wcscmp(approved.exe, e->exe) || wcscmp(approved.args, e->args))) {
        WCHAR msg[1024];
        wsprintfW(msg, L"Allow this program to receive RuSpeak text this session?\n\n%ls\n%ls\n\n"
                       L"Only allow a program and arguments you trust. It may send text online.",
                  e->exe, e->args);
        if (MessageBoxW(GetActiveWindow(), msg, L"External speech", MB_YESNO | MB_DEFBUTTON2 |
                        MB_ICONWARNING) != IDYES || *slot)
            return;
        approved = *e;
    }
    Job *j = calloc(1, sizeof(*j));
    if (!j)
        return;
    j->task = task;
    j->prefs = prefs;
    j->started = GetTickCount();
    if (task == MANUAL)
        GetCursorPos(&j->selection.cursor);
    if (text)
        lstrcpynW(j->selection.text, text, TEXT_LIMIT + 1);
    else if (slot == &reader)
        selection_snapshot(&j->selection);
    if (task == PLAY) {
        wcscpy(j->plain, j->selection.text);
        prepare_speech_text(j->plain);
    }
    j->cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (j->cancel)
        j->thread = CreateThread(NULL, 0, run, j, 0, NULL);
    if (!j->thread) {
        release(j);
        popup_message(L"Could not start worker.");
        return;
    }
    *slot = j;
    SetTimer(mainWindow, LEARN_TIMER, 30, NULL);
}
static void update_player(Job *j) {
    if (!controller || !j || j->task != PLAY || j->discarded)
        return;
    int pass = InterlockedCompareExchange(&j->progress.pass, 0, 0);
    BOOL paused = InterlockedCompareExchange(&j->progress.paused, 0, 0);
    BOOL applied = InterlockedCompareExchange(&j->progress.pauseApplied, 0, 0);
    PlayerState state = paused     ? (applied ? PLAYER_PAUSED : PLAYER_PAUSING)
                        : pass < 0 ? PLAYER_WAITING
                        : pass     ? PLAYER_SPEAKING
                                   : PLAYER_STARTING;
    popup_player(NULL, state, abs(pass), j->prefs.speech.repeats);
    DWORD range = InterlockedCompareExchange(&j->progress.word, 0, 0);
    popup_deferred(InterlockedCompareExchange(&j->progress.deferred, 0, 0));
    // The worker owns the final word, including any progress during Pausing.
    popup_word(j->plain, LOWORD(range), HIWORD(range));
}
static void play_pending(void) {
    if (speaker || !pendingSeek.text[0])
        return;
    Preferences prefs = active;
    prefs.speech.repeats = 1;
    start(PLAY, pendingSeek.text, prefs);
    if (!speaker)
        popup_player(NULL, PLAYER_FAILED, 0, 1);
    cancel_seek();
}
void playback_seek(LPCWSTR text, UINT begin, UINT end) {
    if (!controller || begin >= end || end > wcslen(text) || (speaker && speaker->task != PLAY))
        return;
    cancel(speaker);
    playback_leave();
    cancel_seek();
    wmemcpy(pendingSeek.text, text + begin, end - begin);
    popup_player(NULL, PLAYER_STARTING, 0, 1);
    play_pending();
}
BOOL playback_lookup(LPCWSTR word) {
    if (!active.enabled[0] || reader || !controller)
        return FALSE;
    start(MANUAL, word, active);
    if (!reader)
        return FALSE;
    reader->inlineLookup = TRUE;
    return TRUE;
}
void playback_leave(void) {
    if (reader && reader->inlineLookup)
        cancel(reader);
    if (pausedForLookup && speaker && !speaker->discarded && speaker->task == PLAY)
        InterlockedExchange(&speaker->progress.paused, 0);
    pausedForLookup = FALSE;
}
void playback_pause(void) {
    pausedForLookup = FALSE;
    if (speaker && speaker->task == PLAY && !speaker->discarded) {
        InterlockedXor(&speaker->progress.paused, 1);
        update_player(speaker);
    }
}
void playback_stop(void) {
    cancel_seek();
    // Never resume an auto-paused voice just before cancelling it.
    pausedForLookup = FALSE;
    playback_leave();
    if (reader && reader->task == READ)
        cancel(reader);
    if (speaker && speaker->task != LIST) {
        cancel(speaker);
        if (controller && speaker->task == PLAY)
            popup_player(NULL, PLAYER_STOPPING, 0, 0);
    }
}
void pronounce(LPCWSTR text) {
    if (speaker) {
        playback_stop();
        return;
    }
    start(PLAY, text, active);
    if (speaker && controller)
        popup_player(text, PLAYER_STARTING, 0, active.speech.repeats);
}
BOOL features_key(WPARAM key, BOOL recording) {
    if (key < 0x3100 || key > 0x3103)
        return FALSE;
    if (recording)
        return TRUE;
    if (key == bound[0])
        start(LOOKUP, NULL, active);
    if (key == bound[1]) {
        if ((reader && reader->task == READ) || speaker)
            playback_stop();
        else
            start(READ, NULL, active);
    }
    return TRUE;
}
static void add_voice(HWND h, LPCWSTR name) {
    SendDlgItemMessageW(h, 322, CB_ADDSTRING, 0, (LPARAM)name);
}
static void voices(HWND h, VoiceList *list) {
    WCHAR old[128] = {0};
    if (SendDlgItemMessageW(h, 322, CB_GETCURSEL, 0, 0) > 0)
        GetDlgItemTextW(h, 322, old, 128);
    SendDlgItemMessageW(h, 322, CB_RESETCONTENT, 0, 0);
    add_voice(h, L"SAPI voice — Automatic");
    int selected = 0;
    for (int i = 0; i < list->count; i++) {
        add_voice(h, list->items[i].name);
        if (!wcscmp(old, list->items[i].name))
            selected = i + 1;
    }
    if (*old && !selected) {
        add_voice(h, old);
        selected = list->count + 1;
    }
    SendDlgItemMessageW(h, 322, CB_SETCURSEL, selected, 0);
}
static void read_aloud(LPCWSTR text) {
    if (speaker) {
        playback_stop();
        return;
    }
    popup_neural(!active.speech.engine.enabled && active.speech.backend != WINDOWS_SAPI && tiny_available());
    controller = active.controller;
    if (controller)
        popup_options(active.fullText, active.speech.rate);
    pronounce(text);
}
static void enter_text(enum Task requested);
static void complete(Job **slot, HWND dialog) {
    Job *j = *slot;
    if (!j)
        return;
    if (WaitForSingleObject(j->thread, 0) != WAIT_OBJECT_0) {
        if (slot == &reader && (GetTickCount() - j->started) > 3500 && !j->discarded) {
            cancel(j);
            popup_message(L"Selection provider timed out.");
            SetTimer(mainWindow, LEARN_TIMER, 1000, NULL);
        }
        return;
    }
    *slot = NULL;
    Selection *s = &j->selection;
    if (slot == &speaker && controller && j->task == PLAY && !pendingSeek.text[0]) {
        PlayerState state = j->discarded ? PLAYER_STOPPED : j->error ? PLAYER_FAILED : PLAYER_FINISHED;
        popup_player(NULL, state, 0, 0);
    }
    if (!j->discarded && j->inlineLookup) {
        if (controller && !j->error && j->data) {
            if (speaker && speaker->task == PLAY && !speaker->discarded &&
                !InterlockedExchange(&speaker->progress.paused, 1))
                pausedForLookup = TRUE;
            popup_inline(j->data, s->text, s->cursor, active.display);
            j->data = NULL;
        }
    } else if (!j->discarded &&
        (slot != &reader || j->task == MANUAL || !s->focus || selection_current(s))) {
        if (j->error) {
            if (slot == &reader && selection_needs_paste(j->error) && selection_current(s))
                enter_text(j->task);
            else
                popup_message(j->error);
        } else if (j->task == LIST) {
            if (dialog)
                voices(dialog, &j->voices);
        } else if (j->task == READ) {
            read_aloud(s->text);
        } else if (j->task == LOOKUP || j->task == MANUAL) {
            BOOL use = !IsRectEmpty(&s->bounds);
            POINT p = use ? (POINT){s->bounds.left, s->bounds.bottom} : s->cursor;
            popup_result(j->data, s->text, p, use ? s->bounds.top : p.y, active.display);
            j->data = NULL;
        }
    }
    release(j);
}
void features_tick(HWND dialog) {
    complete(&speaker, dialog);
    play_pending();
    update_player(speaker);
    complete(&reader, dialog);
    if (!reader && !speaker)
        KillTimer(mainWindow, LEARN_TIMER);
}
void features_shutdown(void) {
    selection_watch(FALSE);
    playback_closed();
    cancel(reader);
    cancel(speaker);
    // Closing an inline card can still consult the active lookup and voice.
    popup_close();
    for (int i = 0; i < 2; i++) {
        if (bound[i])
            UnregisterHotKey(mainWindow, bound[i]);
        Job *j = i ? speaker : reader;
        if (j && WaitForSingleObject(j->thread, 150) == WAIT_OBJECT_0)
            release(j);
    }
    reader = speaker = NULL;
}
static void slider(HWND h, int id, int lo, int hi, int value) {
    SendDlgItemMessageW(h, id, TBM_SETRANGE, TRUE, MAKELPARAM(lo, hi));
    SendDlgItemMessageW(h, id, TBM_SETPOS, TRUE, value);
}
static int selected(HWND h, int id) {
    int index = (int)SendDlgItemMessageW(h, id, CB_GETCURSEL, 0, 0);
    return index < 0 ? 0 : index;
}
static void choices3(HWND h, int id, int value, LPCWSTR a, LPCWSTR b, LPCWSTR c) {
    SendDlgItemMessageW(h, id, CB_RESETCONTENT, 0, 0);
    SendDlgItemMessageW(h, id, CB_ADDSTRING, 0, (LPARAM)a);
    SendDlgItemMessageW(h, id, CB_ADDSTRING, 0, (LPARAM)b);
    SendDlgItemMessageW(h, id, CB_ADDSTRING, 0, (LPARAM)c);
    SendDlgItemMessageW(h, id, CB_SETCURSEL, value, 0);
}
static void select_pack(HWND h) {
    GetDlgItemTextW(h, 302, editedFiles[fileIndex], MAX_PATH);
    fileIndex = selected(h, 313) != LANG_EN || selected(h, 315) == FORCE_FA || selected(h, 316) == FORCE_FA;
    SetDlgItemTextW(h, 302, editedFiles[fileIndex]);
    EnableWindow(GetDlgItem(h, 314), selected(h, 313) == LANG_FA);
}
static void engine_state(HWND h) {
    EnableWindow(GetDlgItem(h, 337), !editing.enabled);
    BOOL sapi = !editing.enabled && (selected(h, 337) == WINDOWS_SAPI || neural.fallback);
    EnableWindow(GetDlgItem(h, 322), sapi);
    EnableWindow(GetDlgItem(h, 323), sapi);
    SetDlgItemTextW(h, 335, editing.enabled ? L"External..." : L"Advanced...");
}
void features_dialog(HWND h, BOOL reset) {
    Preferences p = reset ? defaults() : active;
    neural = p.speech;
    editing = p.speech.engine;
    BOOL ready = tiny_available();
    choices3(h, 337, p.speech.backend,
        ready ? L"Tiny-Voca — Female" : L"Tiny-Voca — Female (missing)",
        ready ? L"Tiny-Voca — Male" : L"Tiny-Voca — Male (missing)", L"Windows SAPI");
    choices3(h, 313, p.display.language, L"English", L"فارسی", L"فارسی + English");
    choices3(h, 315, p.display.grammarLanguage, L"Follow dictionary", L"English", L"فارسی");
    choices3(h, 316, p.display.exampleLanguage, L"Follow dictionary", L"English", L"فارسی");
    CheckDlgButton(h, 314, p.display.fallback);
    wcscpy(editedFiles[1], p.fa);
    fileIndex = 0;
    engine_state(h);
    CheckDlgButton(h, 300, p.enabled[0]);
    CheckDlgButton(h, 320, p.enabled[1]);
    SendDlgItemMessageW(h, 301, HKM_SETHOTKEY, p.key[0], 0);
    SendDlgItemMessageW(h, 321, HKM_SETHOTKEY, p.key[1], 0);
    SetDlgItemTextW(h, 302, p.file);
    select_pack(h);
    SendDlgItemMessageW(h, 302, EM_SETLIMITTEXT, MAX_PATH - 1, 0);
    CheckDlgButton(h, 304, p.display.stress);
    CheckDlgButton(h, 312, p.display.transcription);
    CheckDlgButton(h, 305, p.display.grammar);
    CheckDlgButton(h, 306, p.display.examples);
    CheckDlgButton(h, 308, p.display.pinned);
    CheckDlgButton(h, 309, p.display.pronounce);
    SendDlgItemMessageW(h, 322, CB_RESETCONTENT, 0, 0);
    add_voice(h, L"SAPI voice — Automatic");
    if (*p.speech.voice.name)
        add_voice(h, p.speech.voice.name);
    SendDlgItemMessageW(h, 322, CB_SETCURSEL, !!*p.speech.voice.name, 0);
    slider(h, 325, -10, 10, p.speech.rate);
    slider(h, 326, 0, 100, p.speech.volume);
    SetDlgItemInt(h, 327, p.speech.repeats, FALSE);
    SetDlgItemInt(h, 328, p.speech.pause, FALSE);
    CheckDlgButton(h, 329, p.controller);
    CheckDlgButton(h, 336, p.fullText);
    EnableWindow(GetDlgItem(h, 336), p.controller);
}
static BOOL read_dialog(HWND h) {
    draft = active;
    draft.enabled[0] = IsDlgButtonChecked(h, 300);
    draft.enabled[1] = IsDlgButtonChecked(h, 320);
    draft.key[0] = SendDlgItemMessageW(h, 301, HKM_GETHOTKEY, 0, 0);
    draft.key[1] = SendDlgItemMessageW(h, 321, HKM_GETHOTKEY, 0, 0);
    select_pack(h);
    wcscpy(draft.file, editedFiles[0]);
    wcscpy(draft.fa, *editedFiles[1] ? editedFiles[1] : faPath);
    if (!*draft.file)
        wcscpy(draft.file, defaultPath);
    draft.display = (Display){IsDlgButtonChecked(h, 304), IsDlgButtonChecked(h, 305),
                              IsDlgButtonChecked(h, 306),
                              IsDlgButtonChecked(h, 308), IsDlgButtonChecked(h, 309),
                              IsDlgButtonChecked(h, 312)};
    draft.display.language = selected(h, 313);
    draft.display.fallback = IsDlgButtonChecked(h, 314);
    draft.display.grammarLanguage = selected(h, 315);
    draft.display.exampleLanguage = selected(h, 316);
    Speech *s = &draft.speech;
    s->backend = selected(h, 337);
    s->pitch = neural.pitch;
    s->context = neural.context;
    s->fallback = neural.fallback;
    s->engine = editing;
    s->voice.name[0] = 0;
    if (SendDlgItemMessageW(h, 322, CB_GETCURSEL, 0, 0) > 0)
        GetDlgItemTextW(h, 322, s->voice.name, 128);
    s->rate = SendDlgItemMessageW(h, 325, TBM_GETPOS, 0, 0);
    s->volume = SendDlgItemMessageW(h, 326, TBM_GETPOS, 0, 0);
    BOOL ok;
    s->repeats = GetDlgItemInt(h, 327, &ok, FALSE);
    if (ok && s->repeats >= 1 && s->repeats <= 20) {
        s->pause = GetDlgItemInt(h, 328, &ok, FALSE);
        if (ok && s->pause >= 0 && s->pause <= 60000) {
            draft.fullText = IsDlgButtonChecked(h, 336);
            draft.controller = IsDlgButtonChecked(h, 329);
            return TRUE;
        }
    }
    MessageBoxW(h, L"Choose 1–20 plays and a pause of 0–60000 ms.", L"Speech", MB_ICONWARNING);
    return FALSE;
}
static void browse(HWND h, int field, LPCWSTR filter) {
    WCHAR path[MAX_PATH] = {0};
    OPENFILENAMEW of = {sizeof(of)};
    of.hwndOwner = h;
    of.lpstrFilter = filter;
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    // Do not pull the file picker into the keyboard-only startup path.
    HMODULE module = LoadLibraryExW(L"comdlg32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    typedef BOOL(WINAPI * Picker)(LPOPENFILENAMEW);
    Picker picker = module ? (Picker)GetProcAddress(module, "GetOpenFileNameW") : NULL;
    if (picker && picker(&of))
        SetDlgItemTextW(h, field, path);
    if (module)
        FreeLibrary(module);
}
static INT_PTR CALLBACK advanced(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        CheckDlgButton(h, 401, editing.enabled);
        CheckDlgButton(h, 410, neural.context);
        CheckDlgButton(h, 411, neural.fallback);
        slider(h, 413, -6, 6, neural.pitch);
        SendDlgItemMessageW(h, 402, EM_SETLIMITTEXT, MAX_PATH - 1, 0);
        SendDlgItemMessageW(h, 404, EM_SETLIMITTEXT, ARRAYSIZE(editing.args) - 1, 0);
        SetDlgItemTextW(h, 402, editing.exe);
        SetDlgItemTextW(h, 404, editing.args);
        SetDlgItemInt(h, 405, editing.hz, FALSE);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    switch (LOWORD(wp)) {
    case 403:
        browse(h, 402, L"Programs\0*.exe\0");
        return TRUE;
    case IDOK: {
        Engine e = {0};
        e.enabled = IsDlgButtonChecked(h, 401);
        GetDlgItemTextW(h, 402, e.exe, MAX_PATH);
        GetDlgItemTextW(h, 404, e.args, ARRAYSIZE(e.args));
        e.hz = GetDlgItemInt(h, 405, NULL, FALSE);
        if (e.enabled && !engine_valid(&e)) {
            MessageBoxW(h, L"Choose a local EXE and enter a sample rate from 8000 to 96000 Hz.",
                        L"Advanced speech", MB_ICONWARNING);
            return TRUE;
        }
        neural.context = IsDlgButtonChecked(h, 410);
        neural.fallback = IsDlgButtonChecked(h, 411);
        neural.pitch = SendDlgItemMessageW(h, 413, TBM_GETPOS, 0, 0);
        editing = e;
        EndDialog(h, IDOK);
        return TRUE;
    }
    case IDCANCEL:
        EndDialog(h, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}
void features_command(HWND h, int id) {
    if (id == 337) engine_state(h);
    if (id == 313 || id == 315 || id == 316) select_pack(h);
    if (id == 303)
        browse(h, 302, L"RuKeyboard dictionary\0*.dict\0");
    if (id == 335 && DialogBoxW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(104), h, advanced) == IDOK)
        engine_state(h);
    if (id == 323)
        start(LIST, NULL, active);
    if (id == 324) {
        if (speaker)
            playback_stop();
        else if (read_dialog(h)) {
            draft.speech.repeats = 1;
            start(TEST, L"Привет! Я изучаю русский язык.", draft);
        }
    }
}
void features_rollback(void) {
    for (int i = 0; i < 2; i++)
        if (pending[i] && pending[i] != bound[i])
            UnregisterHotKey(mainWindow, pending[i]);
    ZeroMemory(pending, sizeof(pending));
}
BOOL features_prepare(HWND h, WORD keyboard, WORD physical) {
    if (!read_dialog(h))
        return FALSE;
    for (int i = 0; i < 2; i++)
        if (draft.enabled[i]) {
            WORD k = draft.key[i] & ~0x800;
            if (!k || k == (keyboard & ~0x800) || k == (physical & ~0x800) ||
                (i && draft.enabled[0] && k == (draft.key[0] & ~0x800)))
                goto fail;
            if (bound[i] && k == (active.key[i] & ~0x800))
                pending[i] = bound[i];
            else {
                int id = 0x3100 + i * 2;
                if (id == bound[i])
                    id++;
                if (!register_key(id, k))
                    goto fail;
                pending[i] = id;
            }
        }
    return TRUE;
fail:
    features_rollback();
    MessageBoxW(h, L"Choose distinct available learning shortcuts with Ctrl or Alt.", L"RuKeyboard",
                MB_ICONWARNING);
    return FALSE;
}
// Win32 profile APIs otherwise replace Cyrillic with '?' on ANSI systems.
// Upgrade only the staged copy, and only if a new text setting needs Unicode.
static BOOL prepareEncoding(LPCWSTR path) {
    LPCWSTR values[] = {draft.file, draft.fa, draft.speech.voice.name,
                        draft.speech.engine.exe, draft.speech.engine.args};
    BOOL unicode = FALSE;
    for (int i = 0; i < ARRAYSIZE(values); i++)
        for (LPCWSTR p = values[i]; *p; p++)
            if (*p > 127)
                unicode = TRUE;
    if (!unicode)
        return TRUE;
    HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    DWORD n = GetFileSize(file, NULL), got;
    BOOL ok = FALSE;
    if (n && n <= 4 * 1024 * 1024) {
        char *bytes = malloc(n);
        WCHAR *wide = malloc((n + 1) * sizeof(WCHAR));
        if (bytes && wide && ReadFile(file, bytes, n, &got, NULL) && got == n) {
            if (n >= 2 && !memcmp(bytes, "\xff\xfe", 2))
                ok = TRUE;
            else {
                int skip = n >= 3 && !memcmp(bytes, "\xef\xbb\xbf", 3) ? 3 : 0;
                int chars = MultiByteToWideChar(skip ? CP_UTF8 : CP_ACP, MB_ERR_INVALID_CHARS,
                                                bytes + skip, n - skip, wide + 1, n);
                wide[0] = 0xfeff;
                DWORD size = (chars + 1) * sizeof(WCHAR);
                ok = chars && SetFilePointer(file, 0, NULL, FILE_BEGIN) == 0 &&
                     WriteFile(file, wide, size, &got, NULL) && got == size && SetEndOfFile(file);
            }
        }
        free(bytes);
        free(wide);
    }
    CloseHandle(file);
    return ok;
}
BOOL features_stage(LPCWSTR path) {
    if (!prepareEncoding(path))
        return FALSE;
    BOOL ok = TRUE;
    for (int i = 0; i < 2; i++) {
        ok &= put(path, i, L"Enabled", draft.enabled[i]);
        ok &= put(path, i, L"Shortcut", draft.key[i]);
    }
    Display d = draft.display;
    Speech s = draft.speech;
    WCHAR args[513] = L":";
    wcscat(args, s.engine.args);
    return ok &&
           WritePrivateProfileStringW(
               section[0], L"File",
               !lstrcmpiW(draft.file, defaultPath) ? L"RuKeyboard.dict" : draft.file, path) &&
           WritePrivateProfileStringW(section[0], L"PersianFile",
               !lstrcmpiW(draft.fa, faPath) ? L"RuKeyboard.fa.dict" : draft.fa, path) &&
           put(path, 0, L"Language", d.language) &&
           put(path, 0, L"GrammarLanguage", d.grammarLanguage) &&
           put(path, 0, L"ExampleLanguage", d.exampleLanguage) &&
           put(path, 0, L"EnglishFallback", d.fallback) &&
           put(path, 1, L"Backend", s.backend) && put(path, 1, L"Pitch", s.pitch) &&
           put(path, 1, L"Context", s.context) && put(path, 1, L"SapiFallback", s.fallback) &&
           put(path, 0, L"ShowStress", d.stress) && put(path, 0, L"ShowGrammar", d.grammar) &&
           put(path, 0, L"ShowTranscription", d.transcription) &&
           put(path, 0, L"ShowExamples", d.examples) &&
           put(path, 0, L"Pinned", d.pinned) && put(path, 0, L"Pronounce", d.pronounce) &&
           WritePrivateProfileStringW(section[1], L"Voice", s.voice.name, path) &&
           put(path, 1, L"External", 0) &&
           WritePrivateProfileStringW(section[1], L"Program", s.engine.exe, path) &&
           WritePrivateProfileStringW(section[1], L"Arguments", args, path) &&
           put(path, 1, L"SampleRate", s.engine.hz) && put(path, 1, L"External", s.engine.enabled) &&
           put(path, 1, L"Rate", s.rate) && put(path, 1, L"Volume", s.volume) &&
           put(path, 1, L"RepeatCount", s.repeats) && put(path, 1, L"PauseMs", s.pause) &&
           put(path, 1, L"ShowController", draft.controller) &&
           put(path, 1, L"FullText", draft.fullText);
}

void features_commit(void) {
    playback_closed();
    cancel(reader);
    cancel(speaker);
    // A pin owns a snapshot of its pack, so never re-label a different pack.
    BOOL keep = draft.enabled[0] && active.display.language == draft.display.language &&
                active.display.grammarLanguage == draft.display.grammarLanguage &&
                active.display.exampleLanguage == draft.display.exampleLanguage &&
                !wcscmp(active.file, draft.file) && !wcscmp(active.fa, draft.fa);
    popup_settings(keep, draft.display);
    controller = FALSE;
    active = draft;
    for (int i = 0; i < 2; i++) {
        if (bound[i] && bound[i] != pending[i])
            UnregisterHotKey(mainWindow, bound[i]);
        bound[i] = pending[i];
        pending[i] = 0;
    }
    selection_watch(bound[0] || bound[1]);
    if (!active.speech.engine.enabled)
        approved.enabled = FALSE;
}

void features_menu(HMENU menu) {
    if (active.enabled[0] || active.enabled[1])
        AppendMenuW(menu, MF_STRING, 9, L"Enter Russian text…");
    if (speaker && speaker->task != LIST)
        AppendMenuW(menu, MF_STRING, 10, L"Stop speech");
}
static enum Task paste_request;
static INT_PTR CALLBACK manual(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(h, DWLP_USER, lp);
        SendDlgItemMessageW(h, 401, EM_SETLIMITTEXT, TEXT_LIMIT, 0);
        EnableWindow(GetDlgItem(h, IDOK), active.enabled[0]);
        EnableWindow(GetDlgItem(h, 402), active.enabled[1]);
        RECT box;
        GetWindowRect(h, &box);
        POINT p;
        GetCursorPos(&p);
        MONITORINFO m = {sizeof(m)};
        GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &m);
        int width = box.right - box.left, height = box.bottom - box.top;
        SetWindowPos(h, NULL, (m.rcWork.left + m.rcWork.right - width) / 2,
                     (m.rcWork.top + m.rcWork.bottom - height) / 2, 0, 0,
                     SWP_NOZORDER | SWP_NOSIZE);
        if (paste_request != MANUAL) {
            SetWindowTextW(h, paste_request == READ ? L"RuSpeak — Paste selection" : L"RuHover — Paste selection");
            SetDlgItemTextW(h, 400, L"Selection unavailable. Paste with Ctrl+V or type.");
        }
        if (!active.enabled[0] || paste_request == READ)
            SendMessageW(h, DM_SETDEFID, 402, 0);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    WORD id = LOWORD(wp);
    if (id == IDCANCEL) {
        EndDialog(h, 0);
        return TRUE;
    }
    if (id == 403) {
        SendDlgItemMessageW(h, 401, WM_PASTE, 0, 0);
        SetFocus(GetDlgItem(h, 401));
        return TRUE;
    }
    if ((id == IDOK && active.enabled[0]) || (id == 402 && active.enabled[1])) {
        WCHAR *text = (WCHAR *)GetWindowLongPtrW(h, DWLP_USER);
        GetDlgItemTextW(h, 401, text, TEXT_LIMIT + 1);
        if (!russian_text(text) || (id == IDOK && wcslen(text) > 127)) {
            SetDlgItemTextW(h, 400,
                            id == IDOK ? L"Enter one Russian word." : L"Enter Russian text.");
            return TRUE;
        }
        EndDialog(h, id);
        return TRUE;
    }
    return FALSE;
}
static BOOL entering;
static void enter_text(enum Task requested) {
    if (entering)
        return;
    entering = TRUE;
    paste_request = requested;
    WCHAR text[TEXT_LIMIT + 1] = {0};
    INT_PTR id =
        DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(105), NULL, manual, (LPARAM)text);
    entering = FALSE;
    if (id == IDOK && active.enabled[0])
        start(MANUAL, text, active);
    if (id == 402 && active.enabled[1])
        read_aloud(text);
    SecureZeroMemory(text, sizeof(text));
}

void features_manual(void) {
    enter_text(MANUAL);
}

void vocabulary(HWND owner) { words_open(owner,active.display); }
