<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="src/logo.svg">
    <img src="docs/images/logo-light.svg" width="64" height="64" alt="">
  </picture>
  <h1>RuKeyboard</h1>
  <p><strong>Type Russian on your own keyboard, look up a word, and hear it in a sentence.</strong></p>
  <p>Windows 10/11 x64 · Portable · Offline</p>
  <p>
    <strong><a href="https://github.com/StikiStock/RuKeyboard/releases/latest/download/RuKeyboard-windows-x64.zip">Download app (ZIP)</a></strong>
    &nbsp; · &nbsp;
    <a href="https://github.com/StikiStock/RuKeyboard/releases/latest/download/RuKeyboard-dictionary.zip">Dictionary (ZIP)</a>
  </p>
  <p><a href="#ru-bind">RU Bind</a> &nbsp; · &nbsp; <a href="#ruhover">RuHover</a> &nbsp; · &nbsp; <a href="#ruspeak">RuSpeak</a> &nbsp; · &nbsp; <a href="#themes-and-handwriting">Themes</a></p>
</div>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/bind-dusk.png">
    <img src="docs/images/bind-mist.png" width="704" alt="RU Bind on the Standard layout. The F key lights up as you type а.">
  </picture>
</p>

## Get started

Extract the app ZIP and run **RuKeyboard.exe**. Leave Windows set to English. Click in your editor, then click any Cyrillic letter on the floating keyboard to type it at the cursor.

**For RuHover**, extract the separate dictionary ZIP into the same folder. You should see `RuKeyboard.dict` beside `RuKeyboard.exe`. RU Bind and RuSpeak work without the dictionary.

| Feature | Shortcut | To get started |
| :--- | :--- | :--- |
| **RU Bind** | <kbd>Ctrl+Alt+R</kbd> | Focus a text field. |
| **RuHover** | <kbd>Ctrl+Alt+D</kbd> | Enable under **Dictionary**. Select a word. |
| **RuSpeak** | <kbd>Ctrl+Alt+S</kbd> | Enable under **Speech**. Select a passage. |

These are the default shortcuts. Click the gear to open Settings and **Save** to keep changes. RuHover and RuSpeak work even when the keyboard is hidden.

## RU Bind

Press **Ctrl+Alt+R** to type Russian with your physical keyboard. The toolbar switches from **Off** to **RU**. Follow the small Latin hints on the keys. Each Russian letter lights up as you type it. Try **привет** (*hello*) on a US QWERTY keyboard.

| Layout | Keys for привет | Keys for замок |
| :--- | :--- | :--- |
| Standard · ЙЦУКЕН | `ghbdtn` | `pfvjr` |
| Phonetic · QWERTY | `priwet` | `zamok` |

Choose your layout in **Settings → Keyboard**. On Phonetic, <kbd>W</kbd> gives **в** and <kbd>V</kbd> gives **ж**. For a custom layout, choose **Customize**, swap letters by clicking or dragging, then choose **Use layout → Save**.

**Mark the stress** by pressing <kbd>&#92;</kbd> immediately after a vowel, as in **молоко́**. On screen, click **Ударение** instead.

Press **Ctrl+Alt+R** again to return to normal typing. **Ctrl+Alt+K** hides the keyboard and suspends RU Bind until you bring it back. Each launch starts with RU Bind off.

## RuHover

**One spelling, two meanings.** Select **замок**, press **Ctrl+Alt+D** and use the arrows to compare **за́мок** (*castle*) with **замо́к** (*lock*).

<p align="center">
  <img src="docs/images/castle-white.png" width="350" alt="Reading 1 of 2. За́мок means castle.">
  <img src="docs/images/lock-dark.png" width="350" alt="Reading 2 of 2. Замо́к means lock.">
</p>

The brackets show an approximate pronunciation in Cyrillic. Try **язык** to see **язы́к [й’изы́к]**. Click **Copy [ ]** beside the reading to copy just `[й’изы́к]`, including brackets and stress. **Copy** at the bottom still copies the dictionary entry. Toggle the extra line with **Settings → Dictionary → Show phonetic transcription**.

<details>
<summary><strong>Try an inflected word</strong> · Why does друзьями lead to друг?</summary>

Select **друзья́ми** in **Я гуля́ю с друзья́ми** (*I’m walking with friends*). The card shows the form you selected, its dictionary entry **друг** (*friend*), and the grammar that connects them. Here, **друзья́ми** is the instrumental plural.

<p align="center">
  <img src="docs/images/friends-mist.png" width="356" alt="Pinned card showing друзья́ми, the dictionary form друг, and the example Я гуля́ю с друзья́ми.">
</p>

Shortcut lookups appear by the selected word, falling back to the cursor if the app cannot report its position. Hovering in RuSpeak opens the definition beside the pointer, even over pinned windows.

Use **Pin** to keep a card beside the next lookup. Drag pinned cards by their title bars to snap them together or to a pinned RuSpeak panel. Choose **Example** when available, or **Play** beside the word, dictionary form or sentence to hear it.

</details>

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

For listening practice, open **Settings → Speech**, choose a Russian SAPI voice and click **Test**. Set **Plays** to `3` and **Pause (ms)** to `2000`. Listen once, repeat during the gap, and check yourself on the last pass. Jumping starts a single pass from the new position. Replay restores your full selection and repeat settings.

Word tracking requires timing from the voice. External audio has no word timing. Sentence breaks use punctuation and line endings, so abbreviations may split a sentence. The voice chooses its own stress and may pronounce both readings of **замок** alike.

## Themes and handwriting

Click the palette to cycle through six themes. Right-click it to pick one directly, or select **Windows** to follow your system’s light or dark preference.

<p align="center">
  <img src="docs/images/phonetic-white.png" width="350" alt="White theme with Phonetic keys">
  <img src="docs/images/phonetic-dark.png" width="350" alt="Dark theme with Phonetic keys">
  <br>
  <img src="docs/images/bind-mist.png" width="350" alt="Mist theme with RU Bind on">
  <img src="docs/images/bind-slate.png" width="350" alt="Slate theme with RU Bind on">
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
- If the voice list is empty, check that a Russian desktop SAPI voice is installed, then choose **Refresh** and **Test** in **Settings → Speech**. Some Windows voices are unavailable to desktop SAPI.
- If the playback bar is hidden, enable **Show controls and retain text until closed** under **Speech**.

</details>

<details>
<summary><strong>Typing, moving the keyboard and changing shortcuts</strong></summary>

- In RU Bind, <kbd>/</kbd> types a period and <kbd>Shift</kbd> + <kbd>/</kbd> types a comma. The key hints show `/` for period and `S+/` for comma. Press <kbd>Shift</kbd> + <kbd>6</kbd> for **?**. Bindings use US key positions. Enable **RU Bind punctuation** in **Settings → Keyboard** to add **Shift+1** for `!`, **Shift+4** for `;` and **Shift+7** for `:`.
- On screen, click **Shift** for one capital or **Caps** for several. Hold **Backspace** to repeat. Move off the key to stop.
- Drag the header to move the keyboard, or an edge to resize it. Right-click the header to lock its position or size.
- Change the RU Bind shortcut in **Settings → Keyboard** and the show/hide shortcut in **Settings → General**. RuHover and RuSpeak have their own shortcuts under **Dictionary** and **Speech**.
- Windows may block input into elevated or secure windows. Some games and custom text fields ignore Unicode input.

</details>

<details>
<summary><strong>Upgrading, settings and verifying the download</strong></summary>

Choose **Exit** from the tray, then replace only `RuKeyboard.exe`. Keep your dictionary and `RuKeyboard.ini`. Settings live beside the executable or in `%LOCALAPPDATA%` if the folder is read-only. Disable **Launch on startup** before moving the executable.

The executable is unsigned. To check your download, run this in PowerShell in the extracted folder and compare the hash with the executable’s SHA-256 on the [release page](https://github.com/StikiStock/RuKeyboard/releases/latest).

```powershell
Get-FileHash .\RuKeyboard.exe -Algorithm SHA256
```

</details>

## Privacy

**Turn off RU Bind before entering passwords.** Its key highlights are visible to anyone watching the screen. The Windows keyboard hook runs only while RU Bind is active and visible. RuKeyboard doesn’t log or transmit keystrokes.

RuHover and RuSpeak start disabled. They request selected text through Windows UI Automation when you invoke them. Copying and pasting are explicit actions. The default speech path uses Windows SAPI. An [optional external speech program](docs/Experimental.md) receives the text you select and may send it online.

## Build from source

Put [Zig 0.13.0](https://ziglang.org/download/#release-0.13.0) on your PATH. From the repository root in Windows Command Prompt, run the following commands.

```bat
cd src
build.cmd
```

The result is `src\RuKeyboard.exe`. For local RuHover tests, copy the [small starter dictionary](data/RuKeyboard.dict) beside it. Use `build.cmd test` for `RuKeyboardTest.exe` with its own INI. Exit the regular copy first to free the global shortcuts.

[Releases](https://github.com/StikiStock/RuKeyboard/releases/latest) · [Website](https://stikistock.github.io/RuKeyboard/) · [User guide](docs/Guide.txt) · [Dictionary build and format](data/README.md) · [Speech and selection details](docs/Experimental.md) · [Windows checks](.github/workflows/windows-check.yml)

## Credits

The keyboard layout was inspired by [OpenRussian](https://en.openrussian.org/). The [full dictionary](data/README.md#attribution-for-the-large-dictionary) adapts OpenRussian data under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

RK Hand is a renamed subset of Marck Script by Denis Masharov and Marck Fogel, distributed under the [SIL Open Font License 1.1](src/OFL.txt).
