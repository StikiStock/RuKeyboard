# RuBind Windows test card

Use a disposable Windows 10 or 11 **x64** machine. Save work and keep another
keyboard available. Confirm the SHA-256 of the entire ZIP against the trusted
build record. This preview is unsigned. Extract everything to a local folder.
Open RuKeyboard.exe as a standard user. Only Windows Installer needs approval.

| Check | Expected result |
| --- | --- |
| Upgrade | Copy a backup of the 2.x INI and .ini.words. Start Portable. Confirm your shortcut, theme, custom letters, bookmarks, history, language and voice. |
| Cancel | Open Keyboard → Native → Install. Decline in the app, then separately cancel UAC. Check Installed apps and confirm Portable still works. |
| Install | Approve both layouts. Check that the existing languages, order and default have stayed the same. Add each RuBind keyboard in Windows Settings under Russian. Save Native in the app. |
| Characters | In Notepad and a browser type ghbdtn on Standard and priwet on Phonetic. Expect привет. Check W → в and V → ж on Phonetic. Test both Shifts, Caps Lock and Shift with Caps Lock. |
| Stress | Tap backslash immediately after the vowel in молоко́, у́тро, язы́к, за́мок, замо́к and А́. Check two taps, a hold and Backspace. Compare with Ударение. Record the editor and resulting code points if different. |
| Key state | Hold A for five seconds, add D, release A then D. Check repeat and releases in a raw-input viewer. Switch while held. No stuck keys or duplicate text. Check Ctrl+C/V/A, Alt+Tab, Win+E, arrows and number pad. |
| Switching | Try English → Russian → Persian → Russian in two apps with Win+Space and the taskbar. Check the badge, actual letters and highlights. Try Ctrl+Alt+R and return to Persian. A rejected request must leave the display truthful. |
| Hidden and exit | Hide with Ctrl+Alt+K, type, exit from the tray, type again and relaunch. Windows keeps its selection. Verify no hidden key sounds or visible feedback. |
| Isolation | Select Portable while a native RuBind layout is active. Check one character per tap. Leave that layout with Win+Space and test the custom editor and tray option. |
| Learning | In a messaging app, browser and editor, look up замок in English, Persian and combined mode. Check readings, examples, grammar, saving and history. Play both offline voices, pause and follow highlighted words. |
| Maintenance | Switch away, remove RuBind from Windows keyboard lists, sign out if needed. Repair and test again. Remove both layouts, follow restart prompts and verify other keyboards and user files. Check a previous native MSI upgrade when available. |

Record Windows build, app, input method, expected and actual output. Never capture
passwords. A client with raw input can ignore text layouts. If typing is blocked,
switch with Win+Space and select Portable in Settings. See [the guide](Guide.txt)
for full rollback instructions and [the verification report](NativeReport.md)
for the current release gates.
