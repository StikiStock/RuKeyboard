<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="src/logo.svg">
    <img src="docs/images/logo-light.svg" width="64" height="64" alt="">
  </picture>
  <h1>RuKeyboard</h1>
  <p><strong>Type, understand and hear Russian.</strong></p>
  <p>Windows 10 and 11 x64 · RuBind · RuHover · RuSpeak</p>
  <p>
    <strong><a href="https://github.com/StikiStock/RuKeyboard/releases/latest/download/RuKeyboard-windows-x64.zip">Download stable v2.0.3 for Windows x64</a></strong>
  </p>
  <p><a href="#rubind">RuBind</a> &nbsp; · &nbsp; <a href="#ruhover">RuHover</a> &nbsp; · &nbsp; <a href="#ruspeak">RuSpeak</a> &nbsp; · &nbsp; <a href="#themes-and-handwriting">Themes</a></p>
</div>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/bind-dusk.png">
    <img src="docs/images/bind-mist.png" width="704" alt="RuBind on the Standard layout. The F key lights up as you type а.">
  </picture>
</p>

> **Development preview.** The stable download above uses Portable input. This branch adds two optional Windows keyboards. See the [test checklist](docs/NativeTesting.md) and [design decision](docs/NativeInput.md) before trying the unsigned preview.

## Get started

1. Download **RuKeyboard-windows-x64.zip** using the button above.
2. Right-click the ZIP, choose **Extract All** and pick a folder you can write to, such as Documents.
3. Open the extracted folder and double-click **RuKeyboard.exe**. Keep the **TinyVoca** folder beside it. Both dictionaries, both Russian voices and their runtime are included.

Click in your editor, then click a Cyrillic letter on the floating keyboard to type it at the cursor. Speech starts on demand. Typing, lookup and speech work offline from the first launch.

On a fresh install, **Launch on startup** and **Minimize to tray on close** are enabled. RuKeyboard starts in the tray at Windows sign-in. Click the tray icon to reopen it or right-click and choose **Exit** to quit. Change either setting in **Settings → General**. Upgrades keep your preferences.

### First launch

1. **Dictionary** — Choose English, فارسی or both. Both dictionaries are ready to use. To save your last 100 lookups on this device, enable history.
2. **Speech** — Choose a voice and click **Listen**. Tiny-Voca Female is selected by default.
3. **Shortcuts** — Choose your tools, review startup and tray settings, then click **Finish**. Portable starts off. In the preview, you can open Native setup after Finish. Opening setup makes no system changes.

**Skip setup** keeps the original preferences. To run it again, right-click the tray icon or keyboard header and choose **Welcome setup**. Existing users can open it the same way.

### Dictionaries and repairs

Choose English, Persian or both in **Settings → Dictionary**. Use **Settings → General → Downloads** only to restore missing or damaged files.

Downloads use Windows PowerShell and contact GitHub on request. RuKeyboard verifies each archive against a SHA-256 value built into the app. **Check version** compares the saved installation record with this version’s pack. A manually installed dictionary may show an unknown version and still work.

**Upgrading?** Exit from the tray and extract the whole ZIP into the existing folder. Keep your settings and vocabulary. Back up any modified dictionaries first, since the ZIP now contains both default files.

| Feature | Shortcut | To get started |
| :--- | :--- | :--- |
| **RuBind** | <kbd>Ctrl+Alt+R</kbd> | Focus a text field. |
| **RuHover** | <kbd>Ctrl+Alt+D</kbd> | Enable under **Dictionary**. Select a word. |
| **RuSpeak** | <kbd>Ctrl+Alt+S</kbd> | Enable under **Speech**. Select a passage. |

These are the default shortcuts. Click the gear to open Settings and **Save** to keep changes. RuHover and RuSpeak work even when the keyboard is hidden.

## RuBind

Choose **Settings → Keyboard → Input engine**. Both modes use the same Russian letter positions. Click the floating keys in either mode, even when physical typing is off.

| | Native Windows input · Preview | Portable input |
| --- | --- | --- |
| Setup | Administrator approval once, then add a keyboard in Windows | Ready without installation |
| Switch | Win+Space or the taskbar. Ctrl+Alt+R requests a switch in the focused app | Ctrl+Alt+R toggles translation |
| After exiting | Windows keeps the selected layout | Translation stops |
| Layouts | Standard and Phonetic | Both presets plus the Custom editor |
| Held keys | Windows handles key-down, repeat and release | Mapped letters are sent as Unicode text |

**Set up Native.** Verify your unsigned test ZIP. Extract all files, keeping `RuBind.msi` next to the executable. Select **Native Windows input → Install** and approve both layouts. Open **Language settings → Russian → Language options → Add a keyboard**. Choose **Russian (RuBind Standard)** or **Russian (RuBind Phonetic)**. Select your preferred shortcut layout in RuKeyboard and **Save**. Use **Win+Space** to start typing. Some apps ignore layout text or decline switch requests.

<p align="center">
  <img src="docs/images/native-settings.png" width="46%" alt="Native settings with the Windows setup controls">
  <img src="docs/images/portable-settings.png" width="46%" alt="Portable settings with the custom editor and tray option">
</p>

**Try привет** (*hello*) on a US QWERTY keyboard.

| Layout | Keys for привет | Keys for замок |
| :--- | :--- | :--- |
| Standard · ЙЦУКЕН | `ghbdtn` | `pfvjr` |
| Phonetic · QWERTY | `priwet` | `zamok` |

Choose your layout in **Settings → Keyboard**. On Phonetic, <kbd>W</kbd> gives **в** and <kbd>V</kbd> gives **ж**. For a custom layout, choose Portable, then **Customize**, swap letters by clicking or dragging, then choose **Use layout → Save**.

**Mark the stress** by pressing <kbd>&#92;</kbd> immediately after a vowel, as in **молоко́**. On screen, click **Ударение** instead.

In Native, tap the stress key once. Holding it can repeat the mark. Use **Win+Space** to leave Russian even after closing the app. In Portable, press **Ctrl+Alt+R** again to stop translating. Switch Windows away from its RuBind keyboards before using Portable.

### Type with the keyboard hidden

Native works while hidden. For Portable, enable **Settings → Keyboard → Keep RuBind active in tray** and click **Save**. Hide the keyboard with **Ctrl+Alt+K**. Press **Ctrl+Alt+R** to switch Russian typing on or off without reopening the window. The tray menu shows whether RuBind is active.

## RuHover

Choose **Settings → Dictionary → فارسی** for Persian, **فارسی + English** to compare both languages, or **English**. Set grammar and example translations separately or let them follow the dictionary. **Copy فارسی** copies only the Persian meaning. This learner edition has partial coverage and includes automatic matches. Clear **English fallback** in Persian mode to hide English when a translation is missing.

برای فعال کردن فرهنگ روسی به فارسی، در تنظیمات بخش Dictionary، گزینهٔ Enable RuHover را فعال کنید، زبان فارسی را انتخاب کنید و Save را بزنید. یک واژهٔ روسی را انتخاب کنید و Ctrl+Alt+D را فشار دهید.

| Russian | فارسی | English |
| --- | --- | --- |
| уро́к | درس | lesson |
| за́мок | قلعه | castle |
| замо́к | قفل | lock |

**One spelling, two meanings.** Select **замок**, press **Ctrl+Alt+D** and use the arrows to compare **за́мок** (*castle*) with **замо́к** (*lock*).

<p align="center">
  <img src="docs/images/castle-white.png" width="350" alt="Reading 1 of 2. За́мок means castle.">
  <img src="docs/images/lock-dark.png" width="350" alt="Reading 2 of 2. Замо́к means lock.">
</p>

The brackets show an approximate pronunciation in Cyrillic. Try **язык** to see **язы́к [й’изы́к]**. Click **Copy [ ]** beside the reading to copy just `[й’изы́к]`, including brackets and stress. **Copy** at the bottom still copies the dictionary entry. Toggle the extra line with **Settings → Dictionary → Show transcription**.

<details>
<summary><strong>Try an inflected word</strong> · Why does друзьями lead to друг?</summary>

Select **друзья́ми** in **Я гуля́ю с друзья́ми** (*I’m walking with friends*). The card shows the form you selected, its dictionary entry **друг** (*friend*), and the grammar that connects them. Here, **друзья́ми** is the instrumental plural.

<p align="center">
  <img src="docs/images/friends-mist.png" width="356" alt="Pinned card showing друзья́ми, the dictionary form друг, and the example Я гуля́ю с друзья́ми.">
</p>

Shortcut lookups appear by the selected word, falling back to the cursor if the app cannot report its position. Hovering in RuSpeak opens the definition beside the pointer, even over pinned windows.

Use **Pin** to keep a card beside the next lookup. Drag pinned cards by their title bars to snap them together or to a pinned RuSpeak panel. Choose **Example** when available, or **Play** beside the word, dictionary form or sentence to hear it.

</details>

### Vocabulary

Click **☆** on a word card to keep the current reading. For example, save **за́мок** and **замо́к** separately. Click **★** again to remove a bookmark.

Click **Words** on the card or choose **Vocabulary** in the tray menu or **Settings → General**. Search by spelling, meaning or example. Check **Starred only** for bookmarks or clear it for recent lookups. Double-click a reading to open a pinned card with stress, transcription, grammar and examples where available. Click **Play** to listen when pronunciation is enabled.

History starts off. **Keep my last 100 lookups** records direct lookups on this device, excluding automatic RuSpeak hovers. Turn it off to pause recording. **Clear history** keeps bookmarks. The local file beside the INI holds up to 1,000 bookmarks and the recent readings. It stores snapshots, so reviewing works after removing a pack.

## RuSpeak

Select **Я гуля́ю с друзья́ми.** (*I’m walking with friends.*) and press **Ctrl+Alt+S**. The bar shows the full selection and follows each word when the voice supplies timing. For a compact bar, turn off **Show full text and highlight the current word** in **Settings → Speech**.

| To… | In the playback bar |
| :--- | :--- |
| Read from a word | Click it. **Previous** and **Next** jump to sentence starts. **Repeat** plays just the current sentence once. |
| Look up a Russian word | Enable RuHover and hover over the word. A definition pauses playback. Move away to resume. A passage you paused yourself stays paused. |
| Review earlier lines | Scroll or drag the scrollbar. Click **Follow** to return to the spoken word. Change type size with **A− / A+** or drag the bottom-right corner to resize. |
| Change speed | **Slower** and **Faster** save your preference. Click the speed label to return to **Normal**. If the driver rejects a live change, try **Replay**. |
| Keep reading while taking notes | Click **Pin**. Otherwise clicking outside closes the bar. **Esc** or **×** stops playback and clears the passage even when pinned. |
| Pause and resume | **Pause** requests an audio pause. **Pausing…** changes to **Paused** when the playback worker confirms it. Some voices finish a word first. |
| Start over | **Stop** keeps the passage for **Replay**. The speech shortcut also stops active playback. |

For listening practice, open **Settings → Speech**, choose **Tiny-Voca — Female** (default), **Tiny-Voca — Male** or **Windows SAPI** and click **Test**. Set **Plays** to `3` and **Pause (ms)** to `2000`. Listen once, repeat during the gap, and check yourself on the last pass. Jumping starts a single pass from the new position. Replay restores your full selection and repeat settings.

Tiny-Voca loads on first use and runs offline. It uses written stress marks, including the reading you select in RuHover. It can still guess wrong in unmarked passages. Adjust contextual stress, pitch or SAPI fallback in **Advanced**. Changing speed can repeat the current word while the new audio loads.

Word tracking uses Tiny-Voca timing or supported SAPI word events. External audio has no word timing. Sentence breaks use punctuation and line endings, so abbreviations may split a sentence.

## Themes and handwriting

Click the palette to cycle through six themes. Right-click it to pick one directly, or select **Windows** to follow your system’s light or dark preference.

<p align="center">
  <img src="docs/images/phonetic-white.png" width="350" alt="White theme with Phonetic keys">
  <img src="docs/images/phonetic-dark.png" width="350" alt="Dark theme with Phonetic keys">
  <br>
  <img src="docs/images/bind-mist.png" width="350" alt="Mist theme with RuBind on">
  <img src="docs/images/bind-slate.png" width="350" alt="Slate theme with RuBind on">
  <br>
  <img src="docs/images/hand-ivory.png" width="350" alt="Ivory theme with handwritten Cyrillic">
  <img src="docs/images/hand-dusk.png" width="350" alt="Dusk theme with handwritten Cyrillic">
</p>

From top to bottom, the pairs are **White / Dark**, **Mist / Slate** and **Ivory / Dusk**. Mix any theme with any layout. For cursive practice, choose **Handwritten** under **Settings → Appearance**. It changes the key labels while your editor controls the font of the text you type.

## Tips and troubleshooting

<details>
<summary><strong>Telegram or another app can’t share a selection</strong></summary>

Select the text and copy it with **Ctrl+C**. Press **Ctrl+Alt+D** for one word or **Ctrl+Alt+S** for a passage. If the paste dialog opens, click **Paste**, check the text, then choose **Look up** or **Speak**. You can also right-click the tray icon and choose **Enter Russian text…**.

</details>

<details>
<summary><strong>Dictionary missing, duplicate files or no Russian voice</strong></summary>

- If Windows renamed your full dictionary to `RuKeyboard(2).dict`, select that file in **Settings → Dictionary → Browse**. You can keep it in any folder.
- If Tiny-Voca is missing, extract the entire app ZIP again or choose **Downloads → Repair bundled voices → Repair** before playing audio. If the model cannot start, the app can use a Russian SAPI voice.
- **Test** previews the selected engine without SAPI fallback. If the preview fails, check your audio device and make sure the entire TinyVoca folder was extracted.
- If the SAPI list is empty, check that a Russian desktop SAPI voice is installed, then choose **Refresh** and **Test** in **Settings → Speech**. Some Windows voices are unavailable to desktop SAPI.
- If the playback bar is hidden, enable **Show controls and retain text until closed** under **Speech**.

</details>

<details>
<summary><strong>Typing, moving the keyboard and changing shortcuts</strong></summary>

- In RuBind, <kbd>/</kbd> types a period and <kbd>Shift</kbd> + <kbd>/</kbd> types a comma. The key hints show `/` for period and `S+/` for comma. Press <kbd>Shift</kbd> + <kbd>6</kbd> for **?**. Bindings use US key positions. Native includes Russian number-row punctuation. In Portable, enable **Extra punctuation** in **Settings → Keyboard** to add **Shift+1** for `!`, **Shift+4** for `;` and **Shift+7** for `:`.
- On screen, click **Shift** for one capital or **Caps** for several. Hold **Backspace** to repeat. Move off the key to stop.
- Drag the header to move the keyboard, or an edge to resize it. Right-click the header to lock its position or size.
- Change the RuBind shortcut in **Settings → Keyboard** and the show/hide shortcut in **Settings → General**. RuHover and RuSpeak have their own shortcuts under **Dictionary** and **Speech**.
- Windows may block input into elevated or secure windows. Some games and custom text fields ignore Unicode input.

</details>

<details>
<summary><strong>Upgrading, settings and verifying the download</strong></summary>

Choose **Exit** from the tray, then extract the entire app ZIP. Keep your dictionaries and `RuKeyboard.ini`. A named SAPI voice or enabled external override stays selected on upgrade. Settings live beside the executable or in `%LOCALAPPDATA%` if the folder is read-only. Disable **Launch on startup** before moving the executable.

The executable is unsigned. To check your download, run this in PowerShell in your download folder and compare the hash with the ZIP’s SHA-256 on the [release page](https://github.com/StikiStock/RuKeyboard/releases/latest).

```powershell
Get-FileHash .\RuKeyboard-windows-x64.zip -Algorithm SHA256
```

</details>

## Privacy

**Hide the keyboard or disable highlights before entering sensitive text.** Anyone watching the keyboard can see highlighted positions. Native uses Raw Input only for visible feedback. Portable installs a keyboard hook while translating, including in the tray if you allow it. RuKeyboard does not log or transmit keystrokes. [Switch back or remove the layouts](docs/Guide.txt).

RuHover and RuSpeak start disabled until enabled in setup or Settings. The local vocabulary file (`RuKeyboard.ini.words`) is unencrypted. Keep it private when copying a portable installation. They request selected text through Windows UI Automation when you invoke them. Copying and pasting are explicit actions. The default speech worker runs locally. It keeps recent single-word audio in memory and exits when idle. An [optional external speech program](docs/Experimental.md) receives the text you select and may send it online.

## Build from source

Put [Zig 0.13.0](https://ziglang.org/download/#release-0.13.0) on your PATH. From the repository root in Windows Command Prompt, run the following commands.

```bat
cd src
build.cmd
```

This builds the portable app. For Native, [build the layouts and MSI first](docs/Development.md). The result is `src\RuKeyboard.exe`. For local RuHover tests, copy the [small starter dictionary](data/RuKeyboard.dict) beside it. Use `build.cmd test` for `RuKeyboardTest.exe` with its own INI. Exit the regular copy first to free the global shortcuts.

For the same offline voices as the published app, open **Downloads → Repair bundled voices → Repair** in your build. See [Packaging and resource updates](docs/Distribution.md) for the release checks and upstream model build.

[Releases](https://github.com/StikiStock/RuKeyboard/releases/latest) · [Website](https://stikistock.github.io/RuKeyboard/) · [User guide](docs/Guide.txt) · [Dictionary build and format](data/README.md) · [Speech and selection details](docs/Experimental.md) · [Windows checks](.github/workflows/windows-check.yml)

## Credits

The keyboard layout was inspired by [OpenRussian](https://en.openrussian.org/). The [full dictionary](data/README.md#attribution-for-the-large-dictionary) adapts OpenRussian data under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

The [Persian pack](data/PERSIAN.txt) also adapts material by Russian and English Wiktionary contributors. [Tiny-Voca Russian](https://huggingface.co/egnch/tiny-voca-ru) by Evgeniy Chetvertkov builds on Tiny-Voca by Muhammed Nazeem. See the [voice notices](voice/NOTICE.txt).

RK Hand is a renamed subset of Marck Script by Denis Masharov and Marck Fogel, distributed under the [SIL Open Font License 1.1](src/OFL.txt).
