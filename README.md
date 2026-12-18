<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="src/logo.svg">
    <img src="docs/images/logo-light.svg" width="56" height="56" alt="">
  </picture>
  <h1>RuKeyboard</h1>
  <p>Type Russian without switching your keyboard layout.</p>
  <p><strong>Windows 10 &amp; 11 · x64</strong> &nbsp; / &nbsp; 209.5 KiB EXE &nbsp; / &nbsp; Portable &nbsp; / &nbsp; Offline</p>
  <p><a href="https://github.com/StikiStock/RuKeyboard/releases/latest"><strong>Download for Windows</strong></a> &nbsp; · &nbsp; <a href="https://stikistock.github.io/RuKeyboard/">Website</a> &nbsp; · &nbsp; <a href="docs/Guide.txt">User guide</a> &nbsp; · &nbsp; <a href="#build-from-source">Build from source</a></p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/dark.png">
    <img src="docs/images/light.png" alt="RuKeyboard with the standard Russian ЙЦУКЕН layout, punctuation and stress key" width="676">
  </picture>
</div>

## Try it in ten seconds

1. Download **RuKeyboard-windows-x64.zip** from [Releases](https://github.com/StikiStock/RuKeyboard/releases/latest), extract it, and run **RuKeyboard.exe**.
2. Click a text field in your browser, chat app, or editor. Press letters on RuKeyboard. Each letter appears immediately, even if you drag off the key. Your cursor stays in the text field.
3. Press <kbd>Ctrl</kbd> + <kbd>Alt</kbd> + <kbd>K</kbd> to hide the keyboard. Press it again to bring it back. The top bar shows your active shortcut beside the logo.

Try typing **молоко** and clicking **Ударение** after the last vowel. You’ll get **молоко́**. The stress mark is a combining acute accent, so its placement depends on the destination font.

## Use Bind mode with your physical keyboard

Keep Windows set to English. Click the keyboard button in the top bar or press **Ctrl+Alt+R**. When the button reads **RU**, use the small Latin letters as a guide. Each key lights up as you press it.

![Physical mode showing the F key highlighted on the Russian letter а](docs/images/physical.png)

Try typing `ghbdtn` on the standard layout to get **привет**. On the phonetic layout, type `privet`. Hold Shift for capitals. Ctrl, Alt and Windows shortcuts pass through, apart from assigned RuKeyboard shortcuts.

In Bind mode, press **/** for a period, **Shift + /** for a comma, or **backslash** after a vowel for a stress mark. These use the US keyboard positions on all three layouts. The comma and period keys keep their Russian letters.

- Click **RU** or press **Ctrl+Alt+R** again to stop. Change or clear this shortcut under **Settings → Keyboard**.
- Hiding the window suspends remapping. Showing it again resumes the mode. Every launch starts with physical mode off.
- Physical mode uses a Windows keyboard hook only while active and visible. It works across apps and does not log or transmit text. Turn it off before typing passwords or sharing sensitive input, since pressed keys are highlighted onscreen.

## Choose a layout

**Standard** follows the Russian ЙЦУКЕН keyboard. **Phonetic** places Russian letters near their QWERTY equivalents. Choose **Settings → Keyboard → Latin key hints** to show hints on the phonetic layout, on all layouts, or never. Enabled hints remain visible at every window size.

**Custom** is available in this development build. Open **Settings → Keyboard → Customize** and click two letters or drag one onto another to swap them. Undo with **Ctrl+Z** and redo with **Ctrl+Y**. Choose **Use layout**, then **Save**. [See the editor](docs/review/editor-m3.png).

| Phonetic with Latin hints | Handwritten letters |
| :---: | :---: |
| ![Phonetic layout in Mist](docs/images/phonetic.png) | ![Handwritten Cyrillic keys in Dusk](docs/images/handwriting.png) |

The handwritten font changes the key labels. Your text keeps the font of the app you’re typing in.

## Everyday controls

| To do this | Use |
| --- | --- |
| Capitalize one letter or several | **Shift** for one letter, **Caps** for several |
| Start a new line in a chat | **Shift**, then **Enter** in apps that support Shift+Enter |
| Turn on typing and Backspace sounds | **Settings → Keyboard → Play key sounds** (off by default) |
| Delete several characters | Hold **Backspace**. Move off the key to stop |
| Move or resize | Drag the top bar, an edge, or a corner |
| Keep the keyboard in place | Right-click the top bar and select **Lock position** or **Lock size** |
| Pick a theme | Click the palette to cycle, or right-click it for the list |
| Hide or exit | **—** hides to the tray. Click the tray icon to toggle visibility. **×** exits by default. Enable **Settings → General → Minimize to tray on close** to hide the dash and use **×** to minimize. Tray → Exit still quits |
| Change the global shortcut | Open **Settings → General** |

Choose from six themes or follow Windows. Set opacity from 20% to 100% and enable **Full opacity on hover** to make the keys easier to read when you reach for them.

## Optional Russian learning tools

RuKeyboard 1.5.0 includes two features that start disabled. In **Settings → Dictionary**,
enable RuHover to look up selected words with Ctrl+Alt+D. The ZIP includes a [starter dictionary](data/README.md)
with 16 analyses. Keep your own dictionary if you already have one. In **Settings → Speech**, enable RuSpeak to hear selected
text with Ctrl+Alt+S. Windows SAPI is the default. External speech programs are optional.

[Setup, privacy and testing notes](docs/Experimental.md) · [Example lookup](docs/images/ruhover-dark.png)

## Portability and privacy

RuKeyboard runs from a single executable. It uses Windows Unicode input and leaves the clipboard untouched. It works offline without a Russian language pack or a separate runtime.

Settings live in `RuKeyboard.ini` beside the executable, or in `%LOCALAPPDATA%` if the folder is read-only. **View latest release** in General opens GitHub in your browser only when clicked. **Launch on startup** is optional. Disable it before moving the executable.

**Upgrading from RussianKeyboard?** Exit the previous version from the tray, then run RuKeyboard in the same folder. It imports your existing settings on first launch.

<details>
<summary>Windows compatibility and download verification</summary>

The executable is unsigned, so Windows SmartScreen may show a warning. To check the extracted file, run this in PowerShell in its folder and compare the result with the SHA-256 on the release page.

```powershell
Get-FileHash .\RuKeyboard.exe -Algorithm SHA256
```

Windows may block input into elevated or secure windows. Some games and custom text fields ignore Unicode input. Rounded window corners depend on Windows 11 and compositor support.

Screenshots and automated checks use Wine 10. Native Windows fonts and window borders may differ.

</details>

## Build from source

Install [Zig 0.13.0](https://ziglang.org/download/#release-0.13.0) and put `zig.exe` on your PATH. From the repository root in Windows Command Prompt, run

```bat
cd src
build.cmd
```

The build produces `src\RuKeyboard.exe`. Use `build.cmd test` for a separate `RuKeyboardTest.exe` and INI. Exit the stable copy first to avoid shortcut conflicts. The C source uses the Win32 API. Icons, manifest, and font are embedded at build time. See the [build notes](docs/Guide.txt) for optional asset regeneration.

## Credits

The keyboard layout was inspired by [OpenRussian](https://en.openrussian.org/). RK Hand is a renamed subset of Marck Script by Denis Masharov and Marck Fogel, distributed under the [SIL Open Font License 1.1](src/OFL.txt).
