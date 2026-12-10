# Version and contract registry

This page defines the six version and compatibility contract layers maintained across VeroScript, their canonical source locations, their current 0.5.1 values, and the exact conditions that require an increment. Automated consistency checks live in `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`.

## Six-layer contract matrix

| Layer | Contract identifier | Current 0.5.1 value | Canonical definition | Upgrade trigger |
| --- | --- | --- | --- | --- |
| 1. Product version | `VEROSCRIPT_VERSION`, `nativeVersion`, 40 registered businesses, module/GUI/SDK/editor manifests | `0.5.1` (`{0, 5, 1}`, 40 businesses including `Java`) | `VeroScript/Public/VeroScriptVersion.h`, `Resources/Tools/Packaging/ReleaseVersions.json`, `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | Any user-facing major, minor, or patch release. Product version alone never serves as a substitute for format or ABI checks. |
| 2. Bytecode magic and format version | `VEROSCRIPT_BC_MAGIC`, `VEROSCRIPT_BC_VERSION`, `VEROSCRIPT_BYTECODE_LAYOUT` | Magic: permanently fixed `"VSBC"` (`0x43425356`); Version: `0.5.1` (`{0, 5, 1}`); Layout: `0xD5F91E6A8B704C32ull` | `VeroScript/Public/VeroScriptBytecode.h`, `VeroScript/Public/VeroScriptVersion.h`, `VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` is permanently fixed as `"VSBC"` and must never change. Increment `VEROSCRIPT_BC_VERSION` whenever bytecode opcodes, serialization schema, or compiled semantic invariants change; update `VEROSCRIPT_BYTECODE_LAYOUT` on binary layout changes. Stale `.vsbc` caches auto-invalidate and rebuild. |
| 3. Binary package format | `VEROSCRIPT_PACKAGE_MAGIC`, `VEROSCRIPT_PACKAGE_FORMAT_MAJOR`, `VEROSCRIPT_PACKAGE_FORMAT_MINOR` | Magic: permanently fixed `"VSPK"` (`0x4B505356`); Format: `1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` magic is permanently fixed. Increment minor/major whenever `.vslib` or `.vsapp` container framing, embedded metadata, or compiled semantic compatibility changes (0.5.1 bumped `1.0` to `1.1` for generic alias records, two-level `const`, and parameter metadata). Incompatible packages are rejected before load/execution. |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION` | `0x00000102` (ABI `0.1.2`) | `VeroScriptInterop/Public/VeroScriptInterop.h` (3-way parity with `VeroScriptInterop/Private/VeroScriptInterop.def` and `VeroScriptInterop/Private/Tests/VeroScriptInteropCHeaderTest.c`) | Increment only when exported C ABI symbols, calling conventions, struct field layouts, or enum semantics change. Unchanged in 0.5.1; language distributions verify exact native Core/Interop pairing via `verify_bound_interop`. |
| 5. Core automatic hash contracts | `VEROSCRIPT_JIT_PUBLIC_ABI`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, `VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | Build-time SHA-256 hashes (auto-computed) | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | Automatic; never manually edited. Recomputed on any change to hashed `VeroScript/Public/*.h`, `VeroScript/Private/*`, or `Shared/Private/*` contract inputs to guarantee same-build Core, VM, AsmJit, and native extension pairing. |
| 6. Application, Runtime, Build, and Package Manager manifests | `veroscript-app.json`, `veroscript-app.files.json`, `veroscript-runtime.json`, `veroscript-build.json`, `veroscript-lock.json`, `PackageManagerCapabilityVersion`, `.vsbc.proof` | App/AppFiles/Runtime/Build: `formatVersion = "0.1.1"`; Package/Lock/InstallState/Deployment: `"0.2.1"`; Project/Component/Registry: `"0.1.1"`; Capability: `"0.5.1"`; Cache proof: `"vs-env-proof-v1"` | `VeroScriptApplication/Resources/Schemas/*.schema.json`, `VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`, `VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`, `VeroScriptPackageManager/Resources/Schemas/*.schema.json`, `Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | Bump `formatVersion` or proof tag on incompatible schema or lock/provisioning rule changes; additive optional fields (such as `environment.provision = "locked"` and `extensions.lockedProvisioning`) stay within the current format version and declare explicit capabilities. |

## Verification rules

1. Keep `VEROSCRIPT_BC_MAGIC` permanently fixed at `"VSBC"` (`0x43425356`); never introduce variant magic bytes such as `VSB2`.
2. Any breaking bytecode or package semantic boundary must be validated bidirectionally (old reader rejecting new artifacts and new reader rejecting old artifacts) plus automatic `.vsbc` startup cache invalidation and rebuild.
3. Run `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` whenever modifying any contract file above.

<!-- docs-navigation -->

---

[Developer documentation](index.md)

Language: [en-US](version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
