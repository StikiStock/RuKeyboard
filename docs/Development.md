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

## Editor proposal awaiting approval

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

If approved later, use one user-initiated worker with WinHTTP automatic proxy, default HTTPS checks, redirects disabled, a generic required User-Agent, no credentials or cookies, finite phase timeouts plus cancellation, a bounded response and a real JSON parser. Post only a result to the UI with a dialog generation check. Cancel on close without blocking typing. Accept optional v and three bounded decimal components, ignore valid build metadata, reject prereleases, overflow and malformed tags. Distinguish current/newer, offline, timeout, proxy/TLS, rate limit and invalid response. Never use a returned URL. Offer a separate click on the fixed GitHub URL. GitHub and intermediaries can see request metadata including IP. Estimate several KiB plus parser costs versus a small shell link. Neither option is enabled.

## Website

The public repository is eligible for free project Pages subject to account policies. Keep static files in website/ with relative paths. After design approval deploy just that directory from approved main changes via the official Pages Actions workflow with Pages write and OIDC permissions scoped to deployment. Avoid publishing the existing docs directory or mixing build products into main. A gh-pages branch is feasible but adds synchronization work. A custom domain can be verified and configured separately later. No workflow or deployment change now.

Use real stable captures for the theme switcher. A typing simulator would duplicate layout and modifier logic and could mislead visitors about cross-app input. Start with screenshots and short practice examples. Link to the stable release page so asset renames and release sizes require no edits.
