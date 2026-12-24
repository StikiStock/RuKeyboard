# ADR 01 · Windows input for RuBind

**Decision for the development branch** · Keep Portable as the migration default.
Offer two optional Russian keyboard layouts on AMD64 Windows 10 and 11.

## Audit at 5006431 (main and v2.0.3)

The app and test variant use Zig 0.13.0, an asInvoker manifest and a single
Win32 message loop. The low-level keyboard hook owns scan routing, case,
repeat handling and feedback. The layout editor temporarily suspends it.
Toolbar, tray and tooltips infer state from the hook handle. Settings preview
changes before replacing the INI, including a validated CustomV1 permutation.
The welcome dialog reuses that transaction. The smoke test isolates startup
registration. The layout round trip was only in the local test script.
Release CI repacks pinned dictionaries and Tiny-Voca into one ZIP and publishes
on main. Pages matched website/index.html, including an incorrect phonetic
example (V is ж, so use priwet). The release ZIP matched its published SHA-256.

| Approach | What it provides | Decision |
| --- | --- | --- |
| Windows keyboard layout DLL | Windows maps physical scan codes to VKs and text. Windows owns key state, repeat and selection after exit. | Use static tables for both presets. |
| TSF text service / IME | Composition, candidates and context-aware editing, plus COM registration, profile activation and host-specific text support. | No composition engine needed for a direct character map. |
| Existing hook and Unicode packets | Portable and editable. Requires the app and substitutes synthetic text for some physical events. | Keep as an explicit alternative. |

## Constraints and evidence

- Follow Microsoft's [layout sample](https://github.com/microsoft/Windows-driver-samples/tree/main/input/layout/kbdus) and [input model](https://learn.microsoft.com/windows/win32/inputdev/about-keyboard-input).
  Export KbdLayerDescriptor at ordinal 1. No filter driver, startup code or imports.
  Backslash maps directly to U+0301. A table cannot debounce repeat, move the
  accent across a selection or dictate how an editor deletes a grapheme.
- Keep arbitrary permutations in Portable. A KLC file still needs a compiler,
  a new identity and an audited installer. Never elevate user-generated code.
- Prefer Win+Space. [LoadKeyboardLayout](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-loadkeyboardlayoutw)
  depends on focus. [ActivateKeyboardLayout](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-activatekeyboardlayout)
  targets the caller. TSF [profile activation](https://learn.microsoft.com/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-activateprofile)
  can change profile scope. Use GetKeyboardLayoutList for loaded targets and
  [post a request](https://learn.microsoft.com/windows/win32/winmsg/wm-inputlangchangerequest)
  to the focused control. It can refuse. Observe the actual foreground thread
  with GetKeyboardLayout. WM_INPUTLANGCHANGE alone only reaches local windows.
- [Raw Input](https://learn.microsoft.com/windows/win32/inputdev/about-raw-input)
  feedback is transient and visible-only. Apps reading hardware positions can
  ignore all layout text. Do not promise universal compatibility.
- Use an explicit per-machine Windows Installer transaction with an embedded
  cabinet and [rollback](https://learn.microsoft.com/windows/win32/msi/rollback-installation).
  Keep personal language settings separate. Unsigned builds require trusted
  provenance. A checksum cannot prove who built the package.

## Release gate

Validate the two compiled tables before integrating. Run the existing suite,
test Windows translation and lifecycle on isolated systems, then check physical
keys and multiple applications on both supported client versions. Keep main,
the public ZIP and live Pages unchanged until those checks pass.

## Resume here · 24 December 2026

The development branch contains the two layouts, optional MSI, app integration,
migration, tests, screenshots and website source. See [the build report](NativeReport.md)
for exact coverage and hashes. No major version bump or stable publication.
Next, run [the client checklist](NativeTesting.md) and resolve any failures.
Review unsigned distribution and signing before public rollout. Keep publishing
disabled until a reviewed version, release notes and checksums are ready.
