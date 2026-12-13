# Core build and runtime assets

[Replaceable VM backends](vm-backends.md)

## Build target

See [Replaceable VM backends](vm-backends.md#vm-provider-assembly).

## Asset dependency

The target depends on `VeroScriptRuntimeAssets`. It stages catalogs with the shared `Resources/Tools/CMake/VeroScriptLocalization.cmake` deployment profile, removes obsolete catalog JSON files, copies changed catalogs, and copies standard-library files to the runtime output directory. The explicit dependency also applies to individual test targets so their catalog resources reflect the current sources.

The locale loader accepts `VERO_LOCALIZATION_DIR` and then searches deployed and source-checkout roots; see [Diagnostic localization](localization-and-resources.md) for the exact order. A valid tree requires an `en-US` baseline, qualified canonical BCP 47 culture directories and unique message IDs. Translated files and keys may be subsets of English and fall back to that baseline. Modules and standard-library roots can merge valid catalogs without overriding existing IDs. Available languages are discovered from loaded catalogs.

## Compatibility

Public bytecode, package, diagnostic, host-binding, and locale behavior is
independent of whether asmjit is enabled. Architecture-specific native leaves
must be described as execution capabilities, not as a new language or bytecode
version.

## Build infrastructure and source catalog extension

The standalone repository owns the helpers under `Resources/Tools/CMake`; use these paths directly from the repository root, without a `Script/` prefix. `InitializeModuleFromEnvironment` is declared in the public locale API and uses a path relative to the discovered source module, for example `VeroScriptTooling` or `Extensions/Language/Cpp/VeroScriptCpp`. It merges without overriding existing IDs only when the core selected source catalogs. An explicit catalog replacement clears that source-discovery state. `VeroScriptLocaleSourceTests` verifies renamed-module discovery and module catalog extension.

- [Localization resources and deployment](localization-and-resources.md)

<a id="source-core-sdk-selection"></a>

## Core SDK selection for adapter source builds

Json and the Network family use `vs_select_source_core` for script bindings. The helper also serves Core integrations in Image, Font, Stb, FontBackend, Gui and RmlUi. Without an explicit requirement, the helper uses the native version declared in `VeroScriptVersion.h` as the minimum. It checks an existing Core target first. If the build has no Core target, it looks for an installed SDK using the native version recorded by that SDK.

For source builds of the Json, Network, Http, WebSocket, P2P, Boost, Curl and DataChannel bindings, an unset or empty `VEROSCRIPT_<MODULE>_CORE_REQUIREMENT` requires the exact native Core version from `VeroScriptVersion.h` (`0.7.1` in this source). For a separate development build, use the uppercase module name, such as `VEROSCRIPT_JSON_CORE_REQUIREMENT`, to set an exact version (`0.7.1`), a minimum (`>=0.7.1`) or a range (`>=0.7.1 <0.8.0`). The upper bound is exclusive. Clear the cached value or set it to an empty string to restore the exact default. The selected Core target must provide its native contract and implementation identities.

Installed Bindings exports pin the selected Core SDK product version. The Json and Network family exports also check the Core implementation identity. GUI scripting also uses the C++ Runtime SDK built with that Core and records the C++ SDK's own product version. Runtime reuse of a compatible dynamic package is checked separately against its `requires.core`, target ABI and dependencies. Official installable modules use the exact release Core version in `requires.core` and pin the corresponding Core build in `target.coreBuild`.

<!-- docs-navigation -->

---

[Developer documentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/en-US/index.md)

Language: [en-US](build-and-assets.md) · [de-DE](../de-DE/build-and-assets.md) · [es-ES](../es-ES/build-and-assets.md) · [fr-FR](../fr-FR/build-and-assets.md) · [it-IT](../it-IT/build-and-assets.md) · [ja-JP](../ja-JP/build-and-assets.md) · [ko-KR](../ko-KR/build-and-assets.md) · [pt-BR](../pt-BR/build-and-assets.md) · [ru-RU](../ru-RU/build-and-assets.md) · [zh-CN](../zh-CN/build-and-assets.md) · [zh-TW](../zh-TW/build-and-assets.md)
