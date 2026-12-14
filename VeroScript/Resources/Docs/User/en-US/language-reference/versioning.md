# Versioning and compatibility


Version information affects source files, bytecode caches, application packages, library packages, and host bindings. A deployment should use mutually compatible language and runtime versions for all of these components.

Inspect the installed version with:

```powershell
veroscript --version
```

## File-format compatibility

The Core bytecode format has its own version. `veroscript --version` reports it alongside the native version. The Interop C ABI is `0.1.2` (`0x102`). WebAssembly uses its independent ABI `0.1.1`. Bytecode loaders require an exact format version and magic match. Rebuild `.vsbc`, `.vsapp`, and `.vslib` files made with older development builds from source; compatibility with those binaries is not provided.

- `.vs` is source and should normally be rechecked by the matching compiler;
- `.vsbc` is a bytecode cache and should not be treated as a cross-version distribution format;
- `.vsapp` is a runnable application package and must match its runtime and package version;
- `.vslib` is a library package whose public declarations, package version, and runtime must remain compatible.

After a version upgrade, run `--check` again, rebuild packages, and regenerate or validate native artifacts when using AOT or host bindings.

The current length and linear-index APIs use `int64`. Rebuild binary packages and bytecode caches produced before this change, even if `--version` reports the same product version. Use the matching standard library and regenerate AOT outputs when upgrading.

## Language boundaries

The current implementation does not provide script-pointer semantics; trailing `requires (...)` clauses, `concept` declarations, `template<Concept T>` shorthands (within the documented v1 scope), `__VA_OPT__` for variadic macros, lambda reference captures, reference returns, and runtime reflection are public capabilities. Graphical user interfaces are outside the core runtime. Treat the implemented capability list and version notes as authoritative instead of assuming that C++ syntax is automatically available.

## Host-binding compatibility

Use the installed SDK package version in `find_package(VeroScript ...)`. Precompiled bindings can require the exact SDK version and build they were built with. For installable native packages, `requires.core` checks the native Runtime version. Reuse also depends on the recorded ABI, target and dependencies. [Native package target requirements](../../../../../../VeroScriptPackageManager/Resources/Docs/User/en-US/authoring.md#native-package-targets)

Host bindings depend not only on function names but also on parameter types, return types, container-element types, key/value types, and host-object lifetime. When these boundaries change, update the binding catalog, host code, and script callers together, then repeat checking and runtime validation.

## Artifact, image, and cache format boundaries

Distinguish four separate layers when upgrading or deploying artifacts:

- **Outer `.vsapp` ZIP container**: Validated by `veroscript-app.json` and `veroscript-app.files.json`, including exact `requirements.coreVersion` target Core matching and dependency lock identity. A `source` entry compiles under that target Core; a `compiled-image` entry (`program/entry.bin`) additionally validates the embedded `VSPK` image.
- **Embedded `VSPK` binary package image**: Permanently fixed `VSPK` magic (`1.1`) used by `.vslib` libraries and compiled `.vsapp` entry images. Older incompatible `.vslib` and compiled `.vsapp` artifacts are rejected before load and must be rebuilt from source.
- **Managed `.vsbc` startup cache**: Permanently fixed `VSBC` magic with independent bytecode version (`0.7.1`). Stale `.vsbc` startup caches automatically invalidate and rebuild from source.
- **Local `VSIC v3` disk incremental cache**: Optional per-module compiler cache (`mod_<sha256_24>.vsic`, `FormatVersion = 3`, keyed by `VEROSCRIPT_CORE_IMPLEMENTATION_ID` and SHA-256 payload digest; distinct from compile-input proof version `CompileInputProofVersion = 3`). Legacy `VSIC v1`/`v2` shards and any mismatch, corruption, warning, or unwritable directory silently fall back to in-memory compilation without affecting `VSBC`, `VSPK`, or C Interop ABI `0x102`.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
