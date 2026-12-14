# Version and contract registry

This page defines the six version and compatibility contract layers maintained across VeroScript, their canonical source locations, their current 0.8.1 values, and the exact conditions that require an increment. Automated consistency checks live in `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`.

## Six-layer contract matrix

| Layer | Contract identifier | Current 0.8.1 value | Canonical definition | Upgrade trigger |
| --- | --- | --- | --- | --- |
| 1. Product version | `VEROSCRIPT_VERSION`, `nativeVersion`, 48 registered businesses, module/GUI/SDK/editor manifests | `0.8.1` (`{0, 8, 1}`, 48 businesses including `Java`, `Media`, `CEF`, `WebView`, and `GuiMedia`/`GuiCEF`/`GuiWebView`) | `VeroScript/Public/VeroScriptVersion.h`, `Resources/Tools/Packaging/ReleaseVersions.json`, `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | Any user-facing major, minor, or patch release. Product version alone never serves as a substitute for format or ABI checks. |
| 2. Bytecode magic and format version | `VEROSCRIPT_BC_MAGIC`, `VEROSCRIPT_BC_VERSION`, `VEROSCRIPT_BYTECODE_LAYOUT` | Magic: permanently fixed `"VSBC"` (`0x43425356`); Version: `0.7.1` (`{0, 7, 1}`) (unchanged in 0.8.1); Layout: `0x71C4B8E29A530F61ull` | `VeroScript/Public/VeroScriptBytecode.h`, `VeroScript/Public/VeroScriptVersion.h`, `VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` is permanently fixed as `"VSBC"` and must never change. Increment `VEROSCRIPT_BC_VERSION` whenever bytecode opcodes, serialization schema, or compiled semantic invariants change; update `VEROSCRIPT_BYTECODE_LAYOUT` on binary layout changes. Stale `.vsbc` caches auto-invalidate and rebuild. |
| 3. Binary package image (`VSPK`) | `VEROSCRIPT_PACKAGE_MAGIC`, `VEROSCRIPT_PACKAGE_FORMAT_MAJOR`, `VEROSCRIPT_PACKAGE_FORMAT_MINOR` | Magic: permanently fixed `"VSPK"` (`0x4B505356`); Format: `1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` magic is permanently fixed. Governs `.vslib` images and compiled `.vsapp` `program/entry.bin` images (distinct from the outer `.vsapp` ZIP descriptor in Layer 6 and `.vsbc` startup caches in Layer 2). Incompatible images are rejected before load/execution and must be rebuilt from source. |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION`, `veroscript/interop-identity.json` (`REL-05`) | `0x00000102` (ABI `0.1.2`); wheel sidecar `veroscript/interop-identity.json` | `VeroScriptInterop/Public/VeroScriptInterop.h` (3-way parity with `VeroScriptInterop/Private/VeroScriptInterop.def` and `VeroScriptInterop/Private/Tests/VeroScriptInteropCHeaderTest.c`) | Increment only when exported C ABI symbols, calling conventions, struct field layouts, or enum semantics change. Unchanged in 0.8.1; language distributions verify exact native Core/Interop pairing via `verify_bound_interop`, and Python wheels embed `veroscript/interop-identity.json` (`REL-05`) to bind the shipped native Interop identity. |
| 5. Core automatic hash contracts | `VEROSCRIPT_JIT_PUBLIC_ABI`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, `VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | Build-time SHA-256 hashes (auto-computed) | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | Automatic; never manually edited. Recomputed on any change to hashed `VeroScript/Public/*.h`, `VeroScript/Private/*`, or `Shared/Private/*` contract inputs to guarantee same-build Core, VM, AsmJit, and native extension pairing. |
| 6. Application ZIP descriptors, Runtime, Build, and Package Manager manifests | `veroscript-app.json`, `veroscript-app.files.json`, `veroscript-runtime.json`, `veroscript-build.json`, `veroscript-lock.json`, `PackageManagerCapabilityVersion`, `CompileInputProofVersion`, Build `cacheRevision`, in-memory reuse keys, C++ `.vsbc` cache key & proof sidecar | App/AppFiles/Runtime/Build: `formatVersion = "0.1.1"`; Package/Lock/InstallState/Deployment: `"0.2.1"`; Project/Component/Registry: `"0.1.1"`; Capability: `"0.8.1"`; `CompileInputProofVersion = 3`; Build `cacheRevision = 7`; memory keys: `vs-prep-v2`, `vs-pqs-v3`, `proof:v3`; C++ file cache key: `"vs-env-vsbc-v2"`, proof sidecar: `"vs-env-proof-v1"` (`ver=3`) | `VeroScriptApplication/Resources/Schemas/*.schema.json`, `VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`, `VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`, `VeroScriptPackageManager/Resources/Schemas/*.schema.json`, `VeroScript/Public/VeroScriptCompileInputs.h`, `VeroScriptBuild/Private/VeroScriptBuild.cpp`, `Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | Outer `.vsapp` ZIP containers validate descriptor schema, `requirements.coreVersion` exact Core match, and dependency lock identity (`source` entries compile under that Core; `compiled-image` entries also validate Layer 3 `VSPK`). Bump `formatVersion` or proof/cache tags (`vs-env-vsbc-v2`, `vs-env-proof-v1`, `CompileInputProofVersion`, `cacheRevision`) on incompatible schema, lock, or cache-key rule changes. |

## Disk incremental cache (`CORE-11`, `VSIC v3`)

`CORE-11` and `INC-01..06` maintain an independent local disk incremental compilation cache that is separate from `.vsbc` startup caches, `.vslib`/`.vsapp` (`VSPK`) images, and outer `.vsapp` ZIP containers:

- **Shard layout & header**: Per-module shard files named `mod_<sha256_24>.vsic` with `Magic = "VSIC"`, `FormatVersion = 3`, the build-time `VEROSCRIPT_CORE_IMPLEMENTATION_ID` contract string, a SHA-256 payload digest, and pointer-free `FRelocatableFunctionRecord` entries carrying `ProofFormatVersion`, `ProgramSurfaceDigest`, `ParameterScopeDigest`, full local-static constant metadata, and transitive compile-time dependency proofs. Legacy `VSIC v1` and `VSIC v2` shards automatically invalidate and upgrade cleanly.
- **Persistence, eviction & session budgets**: Writes use atomic temporary-file creation followed by rename. Directory size is bounded by `FCompileOptions::IncrementalCacheMaxBytes` (default `64 MiB`) using modification-time (mtime) eviction, and `FCompileReuseSession` supports configurable in-memory reuse budgets via `FCompileReuseSessionOptions` (PIMPL constructor overload).
- **Silent in-memory fallback**: Contract/version mismatch, shard corruption, `Cacheable = false` compile processors, compilation warnings, or a read-only/unwritable cache directory automatically invalidate the shard or silently fall back to in-memory compilation without failing the build.
- **Frozen ABI/format boundary**: `VSIC v3` is strictly a local compiler cache contract; it does **not** alter frozen `VSBC` bytecode format, `.vsapp`/`.vslib` (`VSPK`) package structure, or C Interop ABI `0x102`.

## Dynamic GUI extension bridge ABI (`GUI-28`)

Dynamically loaded `vs-gui-*` extension packages (`VeroScriptGuiMedia`, `VeroScriptGuiCEF`, `VeroScriptGuiWebView`) bind to `VeroScriptGui` through the narrow bridge defined in `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiExtensionBridge.h`:

- **Entry point & version**: Extensions export `veroscript_gui_extension_query` (`GuiExtensionQuerySymbol`) and validate `GuiExtensionBridgeAbiVersion = 1` on both `FGuiExtensionHostBridge` and `FGuiExtensionDescriptor`.
- **Binary compatibility fingerprint**: `FGuiExtensionDescriptor` carries `PointerSize` (`sizeof(void*)`) and `BuildAbiFingerprint` from `GetGuiExtensionAbiFingerprint()` (compiler, CRT/stdlib, and pointer width) so mismatched dynamic extension binaries fail cleanly before initialization.

## Verification rules

1. Keep `VEROSCRIPT_BC_MAGIC` permanently fixed at `"VSBC"` (`0x43425356`); never introduce variant magic bytes such as `VSB2`.
2. Any breaking bytecode or package semantic boundary must be validated bidirectionally (old reader rejecting new artifacts and new reader rejecting old artifacts) plus automatic `.vsbc` startup cache invalidation and rebuild.
3. Run `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` whenever modifying any contract file above.

<!-- docs-navigation -->

---

[Developer documentation](index.md)

Language: [en-US](version-contracts.md) · [de-DE](../de-DE/version-contracts.md) · [es-ES](../es-ES/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [it-IT](../it-IT/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [pt-BR](../pt-BR/version-contracts.md) · [ru-RU](../ru-RU/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
