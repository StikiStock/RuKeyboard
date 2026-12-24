# Windows distribution · Native preview

Keep the single ZIP and existing resource checks. Add only **RuBind.msi** beside
RuKeyboard.exe. The cabinet carries the two layout DLLs. Never include unsigned
standalone helpers, user profiles, a generated custom layout or separate downloads.
Build instructions are in [Development](Development.md). The development workflow
disables publishing, and neither the existing tag nor gh-pages is changed.

| Keyboard | Machine KLID | Layout Id | System32 file |
| --- | --- | --- | --- |
| RuBind Standard | A7B10419 | 07b1 | rkstdru.dll |
| RuBind Phonetic | A7B20419 | 07b2 | rkphonru.dll |

The x64 MSI registers only Layout Id, Layout Text and Layout File beneath these
keys in HKLM System CurrentControlSet Control Keyboard Layouts. Windows Installer
also manages its product inventory and cache. No changes are made to Preload,
Substitutes, language order, default input or built-in layout DLLs. Only use the
app's setup controls. Add or remove personal keyboards in Windows Settings.
Switch away and remove user selections before repair, upgrade or removal. If
Windows still has the layouts loaded, sign out. Honor MSI restart requests.
Machine changes commit separately from the settings draft. See [Guide](Guide.txt).

The executable, installer and layouts are unsigned. The SHA-256 pins check
consistency with the app, not publisher identity. Obtain the ZIP from the
reviewed run, compare an independently trusted hash and keep all files together.
A compromised build or a replaced executable defeats local pins. Windows policy
may block unsigned layouts. Do not weaken it. Use Portable instead. Test approval
with an administrator account different from the interactive user before release.

## Stable v2.0.3 process (historical)

The public release has one attached file, `RuKeyboard-windows-x64.zip`. GitHub also generates source archives. The app ZIP carries both dictionaries, the verified TinyVoca folder, their licenses and version receipts, the executable, the guide and license notices. Never include user settings, history or a pack manifest in the app ZIP.

## Versioned resources

The [resource snapshot](https://github.com/StikiStock/RuKeyboard/tree/f9e9ff914d46442223f411362ddf92069680bfb6/2.0.1) lives on the existing `release-assets` branch. Keep its history reachable. The embedded [installer](../src/packs.ps1) uses raw URLs with a full commit ID and verifies each archive against an embedded SHA-256 before extraction. The snapshot’s checksum list is for maintainers. The installed receipt identifies the download version and does not attest to the current contents of every installed file.

The [migration workflow](https://github.com/StikiStock/RuKeyboard/blob/b5c9d41d2ed05f170b69a033b34701da99e159d9/.github/workflows/resources.yml) verified the original 2.0.0 archives, preserved both dictionaries byte for byte and added the app-local Microsoft x64 CRT files to the voice runtime. The [upstream voice builder](../tools/voice_pack.py) records the separate upstream hashes. The release workflow installs the same pinned dictionaries and runtime used for repairs and compares its worker with the source tree.

For a pack revision, stage a new directory on the resource branch. Preserve existing snapshots. Check upstream hashes, models, notices and dictionary headers, run both voices, and record the new ZIP hashes. Update the commit URL and pins together in the installer, then run Windows checks before shipping the app. This design requires an app update for changed packs. Version checks work offline.

## Publishing

1. Update the file and product versions in `src/app.rc`, the assembly version, the installer user agent and the expected Windows file version in CI. Set the new release tag in the publication job and add matching notes under `docs/releases/`.
2. Run [Windows checks](../.github/workflows/windows-check.yml). The fixture tests cover replacement and checksum rejection. The live tests use Windows PowerShell, the published pack URLs, both dictionary formats and both voices. The final ZIP is extracted and tested again.
3. The main-branch release job publishes once, fetches the public ZIP, verifies both hashes and only then promotes the release. If promotion fails, check the existing tag, attached file, hashes and notes before marking it latest. Never rebuild or overwrite a published version.
4. Sync the contents of `website/` to the root of `gh-pages`. Compare the live HTML and download target with the reviewed source.

Keep the 2.0.0 release for direct historical links. Its embedded client requests packs from the latest release and cannot follow the new location. Users need 2.0.1 or later for new installs through Downloads.
