# RuHover and RuSpeak

This branch builds an experimental Windows x64 application. The stable release and
its profile are separate. The original [keyboard guide](Guide.txt) still describes
keyboard controls. Use the build instructions and filenames below for this branch.

## Try it

1. Close the stable keyboard to free Ctrl+Alt+K and Ctrl+Alt+R. Use Zig 0.13.0.
   From the repository root in Windows Command Prompt run the commands below.
2. Open Settings → Dictionary, check **Enable RuHover**, and Save.
   Select **друзьями** in a supporting editor and press **Ctrl+Alt+D**.
   Choose **Example** to reveal the sentence below the controls. This button
   appears only when the current reading has an example and examples are enabled.
   For **замок**, use the arrows to compare readings.
   Select **Pin**, then drag the header to keep the word beside another lookup.
   Each pin retains its own reading and example. New lookups replace unpinned
   cards. Close a pin with × or unpin it to restore automatic dismissal.
   Pins last until you close them, disable RuHover or exit.
   Escape and outside left clicks dismiss unpinned cards on a
   best-effort basis and still reach the foreground application.
3. For manual entry, right-click the keyboard header or tray and choose
   **Enter Russian text…**. Type with the on-screen keyboard or paste text
   yourself. This dialog takes focus. It also works when UI Automation fails.
4. In Settings → Speech choose **Refresh** to list installed Russian voices.
   Entries marked **[WinRT]** use Windows Runtime. Unmarked voices use desktop
   SAPI. **Automatic** tries SAPI first and uses WinRT if no Russian SAPI voice
   is found. Choose a voice, press **Test**, enable **RuSpeak**, then Save. Select a phrase
   and press **Ctrl+Alt+S**. Press again to cancel. Both global shortcuts work
   with the keyboard hidden. Use Ctrl or Alt in custom learning shortcuts.
5. Drag the RuSpeak label to move the playback controls. The status shows
   the current repetition or the upcoming one during the wait. **Pause** and
   **Resume** control speech and the wait between repeats. **Stop** ends the run.
   Choose **Replay** to start again or × to stop and clear the replay text.
   Disable the controller in Speech to discard text after playback.
   Set Plays from 1 to 20 and Pause from 0 to 60000 ms. Voice, speed, volume
   and repeat settings also apply to dictionary playback.

```bat
cd src
build.cmd
copy ..\data\RuKeyboard.dict .
RuKeyboard-Experimental.exe
```

The optional file above is a **16-analysis starter**. Skip the copy if a larger
file is already installed. See [dictionary preparation and attribution](../data/README.md)
for the full OpenRussian build. The keyboard and RuSpeak work without either file.

| Expanded example | Second reading of замок |
| --- | --- |
| ![RuHover in White](images/ruhover.png) | ![RuHover in Dark](images/ruhover-dark.png) |

Screenshots use Wine 10 with a substitute system font. A lemma is the
dictionary form of a word. For example, **друзьями** has the dictionary
form **друг**. When the two differ, the card shows a separate dictionary
form row. Use **Play** beside the form or sentence you want to hear.
Dictionary pronunciation can be turned off separately from the global speech shortcut.

## Testing website selections

Open [the local browser fixture](../tests/browser.html) in a browser from disk.
For a first test, leave the pointer over a highlighted word while pressing the shortcut.
The reader checks the focused element and its ancestors up to the nearest
document. If a browser focuses a hosting pane without a text provider, it can also
check the element at the pointer inside the same foreground window. That path
must pass through a document and back to the original focused container.
The reader retries a missing provider or empty range once after 120 ms.

A provider can omit password metadata on structural nodes such as document,
link and static text. The reader accepts an explicit UI Automation NotSupported
result for these types. Password flags, failed privacy queries and unknown
password state on edit controls still block reading. The enclosing element of
the selected range is checked before requesting text. The app does not simulate
Copy or read the clipboard. If a site does not expose a range, use manual entry.

## Isolation and privacy

Both features start disabled. Settings live beside the EXE in
`RuKeyboard-Experimental.ini`, with a local app data fallback. To import stable
keyboard preferences, copy your INI under this new name before first launch.
The startup registry value, window class and instance mutex are independent.
Avoid running two physical remappers together.

Selection uses a worker with Windows UI Automation only on request. The client
checks focused elements, rejects missing or positive password metadata, verifies
focus again, and requests one text range. The limits are 127 UTF-16 units for
lookup and 8192 for speech. Empty, multi-range and unsupported selections may
return an error. No screen capture, clipboard monitoring, automatic copying,
history, network requests or new global hooks. The Copy button intentionally
replaces the clipboard with the current dictionary entry. Windows clipboard
history and syncing can then apply. Manual paste is handled by the Windows edit
control. Do not select sensitive material. Provider metadata cannot identify
every sensitive field.

Open cards (including pins) and the playback session keep text in memory, along with
in-flight worker buffers. A timed-out UI Automation call can keep a worker busy
until its provider returns. Late results are discarded. Restart the experimental
app if a provider remains stuck. Windows can restrict elevated apps, browsers
and custom editors. Use a trusted local dictionary and trusted offline voices.
RuSpeak sends plain text to the selected installed speech engine. Third-party voice engines
run their own code. No cloud API or bundled speech model is used.

Windows Settings → Time & language → Speech or Language options can install
Russian speech support. Refresh the list after installation. The same voice
may appear through both APIs. The WinRT label does not guarantee a neural
voice. Edge online voices and Narrator-only voices are not included.
WinRT synthesis finishes before playback starts. Repeats reuse the audio in
memory, and Stop cancels synthesis or playback. On older Windows builds
without WinRT rate and volume controls, select a desktop SAPI voice.
If a saved voice is removed, refresh and select Automatic or an available
Russian voice. An English voice is never requested as fallback. Stress marks
are passed through. Engines may ignore them or read both homographs alike.

## Verification

Run `tests\check.cmd` from the repository root. It exercises Win32 cards, simulated speech, WinRT voice discovery, PCM parsing and UI Automation providers, the starter and,
if present at `src\RuKeyboard.dict`, the larger dictionary. For Linux cross-builds
use the two Zig commands in src/build.cmd without the cmd error handler.
Run the resulting x64 binaries with Wine. Development used Debian, Zig 0.13.0,
Wine 10, Xvfb at 1280 × 900, and DejaVu Sans as the Wine Segoe UI replacement.
Wine's text renderer crashed in GPOS shaping with the host's default substitute
font during manual Cyrillic input. The rerun with DejaVu Sans succeeded.

| Wine smoke measurement | Base a45d308 | Both off | Both on, before first use |
| --- | ---: | ---: | ---: |
| EXE bytes | 158,208 | 185,856 | 185,856 |
| Launch to visible window, median of 5 | 220 ms | 179 ms | 211 ms |
| Linux process RSS | 25,268 KiB | 25,636 KiB | 25,628 KiB |
| Idle CPU, single 5 s sample | 0.6% | 0.6% | 0.4% |
| Process threads | 1 | 1 | 1 |

The table describes the initial prototype at b043f7a. The browser update builds to 188,416 bytes. The simulated provider tests passed under Wine. Native browser selection remains unverified.

A warm Wine server was running. Timing used a monotonic clock and X11 window
polling. RSS and CPU are Linux process samples excluding separate Wine services.
The short runs are noisy and cannot establish a startup speedup or predict
native Windows resource use.

The starter is 1,465 bytes. The OpenRussian build is 58,792,586 bytes with
780,160 analyses and 559,433 folded keys. A Wine run averaging 1,000 warm
alternating lookups including file mapping took 0.60 ms per starter lookup
and 0.58 ms per large-file lookup. This excludes UI Automation and rendering.

**Checked under Wine** — standard and phonetic physical typing into Notepad,
handwriting, Latin hints, mouse typing, stress key, held Backspace, hide/show,
six fixed themes, feature settings and INI persistence, conflicting startup
shortcut, missing voice, unsupported selection while hidden, manual lookup,
alternative navigation, pin, example expansion, explicit copy, Escape and normal exit.
The lookup harness covers Cyrillic case, decomposed ё, stress, punctuation,
hyphens, ambiguous forms, empty/mixed/multiword input, invalid and missing files
and unchanged clipboard sequence during lookups. The large-file test also
checks five forms outside the starter.

**Card and speech update** — 193,536 bytes. Under Wine, two pinned cards
survived a third lookup, dragging moved the pins and player, and expanding
and collapsing the example preserved both the window origin and button
position. The automated test of the speech loop uses a simulated voice to
check pause, resume, delay, repeats and cancellation without producing audio.

**Still to verify on Windows 10 and 11** — Wine Notepad's provider returned
unimplemented UI Automation properties and no Russian SAPI voice was installed.
Test successful selection with Notepad, Word, browsers and PDF viewers.
Check refusal on password fields, rapid focus changes, stale provider results,
clipboard preservation with rich contents, and cancellation during startup,
speech, repeat pauses and shutdown. Listen to ё, punctuation, mixed languages
and both stresses of замок, мука and плачу. Check voice switching and removal.
Verify mixed-DPI displays, work area edges, system theme changes, opacity,
DWM corners, physical remapping suspension, sounds, tray recovery, startup,
legacy INI copies, settings rollback and handle counts over repeated sessions.
No native Windows results are claimed.
