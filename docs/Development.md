# Developing RuBind

Start with the [architecture decision](NativeInput.md), [test card](NativeTesting.md)
and [verification report](NativeReport.md). All release gates apply to the development
branch. The legacy engineering notes below document earlier versions.

## Build the optional Windows layouts

Use Debian 13, Python 3.12 or 3.13, msitools and wixl 0.106, and Zig 0.13.0.
From the repository root in an isolated Python environment with Zig on PATH:

```sh
python -m pip install pefile==2024.8.26 olefile==0.47
python native/build.py
python tests/native_tables.py
python native/package.py
```

The build pins the Microsoft SDK keyboard header and its digest. For an offline
rebuild, provide the matching header at `native/out/kbd.h`. The generator validates
the scan rows and permutations from `src/layout.h`. Zig compiles static type-4
tables with MS preprocessing extensions, then LLD produces a read-execute data
section matching the WDK sample and a relocation section. A split text/data build
failed LoadKeyboardLayout on Windows Server. The PE test reads the resulting DLL
bytes directly. The MSI build fixes timestamps and derives a repeatable package
code. When changing the MSI or its payload, issue a new ProductCode and higher
ProductVersion, update the version checks and keep the UpgradeCode and component
GUIDs stable. Test an actual upgrade before distribution.

Copy the matching `pins.h` into `native/out/` on the Windows build host before
running `src\\build.cmd` and `src\\build.cmd test`. Place `RuBind.msi` next to
the app. Without pins, setup is unavailable and Portable still works. Do not mix
pins or installers across builds. The CI package includes exactly one MSI.

## Runtime boundaries

- `native_setup.h` checks processor architecture, machine MSI ownership, IDs,
  file paths and digests. Maintenance uses Windows Installer with a pinned,
  read-locked local MSI. No custom action, downloaded helper or runtime compiler.
- `portable_input.h` owns the low-level hook. It checks foreground layout on each
  physical event, independent of the UI timer. `native_input.h` observes Windows,
  tracks the previous input language in memory and requests foreground switches.
  Alternate device IDs use the Windows Fxxx convention. Treat this as a runtime
  assumption to recheck on supported client builds. Never identify by Russian
  language alone.
- `input_settings.h` stages engine and highlighting separately from CustomV1.
  New keys InputEngine, NativePreset and Highlight are additive. No automatic
  language-list edits, forced hotkey resets or launch-time elevation.
- Run `tests\\check.cmd` locally. CI additionally runs Windows Installer lifecycle
  tests on throwaway runners, ToUnicodeEx, a focused EDIT window, dialog captures,
  app startup, lookup, Firefox selection, speech and final ZIP inventory tests.
  Do not point the machine-level test fixtures at a personal PC.

---

# RuKeyboard development review

Base [1.3.1](https://github.com/StikiStock/RuKeyboard/releases/tag/1.3.1), a45d308. The eight commits and five stable releases culminate in the hint visibility and toolbar rendering patch. No deployed Pages site, workflow or website branch was present at inspection. Keep this review on the development branch.

## Order and scope

1. Rebuild with Zig 0.13.0 and capture reference images. Keep the single Win32 message loop, no-activate popup, modeless settings resource and embedded font/icons. GDI draws only the dirty region. WinMM synthesizes clicks on demand. A visible, enabled physical mode installs the low-level hook. Both input paths already read the same letter rows and use Unicode injection.
2. Isolate test identity, INI and startup registration. Use the existing cached 4×4 sample grid for Backspace (currently a GDI polygon and pen). Leave the dash and close strokes alone unless a native high-DPI comparison shows uneven weight. Remove the close option throughout. Keep the normal system close path and tray toggle distinct.
3. Build the physical tooltip from a live registration and distinguish US key positions from Windows language. Measure the shortcut badge with the bar font, reserve the theme hit box and center the mode button between them. Compact the shortcut before ellipsis. Use identical coordinates for drawing, hit testing and tips.
4. Address localized defects, then compare captures, exercise input and measure builds. Prototype the website separately. Review the editor and update choices before expanding the executable. Retest on Windows before merging.

## Audit of the base

These are source findings unless a runtime check is explicitly recorded. Risk refers to changing the code.

|Evidence and severity|How to reproduce and impact|Action|Risk / effort|
|---|---|---|---|
|Confirmed, medium|Enable physical mode, hold a mapped key, then hold Ctrl during repeat. A passed-through repeat can be followed by a swallowed key-up because held[] is tested before bypass. A destination can miss the release.|Track whether a down was forwarded until release. Test modifier transitions and focus changes with an event recorder before changing hook semantics.|Medium / medium|
|Confirmed, medium|Put 4161 (Win+A encoding) in ModeKey. Registration ignores the Win flag and requests plain A. Other unsupported high bits are also discarded.|Reject invalid flags, modifiers and out-of-range values before registration.|Low / small|
|Confirmed, low|Press a letter on the physical keyboard immediately after a virtual stress mark, then click stress again within the double-click interval. The hook does not clear accentFocus, so a valid second accent is suppressed.|Clear the guard after successful mapped input.|Low / small|
|Confirmed, low|Hide via shortcut while dragging, keep moving and release. The polling timer can keep moving the hidden window and persist an unintended rectangle.|Cancel drag state and timer on hide.|Low / small|
|Confirmed, low|Start at 150% scaling, compare initial bottom margin with Reset. Placement uses 40 device pixels, reset uses 40 logical pixels.|Scale initial offset consistently.|Low / small|
|Confirmed, low|Remove write permission after launch and Save. Short-circuited profile writes may leave a partially updated profile despite the warning.|Keep the warning. Consider transactional writes only after testing portable and redirected profiles.|Medium / medium|
|Compatibility concern|Move between monitors with different scaling, resize very wide or tall and restart. Drag minimums are DPI-aware but font caps are physical pixels and placement clamps to the work area and 8192×4320. There is no matching fixed drag maximum.|Check label clipping, DWM corners, saved bounds and legibility on real displays before changing limits.|Medium / medium|
|Compatibility concern|Try AltGr, non-US OEM keys, elevated targets, rapid toggling and mixed hardware Shift/Caps. Scan positions can disagree with keycaps and Windows can reject injection.|Document US positions. Keep modifier bypass and test on native layouts.|High / medium|
|Usability preference|Long shortcut names crowd the header. Settings tabs use owner drawing and system controls.|Keep the same hit regions for the right group. Check focus cues, Tab order and truncation with Windows fonts.|Low / small|

The existing tray restoration message and retry timer handle Explorer restart. Check real Explorer, sign-out, startup approval, audio device loss, read-only fallback, duplicate launches, and GDI/USER counts after repeated resizing and Settings cycles on Windows. The keyboard normally leaves Alt+F4 with the focused destination. Never install a global close shortcut. Settings close should cancel its preview.

## Original editor proposal (approved)

Keep one saved Custom arrangement. Multiple names add selection, rename and deletion decisions for a learner who usually practices one mapping. Import/export adds version negotiation and file validation. Revisit profiles if users need different devices or switch study sets. No punctuation editing in this iteration.

```
Settings   Appearance  [Keyboard]  General

 Layout
 [ Standard (ЙЦУКЕН)      v ] [ Customize… ]
 Latin key hints
 [ Phonetic layout only                   v ]
 Physical mode always shows Latin hints.
 [ ] Play key sounds
 Toggle physical keyboard mode
 [ Ctrl + Alt + R             ] [ Clear     ]

 [ Reset defaults ]       [ Save ] [ Cancel ]
```

Keep Customize visible. With Custom selected it reads Edit… . On first use, copy the displayed preset (Standard if Custom was chosen first). Later always open the saved draft and offer explicit preset buttons. Change “Both layouts” to “All layouts”.

```
 Custom layout                                      ×
 Choose two letters to swap.  Selected: й (Q)
 [ё][Й][ц][у][к][е][н][г][ш][щ][з][х][ъ]
    [ф][ы][в][а][п][р][о][л][д][ж][э]
       [я][ч][с][м][и][т][ь][б][ю]
 [Use Standard] [Use Phonetic]   [Undo] [Redo]
                              [Use layout] [Cancel]
```

Use a native owned modal dialog with 33 focusable buttons, fixed Latin position hints, a focus rectangle and selected state independent of color. Include the position and letter in accessible names. Tab between groups, arrows within rows, Space or Enter selects then swaps. Escape clears a selection first. Click twice on the same key to deselect. Drag beyond the Windows threshold optionally highlights a target and commits the same swap on release inside another letter. Dropping outside cancels. Start with click and keyboard support, then add drag if approved. Make preset changes undoable with a bounded 32-step history (about 1.1 KiB of draft data).

Suspend the hook, cancel repetition and disable the normal keyboard while editing. Consume mode toggles and handle hiding/restoring the whole dialog chain together. Editor actions never call press or SendInput. Use layout previews the result as Custom in Settings. Editor Cancel discards its draft. Settings Cancel restores the original mapping and selection. Only Settings Save persists edits. Reset defaults selects Standard and retains the saved Custom mapping.

Store a permutation of Standard row-major letter indexes 00–20 hex in Keyboard/CustomV1 (66 ASCII digits). Read with GetPrivateProfileStringW into a buffer large enough to detect excess characters, validate exact length, range and uniqueness with a 64-bit mask, then decode using the existing lowercase alphabet including ё. Reject malformed or unknown formats, warn and fall back to Standard in memory. Never overwrite bad data on unrelated saves. Require explicit replacement. Write and verify edited data before activating it. Keep the existing Phonetic flag for preset compatibility and add a separate UseCustom flag defaulting to zero. Preserve unknown keys and the profile encoding. This works with ANSI and UTF-16 Windows profiles.

Resolve a single active set of three rows for layout and translatePhysical. Leave scans and hints tied to slots. Keep CharUpperBuffW, modifier bypass and highlighting unchanged. Test all 33×2 cases on each layout plus invalid profiles, Cancel, undo, shortcut collisions and hide/restore. Budget roughly 5–15 KiB of additional executable code and resources, an estimate to verify with stripped Zig builds. No new runtime or idle work.

## Release discovery

Prefer a Settings link to [View latest release](https://github.com/StikiStock/RuKeyboard/releases/latest) opened only on click by ShellExecuteW. The browser handles the proxy, certificates and privacy settings. The user compares versions. Show the installed version from VERSIONINFO. Before adding another consumer, generate manifest and resource values from one release definition. No version changes in this branch.

An integrated check adds parsing, thread lifetime, failure states and network disclosure. The [public latest endpoint](https://docs.github.com/en/rest/releases/releases#get-the-latest-release) worked without authentication. It excludes drafts and prereleases. Latest is a GitHub selection, so compare the tag numerically even on a successful response. The usual [anonymous limit](https://docs.github.com/en/rest/using-the-rest-api/rate-limits-for-the-rest-api) is 60 requests per IP per hour, shared behind NAT.

If approved later, use one user-initiated worker with WinHTTP automatic proxy, default HTTPS checks, redirects disabled, a generic required User-Agent, no credentials or cookies, finite phase timeouts plus cancellation, a bounded response and a real JSON parser. Post only a result to the UI with a dialog generation check. Cancel on close without blocking typing. Accept optional v and three bounded decimal components, ignore valid build metadata, reject prereleases, overflow and malformed tags. Distinguish current/newer, offline, timeout, proxy/TLS, rate limit and invalid response. Never use a returned URL. Offer a separate click on the fixed GitHub URL. GitHub and intermediaries can see request metadata including IP. Estimate several KiB plus parser costs versus a small shell link. The browser link was implemented in milestone 2.

## Original website plan

The public repository is eligible for free project Pages subject to account policies. Keep static files in website/ with relative paths. After design approval deploy just that directory from approved main changes via the official Pages Actions workflow with Pages write and OIDC permissions scoped to deployment. Avoid publishing the existing docs directory or mixing build products into main. A gh-pages branch is feasible but adds synchronization work. A custom domain can be verified and configured separately later. No workflow or deployment change now.

Use real stable captures for the theme switcher. A typing simulator would duplicate layout and modifier logic and could mislead visitors about cross-app input. Start with screenshots and short practice examples. Link to the stable release page so asset renames and release sizes require no edits.

## Development build verification

Zig 0.13.0 on Linux, using the resource compiler and Windows x64 flags from build.cmd. Windows batch execution itself was not tested. The downloaded 1.3.1 EXE matched its published SHA-256. Comparing the rebuild with that EXE showed only three differing bytes within the PE COFF timestamp. The rebuilt image was 158,208 bytes. Development builds measured 157,696 bytes (154 KiB normal) and 156,672 bytes (153 KiB test). No new imported networking library, hooks or persistent timers. Test config and startup names are separate. Global hotkeys remain system-wide, so exit stable before testing.

### Visual comparison at 96 DPI

Before, with the original shortcut-adjacent mode button

![Stable keyboard](review/before.png)

After, with the measured midpoint and sampled Backspace

![Development keyboard](images/light.png)

The button center moved from x=189 to x=296 on this 676×240 render. The shortcut ends at 138 and the theme hit area begins at 455. The 420×164 capture uses a four-modifier shortcut and the Windows theme. [Minimum](review/minimum.png) · [1920×1080](review/large.png) · [144 DPI](review/dpi.png) · [General](review/general.png) · [Custom shortcut](review/customtip.png) · [Cleared shortcut](review/disabledtip.png) · [Active mode](review/on.png)

### Automated checks on Wine 10

- Xvfb pointer and keyboard events went to a separate Win32 WM_CHAR receiver. Its row strings matched all 33 expected letters including ё and Ё for two presets, mouse and physical paths, and lower and upper case (264 positions). Uppercase used virtual Caps or physical Shift. Shift+Enter delivered carriage return with Shift held. Double stress gave one U+0301. A mapped letter between accents allowed both. Ctrl+A passed through. Held Backspace generated repeated deletion.
- Tested dash hide, hotkey restore, second-launch reveal, X with an old close preference still present, clean process exit and preservation of an unrelated INI sentinel. Sent the tray callback directly to check toggling. A Win32 harness toggled Lock position, canceled, reopened, then saved and verified the INI. No obsolete checkbox remained. Inspected disabled, customized and active tooltips. Wine retained stale tooltip text when duplicate tools were added, so the app now checks for an existing tool before updating.
- Captured both presets, physical feedback, handwriting, all six colors across baseline and development, Windows theme selection, minimum and full virtual screen, plus 150% scaling in a separate Wine prefix. This is a single virtual monitor with substitute fonts. The full-screen capture is not an absolute size limit.
- In one warm Wine run, polling for the visible window took 0.188–0.402 seconds across ten starts. A five-second idle sample of the test process accrued two 10 ms CPU ticks and showed 25,140 KiB RSS. These include Wine overhead and exclude helper processes. They are not native resource predictions or evidence of a speedup.
- Chromium checked the static preview under /RuKeyboard/ at 320, 375, 768 and 1280 CSS pixels across light and dark preferences. All images decoded, all six theme choices switched, FAQ opened and no horizontal overflow was detected.

### Still open

Test native Windows 10 and 11 before merging. Prioritize Explorer tray clicks/restart, sign-in and shutdown, modifier release transitions, AltGr, mixed-DPI dragging, size/position locks and snapping, keyboard-only navigation, registered shortcut collisions, read-only and old-profile migration, DWM corners, stress and repeated deletion across focus changes, opacity and system color changes, and GDI/handle counts over repeated sessions. The Wine environment had no usable audio device. Actual sound quality and native timing remain unknown. See milestone 2 for the approved decisions.

## Milestone 2

The [official site](https://stikistock.github.io/RuKeyboard/) uses a website-only gh-pages branch with the root as its Pages source. The stable app screenshots show Bind mode on Phonetic with P held. To deploy a future approved revision, copy only website/ contents to the root of gh-pages. Never commit Windows test builds to that branch.

[Editor](review/editor-final.png) · [Keyboard settings](review/settings-custom.png) · [Custom in physical mode](review/customsaved.png) · [General and version link](review/settings-general.png)

One custom arrangement, 32-step undo/redo, native editor and manual release link are implemented. The version label shares the FileVersion resource string. The application opens a fixed HTTPS address via ShellExecuteW on click. No API requests, network timers or updater were added.

Zig 0.13.0 builds measured 165,376 bytes normal and 164,352 bytes isolated. In Wine 10 a separate Win32 receiver matched 396 letter positions (three layouts × two input paths × two cases × 33). The Custom test reopened a saved mapping with swapped ё/й and ц/у. The mouse, drag and keyboard paths changed the preview. No editor input reached the receiver during the focus-controlled test. Checked Cancel, Save, reopening, the repeat and Shift+Enter paths, and Ctrl+Alt+K hide/restore. Bare Xvfb without a window manager showed stale windows despite the Win32 visibility flags. Adding Xfwm cleared this and the visual hide/restore test passed.

Run the standalone test in tests/layout.c with the command in its header. It exercises old profiles, all placements of ё, malformed lengths and digits, duplicate or out-of-range indexes, preservation of unknown settings and preset switching. No test code ships in the app.

Chromium exercised the static site at 320, 375, 768 and 1280 pixels across light and dark preferences. All 14 publicly served HTML, CSS, JS and image files matched the repository bytes. Browser association handling for the release link still needs a native Windows check, along with the Windows-specific items above.

## Milestone 3

[Editor selection and focus](review/editor-m3.png) · [Live layout comparison](https://stikistock.github.io/RuKeyboard/#compare) · [Comparison capture](review/layout-comparison.png)

Zig 0.13.0 generated a 167,936-byte normal EXE (164 KiB) and a 166,912-byte test EXE (163 KiB). The branch keeps version 1.3.1. No application release was published.

- The hook now tracks which mapped scan codes have sent a real key-down to Windows. Once forwarded, repeats and release follow the same route. A partially delivered Unicode pair gets a key-up retry. The callback test in tests/input.c uses simulated events and stubs, covering modifier transitions in both directions, ignored injected/extended keys and failed or partial SendInput. Compile commands are at the top of each test.
- Settings stages a same-directory INI copy, verifies edited layout data and replaces the file in one rename. Shortcuts can exchange assignments. A Wine test denied delete sharing during the swap. The original bytes and shortcut badge survived, the dialog remained open, and retry after unlocking saved both new shortcuts and retained the unrelated section. Startup changes are rolled back separately on replacement failure. Native Windows registry failure scenarios, network shares and interruption during save still need testing. Immediate tray, drag and palette writes remain independent.
- Wine 10 passed all 396 letter positions again. Checked selection, undo, redo, and saving after keyboard edits. On a 1920×1080 display, dropping the keyboard against the bottom edge left the full 40-pixel title bar reachable. The editor uses native button names for letter, physical position and selection. Check with Narrator, Windows high contrast and mixed scaling before merge.
- One warm five-second Wine idle sample used three 10 ms process CPU ticks. In a separate stress run, each cycle resized twice, opened Settings and the editor, swapped, undid, redid and canceled both windows. After 51 and 102 cycles, RSS was 28,164 and 28,488 KiB respectively, with 14 Linux file descriptors at both readings. Wine returned zero for GDI, USER and process handle counts, so these metrics cannot establish native leak behavior.
- The website compares Standard and Phonetic with stable screenshots of the first letter of привет. Chromium checked switching by arrow keys, themes, FAQ and overflow at 320, 375, 768 and 1280 pixels across light and dark preferences. All 15 public site files matched the website directory after Pages deployment.
