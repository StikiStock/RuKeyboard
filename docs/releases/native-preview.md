# RuKeyboard 2.1.0-dev.1 · Native input preview

This development build keeps the 2.x profile format. Standard and Phonetic
are available as optional Windows keyboards. Native keeps typing after the app
closes. Portable keeps the custom editor and works without installation.
Both modes preserve backslash for stress, W for в and V for ж on Phonetic.

The single x64 ZIP includes both dictionaries, both offline voices, the
Windows app and the optional RuBind.msi. All first-party binaries are unsigned.
Verify the ZIP, extract it, then use **Settings → Keyboard**. Installing adds
two layouts to the machine. You choose which ones appear in your account through
Windows language settings. **Win+Space** remains the reliable switching route.

The new engine does not promise compatibility with every game, raw keyboard
client or secure window. Holding the stress key can repeat the mark. Review the
[test card](../NativeTesting.md) and [rollback steps](../Guide.txt) before testing.
The stable release remains v2.0.3.
