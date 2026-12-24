# Native input verification · 2.1.0-dev.1

**Development build, 24 December 2026.** [Windows checks](https://github.com/StikiStock/RuKeyboard/actions/runs/51599236852)
for [3d2ffc8](https://github.com/StikiStock/RuKeyboard/commit/3d2ffc82fa8eb7ca5c499b13047705a8f2b52805).
The stable v2.0.3 release, main and live Pages have not changed. The unsigned
preview needs interactive Windows 10 and 11 testing before promotion.

## Build and static checks

- Zig 0.13.0 built both Win32 variants and both x64 DLLs. Local and CI builds
  produced identical layout DLLs and MSI. Checked the PE checksums, read-execute
  section, sole ordinal-1 export, absence of imports and startup code, table
  pointers, extended scan codes, keypad, all 264 case/letter combinations,
  punctuation, W/V positions and U+0301. Python checked NFC/NFD representations.
- Verified that the MSI contains only the two expected layout files, six HKLM
  entries and no executable custom actions. Extracted DLL hashes match the inputs.
- The downloaded ZIP passed CRC and SHA-256 checks. All original dictionary,
  voice, runtime and license bytes matched the v2.0.3 ZIP. Only the executable
  and guide changed, and RuBind.msi was added. No INI, words file or fixture MSI.

## Automated Windows runtime checks

On disposable GitHub-hosted Windows Server 2022 x64 runners:

| Scope | Observation |
| --- | --- |
| Installer | Fresh install and removal through the app's MSI calls returned success. Updated a synthetic 0.9.0 MSI, detected a deliberately missing Layout Text, repaired it and checked both file hashes. Layout inventory returned to its original state on removal. |
| Windows keyboard APIs | Both HKLs loaded. MapVirtualKeyEx and ToUnicodeEx matched all 33 positions with Shift, Caps Lock and both, including Ё. Punctuation and immediate U+0301 passed. |
| Win32 editor | Sent two translated marks to a Unicode EDIT control after молоко. The last two code units were U+0301. Backspace reduced the length from eight to seven. This is specific to that control. |
| Foreground | The test posted WM_HOTKEY to RuKeyboardTest while a separate EDIT process held focus. Windows switched to Phonetic and back to English, then back to Persian with the keyboard hidden. No physical chord was generated. |
| Portable | The real callback with stubbed key state and SendInput covered all letter positions, repeats, bypass, failed injection, tray use and switching into a native layout during a hold. Custom permutations round-tripped. |
| User interface | Both variants built. Startup, tray, close, welcome, settings, Cancel and legacy selection passed. [Portable](images/portable-settings.png) and [Native](images/native-settings.png) were captured using the test binary. |
| Learning tools | Selection providers, Firefox fixtures, phonetics, cards, SAPI boundaries, playback controls, both dictionary formats, real Tiny-Voca workers and word offsets passed. All 1,292 resource files matched the clean install. Both voices and both dictionaries were retested from the extracted ZIP. |

The initial split-section DLL failed to load. Rebuilding with the WDK section
layout resolved it. An EDIT fixture also needed its caret moved to the end before
appending accents. ONNX Runtime warned about the Server OS but both voices
completed the checks.

## Idle sample on the same runner

One launch per variant using an existing INI and a visible keyboard, followed
by one second of warm-up and five seconds at idle. The layouts were not yet
installed on this runner. The Native row measures the app with Native selected
and no active feedback. This does not measure held-key latency or active typing.

| Variant | First visible (ms) | Private memory (bytes) | Idle CPU time (ms) |
| --- | ---: | ---: | ---: |
| v2.0.3 | 44 | 2,310,144 | 0.0 |
| Preview · Portable | 41 | 2,342,912 | 0.0 |
| Preview · Native | 33 | 2,281,472 | 0.0 |

Window discovery polls every 15 ms. CPU time has limited resolution and a
zero reading does not imply zero work. These single observations cannot
establish a performance improvement.

## Required client checks

Use the [manual checklist](NativeTesting.md) on both Windows 10 and 11 x64.
Verify the actual taskbar and Win+Space, physical holds and releases, rollover,
modifier shortcuts, visual feedback, browser and messaging text input, raw-input
software, sustained switching and persistence across sign-out. Verify UAC
approval and cancellation under a standard account, real locked-file recovery,
mid-transaction rollback and multiple user accounts. No claim is made for
ARM64, a separate 32-bit layout DLL, protected desktops or all games.
Keep the preview off the stable release channel until these checks pass.

## SHA-256

```text
0120db4e77b6989180736d6af1bc1d1fb4b5cf948ec3a3fa0f7ed7153603324c  RuKeyboard-2.1.0-dev.1-windows-x64.zip
4b6ab303843551305870286b52705f3ffc3f305f692efd4afd4a25c5084511db  RuKeyboard.exe
faf1b050c3aeb9bbebb04622ae3b3c83d5b4c9281024a841ed1491c865b5023e  RuBind.msi
```
