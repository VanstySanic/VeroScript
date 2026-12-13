# Release validation procedure

This page follows the sole [packaging and publication standard](../../../../../Resources/Docs/Standards/en-US/PACKAGING.md). Do not support or convert old layouts. Remove old Release outputs and obsolete candidates, then rebuild under the new rules. Product versions are defined by the release registry.

<a id="release-source-preparation"></a>

## Prepare the release source

Before publishing, review `git status --short` and `git diff --cached --stat`. Check that the source revision contains the required code, public headers, resources, tests, examples, documentation, build and packaging scripts, CI workflows, dependency lockfiles, vendored sources and license notices. The repository inventory is described in [Source layout](../../../../../Resources/Docs/source-layout.md).

Use `.tmp/` for local experiments, `build/` for build output and `Release/` for release collections. Review [.gitignore](../../../../../.gitignore) and the tracked inventory because ignore rules leave already tracked files in Git. Review shared interfaces together with their consumers.

Build and validate the release from the same committed source revision. The Runtime, SDKs, modules and editor products have independent registered versions. Use the [version registry](../../../../../Resources/Tools/Packaging/ReleaseVersions.json), [release layout](release-layout.md) and [packaging tools](../../../../../Resources/Tools/Packaging/README.md) to prepare the candidate. Distribute verified packages through GitHub Releases or the corresponding package registries.

## Validation stages

Start from the intended source/configuration and the selected target profile. Use [build and bundle](build-and-bundle.md) for producer prerequisites. Validate the candidate inventory, then run the target’s required consumers, applications and installer lifecycle checks. Cross-compilation alone is not a runtime pass. Bind results to the exact final artifact hashes after signing or other byte-changing steps.

## Inventory and current-source checks

The following examples audit an existing collection from the repository root. Replace `win-x64` with the actual consuming target. A shared `any`/`wasm32` index alone cannot establish completeness of a native or mobile release.

```text
python Resources/Tools/Packaging/verify-veroscript-release.py --release-directory Release --target win-x64 --require-complete --check-source
```

`--require-complete` checks the target’s required business set and rejects partial businesses; it does not run or certify runtime/device, graphical, installer lifecycle, signing or notarization acceptance. `--check-source` additionally compares source-owned public payloads covered by the verifier with current originals; it does not prove binaries were rebuilt from that source. Omit it only when auditing the recorded contract of an earlier valid new-format collection. `--version` requires every selected business reference to have that actual version; it is not a common collection version.

```powershell
./Resources/Tools/Packaging/verify-veroscript-release.ps1 -ReleaseDirectory Release -Target win-x64 -RequireComplete -CheckSource
```

## Acceptance evidence and final review

Record `passed`, `failed`, `not-run` or `not-applicable` with reasons, source identity, tools, configuration, target/device identity and final digests. Keep cross-linking, emulator/simulator, physical devices, C# AOT/trimming, Python applications and installer install/repair/uninstall results separate. Missing environments and unsigned artifacts remain explicit gaps. The Windows wrapper can additionally enforce Authenticode with `-RequireSignedInstallers`; it does not sign installers or replace lifecycle checks.

Before distributing payloads, require a successful real build and passing payload, target-identity, dependency, manifest and hash checks. Run target-runtime and installer lifecycle acceptance where available and record failures or checks not run as such; those gaps do not exclude already-built valid artifacts from distribution. Inspect the [inventory and acceptance records](release-layout.md#release-qualification) to distinguish `complete` from `qualified`. After distribution, recheck final inventory and digests; changed inputs invalidate affected evidence. Standards-only edits run just the documentation checks below, without builds or product packaging.

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

<a id="installer-download-validation"></a>

## Static installer download validation

`veroscript_installer.py` verifies the selected download name and target architecture, reads the .NET single-file bundle and compares its embedded content parts with the assembly’s bundle SHA-256 and part count. Cross-target assembly also compares that digest with the ZIP verified during staging. Linux validation checks the executable and its permissions inside the `.tar.gz`. macOS validation checks the app and embedded payload inside the `.dmg`. DMG inspection on Windows or Linux requires 7-Zip through `VEROSCRIPT_7ZIP` or PATH. Record target-runtime and installation lifecycle checks separately. For the external Linux layout, it also requires a regular `VeroScriptInstaller.Payload.zip` member with mode `0644`, checks its SHA-256 against the assembly, and verifies its manifest and inventory.

The static download check also verifies the embedded `manifest.json` schema and matches its profile, product ID, product version, platform and architecture to the selected download.

<!-- docs-navigation -->

---

[Developer documentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/en-US/index.md)

Language: [en-US](release-validation.md) · [de-DE](../de-DE/release-validation.md) · [es-ES](../es-ES/release-validation.md) · [fr-FR](../fr-FR/release-validation.md) · [it-IT](../it-IT/release-validation.md) · [ja-JP](../ja-JP/release-validation.md) · [ko-KR](../ko-KR/release-validation.md) · [pt-BR](../pt-BR/release-validation.md) · [ru-RU](../ru-RU/release-validation.md) · [zh-CN](../zh-CN/release-validation.md) · [zh-TW](../zh-TW/release-validation.md)
