<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="src/logo.svg">
    <img src="docs/images/logo-light.svg" width="56" height="56" alt="">
  </picture>
  <h1>RuKeyboard</h1>
  <p>Type Russian on your own keyboard with <strong>RU Bind</strong>.<br>
  Select a word to check its stress, meaning, and grammar with <strong>RuHover</strong>.</p>
  <p>Windows 10 &amp; 11 (x64) &nbsp; · &nbsp; Portable &nbsp; · &nbsp; Offline</p>
  <p>
    <strong><a href="https://github.com/StikiStock/RuKeyboard/releases/latest/download/RuKeyboard-windows-x64.zip">Download for Windows (ZIP)</a></strong>
    &nbsp; · &nbsp;
    <a href="https://github.com/StikiStock/RuKeyboard/releases/latest/download/RuKeyboard-dictionary.zip">RuHover dictionary (ZIP)</a>
  </p>
  <p>
    <a href="#ru-bind">RU Bind</a> &nbsp; · &nbsp;
    <a href="#ruhover-dictionary">RuHover dictionary</a> &nbsp; · &nbsp;
    <a href="docs/Guide.txt">User guide</a> &nbsp; · &nbsp;
    <a href="https://stikistock.github.io/RuKeyboard/">Website</a> &nbsp; · &nbsp;
    <a href="#build-from-source">Build from source</a>
  </p>
</div>

Extract `RuKeyboard-windows-x64.zip` and run **RuKeyboard.exe**. You can keep Windows set to English. For RuHover, extract the separate dictionary ZIP into the same folder. The keyboard and RuSpeak work without it.

## RU Bind

Click a text field in your editor, then press <kbd>Ctrl</kbd> + <kbd>Alt</kbd> + <kbd>R</kbd>. The keyboard button changes from **Off** to **RU**. Follow the small Latin letters on the keys and watch each Russian letter light up as you type.

<p align="center">
  <img src="docs/images/physical.png" width="676" alt="RU Bind on the Standard layout with the F key highlighting the Russian letter а">
</p>


| Layout | Type привет | Type замок |
| --- | --- | --- |
| Standard (ЙЦУКЕН) | `ghbdtn` | `pfvjr` |
| Phonetic (QWERTY) | `priwet` | `zamok` |


Switch layouts in **Settings → Keyboard**. On Phonetic, <kbd>W</kbd> types **в** and <kbd>V</kbd> types **ж**. To [create a custom layout](docs/review/editor-final.png), click **Customize**, swap letters, then choose **Use layout → Save**.

On all three layouts, use <kbd>/</kbd> for a period, <kbd>Shift</kbd> + <kbd>/</kbd> for a comma, and <kbd>&#92;</kbd> after a vowel for a stress mark, as in **молоко́**. These shortcuts use US key positions.

Click **RU** or press **Ctrl+Alt+R** again to switch back. **Ctrl+Alt+K** hides the keyboard and pauses RU Bind until you show it again. Each launch starts with RU Bind off.

## RuHover dictionary

Does **замок** mean *castle* or *lock*? The stress tells you which.

1. Open **Settings → Dictionary**, check **Enable RuHover**, and click **Save**.
2. Type **замок** in your editor, select it, and press <kbd>Ctrl</kbd> + <kbd>Alt</kbd> + <kbd>D</kbd>.
3. Use the arrows on the card to compare **за́мок** (*castle*) and **замо́к** (*lock*).

Try **язык** to see **язы́к [й’изы́к]**. Settings → Dictionary → Show phonetic transcription toggles this approximate reading. Play sends plain spelling to the voice, which chooses its own stress. RuSpeak requests a pause between words with Windows SAPI. Timing depends on the voice.

Try **друзьями** next. RuHover shows the dictionary form **друг** (*friend*) and identifies **друзья́ми** as the instrumental plural. Click **Example** to see it in a sentence. **Pin** keeps a card open while you look up another word.

<p align="center">
  <img src="docs/images/ruhover-dark.png" width="356" alt="The second reading of замок shows замо́к, meaning lock">
  <img src="docs/images/ruhover.png" width="356" alt="Pinned card for друзья́ми showing друг and the example Я гуля́ю с друзья́ми, meaning I’m walking with friends">
</p>

RuHover works even when the keyboard is hidden. For Telegram Desktop, select text and copy it with **Ctrl+C** before pressing your usual shortcut. If Windows cannot access the selection, click **Paste** in the dialog, check the text, then choose **Look up** or **Speak**. You can also use **Enter Russian text…** from the tray.

### Get the full dictionary

For RuHover, [download the full offline dictionary](https://github.com/StikiStock/RuKeyboard/releases/latest/download/RuKeyboard-dictionary.zip).

- **New installation** — Exit RuKeyboard and extract `RuKeyboard.dict` beside `RuKeyboard.exe`, replacing any old starter file. If you already have both files, select the larger dictionary in **Settings → Dictionary → Browse**. Reopen RuKeyboard.
- **Keeping an existing dictionary** — Extract the new file to a different folder and select it in **Settings → Dictionary**.

## More ways to use RuKeyboard

- **On-screen typing** — Click a text field, then click the Russian keys. The cursor stays in your app. Click **Ударение** after a vowel to add stress.
- **RuSpeak** — In **Settings → Speech**, choose an installed Russian Windows SAPI voice, enable RuSpeak, and save. Select text and press **Ctrl+Alt+S** to listen. Press again to stop. The controller displays the current word when your Windows voice reports word timing. [Speech setup and privacy](docs/Experimental.md)
- **Appearance** — Choose from six themes or follow Windows. Handwritten labels change how the keys look. Your app controls the font of the text you type.

<details>
<summary>Keyboard previews and everyday controls</summary>

| Phonetic with Latin hints | Handwritten letters |
| :---: | :---: |
| ![Phonetic layout in Mist](docs/images/phonetic.png) | ![Handwritten Cyrillic keys in Dusk](docs/images/handwriting.png) |

| Action | Control |
| --- | --- |
| Capitalize letters | Click **Shift** for one letter or **Caps** for several |
| Start a new line in chat | Click **Shift**, then **Enter** in apps that support Shift+Enter |
| Delete several characters | Hold **Backspace** and move off the key to stop |
| Change Latin hints or key sounds | **Settings → Keyboard**. RU Bind always shows hints |
| Move, resize, or lock | Drag the top bar, an edge, or a corner. Right-click the top bar to lock position or size |
| Change shortcuts | **Settings → Keyboard** for RU Bind or **Settings → General** for show/hide |
| Hide or exit | **—** hides the keyboard. **×** exits unless **Minimize to tray on close** is enabled in **Settings → General**. **Tray → Exit** always quits |

</details>

## Privacy and portability

RuKeyboard works without a Russian language pack or separate runtime. RU Bind uses a Windows keyboard hook only while active and visible. It doesn’t log or transmit keystrokes. **Turn it off before entering passwords** because the highlighted keys are visible on screen.

RuHover reads selected text on request through Windows UI Automation. Typing and lookups leave the clipboard alone unless you explicitly paste text or click **Copy** on a card. RuHover and RuSpeak are off by default. Optional external speech programs receive selected text and may send it online.

<details>
<summary>Settings, upgrades, and Windows compatibility</summary>

Settings live in `RuKeyboard.ini` beside the executable, or in `%LOCALAPPDATA%` if the folder is read-only. Disable **Launch on startup** before moving the executable.

To upgrade, exit from the tray and replace only `RuKeyboard.exe`. Keep your INI and dictionary. If you’re upgrading from RussianKeyboard, run RuKeyboard in the same folder to import the old settings.

The executable is unsigned, so Windows SmartScreen may show a warning. Run this in PowerShell in the extracted folder and compare the result with the executable’s SHA-256 on the [release page](https://github.com/StikiStock/RuKeyboard/releases/latest).

```powershell
Get-FileHash .\RuKeyboard.exe -Algorithm SHA256
```

Windows may block input into elevated or secure windows. Some games and custom text fields ignore Unicode input. Screenshots and automated checks use Wine 10. Native Windows fonts and borders may differ.

</details>

## Build from source

Install [Zig 0.13.0](https://ziglang.org/download/#release-0.13.0) and put `zig.exe` on your PATH. Open Windows Command Prompt at the repository root and run these commands.

```bat
cd src
build.cmd
```

The build produces `src\RuKeyboard.exe`. To try RuHover, copy [the starter dictionary](data/RuKeyboard.dict) beside the executable or select a dictionary in Settings.

Use `build.cmd test` for a separate `RuKeyboardTest.exe` and INI. Exit the stable copy first to avoid shortcut conflicts. See the [build notes](docs/Guide.txt) for asset regeneration and the [dictionary guide](data/README.md) for building the full dictionary.

## Credits

The keyboard layout was inspired by [OpenRussian](https://en.openrussian.org/). The [full dictionary](data/README.md#attribution-for-the-large-dictionary) adapts OpenRussian data under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

RK Hand is a renamed subset of Marck Script by Denis Masharov and Marck Fogel, distributed under the [SIL Open Font License 1.1](src/OFL.txt).
