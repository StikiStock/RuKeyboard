# RuHover and RuSpeak

These optional tools are part of the Windows x64 source build. The
[keyboard guide](Guide.txt) covers Bind mode, layouts and shortcuts.

## Offline speech

The standard edition defaults to **Tiny-Voca — Female** on a fresh profile and
after a reset. Existing named Windows SAPI voice preferences survive upgrades.
Switch between both neural voices and Windows SAPI under **Settings → Speech**.
A trusted external program, when enabled, overrides this choice.

The app starts the bundled worker on demand. It passes text over local pipes,
receives PCM audio and word offsets, and checks playback position to update the
highlight. Changing speed regenerates speech from the current word. Short
lookups can reuse cached audio in memory. The worker exits after two minutes
of inactivity. Stop cancels playback and discards pending synthesis.

The **Advanced** dialog includes pitch, contextual stress and Windows fallback.
With fallback enabled, a missing pack or startup failure can use an installed
Russian SAPI voice. Refresh lists those voices. Test with **за́мок** and
**замо́к**. Neural pronunciation and timing are estimates.

## External speech programs

For a compatible local engine, open **Settings → Speech → Advanced**.
Enable the external program, browse to its EXE, enter its fixed arguments and
sample rate, then click **OK → Test**. Review the executable and arguments
before allowing text to be sent. Click **Save** to keep the settings.
To return to the selected voice, open **Advanced**, clear the checkbox, click **OK** and
**Save**. The second voice list and Refresh apply only to SAPI.

The program runs with your permissions and receives the selected text. It can
save or transmit that text. Only use trusted programs and arguments. RuSpeak
asks for confirmation on first use each session and when the command changes.
Arguments are stored in the keyboard INI. Do not enter credentials.

### Program interface

- RuSpeak starts the EXE directly in its own folder once per request. Use
  double quotes around argument paths containing spaces. No shell is involved.
- Read one UTF-8 line from standard input followed by EOF. Control characters
  in the selection are converted to spaces.
- Write only signed 16-bit little-endian mono PCM to standard output at the
  configured rate (8000–96000 Hz). Use binary mode. No WAV header or logging.
  Standard error is discarded. Exit with code zero on success.
- Audio must be under 32 MiB and generation must finish within 120 seconds.
  Playback starts after synthesis. Repeats reuse the audio. Rate changes pitch.
  The external process exits after each request, so model loading time may recur.

For the previous Denis pack, browse to `Piper\piper.exe`, enter
`-m ru_RU-denis-medium.onnx --output_raw` and use **22050 Hz**.
Other models need their own arguments and sample rates. A library or model
file alone, including Silero, needs an adapter implementing this interface.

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
4. In Settings → Speech choose Tiny-Voca or Windows SAPI. Test a voice, enable **RuSpeak**, then Save. Select a phrase
   and press **Ctrl+Alt+S**. Press again to cancel. Both global shortcuts work
   with the keyboard hidden. Use Ctrl or Alt in custom learning shortcuts.
5. Drag the RuSpeak label to move the playback controls. The status shows
   the current repetition or the upcoming one during the wait. Tiny-Voca and SAPI voices
   with word events show the current word. Other voices show a text preview. **Pause** and
   **Resume** control speech and the wait between repeats. **Stop** ends the run.
   Choose **Replay** to start again or × to stop and clear the replay text.
   Disable the controller in Speech to discard text after playback.
   Set Plays from 1 to 20 and Pause from 0 to 60000 ms. Voice, speed, volume
   and repeat settings also apply to dictionary playback.

```bat
cd src
build.cmd
copy ..\data\RuKeyboard.dict .
RuKeyboard.exe
```

The optional file above is a **17-analysis starter**. Skip the copy if a larger
file is already installed. See [dictionary preparation and attribution](../data/README.md)
for the full OpenRussian build. The keyboard and RuSpeak work without either file.

| Expanded example | Second reading of замок |
| --- | --- |
| ![RuHover in Mist](images/friends-mist.png) | ![RuHover in Dark](images/lock-dark.png) |

The previews above use the Windows renderer. A lemma is the
dictionary form of a word. For example, **друзьями** has the dictionary
form **друг**. When the two differ, the card shows a separate dictionary
form row. Use **Play** beside the form or sentence you want to hear.
Dictionary pronunciation can be turned off separately from the global speech shortcut.

## Testing website selections

Open [the local browser fixture](../tests/browser.html) in a browser from disk.
For a first test, leave the pointer over a highlighted word while pressing the shortcut.
The reader checks the focused element and its ancestors up to the nearest
document. If a focused container has no provider or reports an empty
selection, the reader can also check the element under the pointer. The
element must belong to the same foreground window and lead back to the
focused container through the document. The reader retries after 120 ms
and gives Firefox one more attempt after another 250 ms.

A provider can omit password metadata on structural nodes such as document,
link and static text. The reader accepts an explicit UI Automation NotSupported
result for these types. Password flags, failed privacy queries and unknown
password state on edit controls still block reading. The enclosing element of
the selected range is checked before requesting text. The app does not simulate
Copy or automatically read the clipboard. If a site does not expose a range,
type in the fallback dialog or click **Paste** to insert text you copied.

## Isolation and privacy

Both features start disabled. The regular build uses the existing
`RuKeyboard.ini` beside the EXE, with a local app data fallback. It leaves
`RuKeyboard-Experimental.ini` untouched. Select your preferred voices and
dictionary again if you previously used the experimental branch.
For an isolated build use `build.cmd test` and run `RuKeyboardTest.exe`.
It uses `RuKeyboardTest.ini` and a separate startup registration.
Exit other copies first to avoid shortcut conflicts.

While either learning shortcut is registered, a Windows foreground event
hook checks the active window class. For Firefox, a worker connects to the
window through UI Automation so accessibility can start before you select
text. This step requests no text. Disabling both shortcuts removes the hook.

Only a shortcut requests the selection. The client
checks focused elements, rejects missing or positive password metadata, verifies
focus again, and requests one text range. The limits are 127 UTF-16 units for
lookup and 8192 for speech. Empty, multi-range and unsupported selections may
return an error. The selection reader does not monitor the clipboard or send text
online. Vocabulary can save a local dictionary snapshot when you click the
star or opt in to recent lookups. The unencrypted file sits beside the INI.
Opening Downloads does not start a network request. Checking or installing
a pack contacts GitHub without including lookup or speech text. **Copy** replaces the clipboard
with the dictionary entry. **Copy [ ]** copies just the bracketed transcription. Windows clipboard
history and syncing can then apply. Manual paste is handled by the Windows edit
control. Do not select sensitive material. Provider metadata cannot identify
every sensitive field.

Open cards (including pins) and the playback session keep text in memory, along with
in-flight worker buffers. A timed-out UI Automation call can keep a worker busy
until its provider returns. Late results are discarded. Restart the
app if a provider remains stuck. Windows can restrict elevated apps, browsers
and custom editors. Use a trusted local dictionary and trusted offline voices.
Desktop voices receive plain text through SAPI. Third-party voice engines
run their own code. The Lite archive omits the neural model.

Windows Settings → Time & language → Speech or Language options can install
Russian speech support. Some Windows voices are visible only to modern speech
APIs. If a saved voice is removed, refresh and select Automatic or an available
Russian voice. An English voice is never requested as fallback. SAPI receives text without
combining stress marks and can read both homographs alike.

## Verification

Run `tests\check.cmd` from the repository root. It exercises Win32 cards, simulated speech and UI Automation providers, the starter and,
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
