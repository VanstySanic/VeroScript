# VeroScript

<!-- locale-navigation -->

**English** · [Deutsch](Resources/Docs/Repository/README.de-DE.md) · [Español](Resources/Docs/Repository/README.es-ES.md) · [Français](Resources/Docs/Repository/README.fr-FR.md) · [Italiano](Resources/Docs/Repository/README.it-IT.md) · [日本語](Resources/Docs/Repository/README.ja-JP.md) · [한국어](Resources/Docs/Repository/README.ko-KR.md) · [Português](Resources/Docs/Repository/README.pt-BR.md) · [Русский](Resources/Docs/Repository/README.ru-RU.md) · [简体中文](Resources/Docs/Repository/README.zh-CN.md) · [繁體中文](Resources/Docs/Repository/README.zh-TW.md)

VeroScript is a cross-platform, embeddable scripting language with a compiler, standard library, independent bytecode VM, optional native JIT, and command-line tools. It provides C++ embedding, a C11 process ABI, Python, C#, and desktop Java SDKs, multi-language desktop and mobile integrations, and a WebAssembly SDK.

[Website](https://veroscript.org/) · [Source code](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## Quick start

VeroScript is in early development. New releases may introduce breaking changes. Before upgrading, check the [release notes](Resources/Docs/Releases/en-US/index.md) for compatibility changes and any required migration steps.

1. Check [Runtime downloads](https://github.com/VanstySanic/VeroScript/releases) for your operating system and CPU architecture. If no matching package is listed, see the [source build guide](VeroScriptInstaller/Resources/Docs/Developer/en-US/build-and-bundle.md).
2. [Install or extract the Runtime](VeroScriptInstaller/Resources/Docs/User/en-US/index.md), then make `veroscript` available on `PATH`.
3. [Run your first script](Resources/Docs/Tutorials/en-US/getting-started/01-first-script.md) and look for `Hello, World!` in your terminal.

## Platforms

| Deployment | Target configurations |
| --- | --- |
| Desktop Runtime and Core SDKs | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) |
| Host language SDKs and adapters | C++, C (Interop), Python, C#, Java (desktop JVM), plus [JavaScript, TypeScript, Lua, Rust, and Visual Basic](Resources/Docs/User/en-US/toolchain/source-adapters.md) |
| Mobile embedding | Android and iOS native adapters, plus C#, Visual Basic, Python, JavaScript/TypeScript (React Native), Lua, and Rust mobile embedding (experimental) |
| Browsers and WebAssembly hosts | WebAssembly SDK |

Package availability and validation status vary by product and release. See the [platform overview](Resources/Docs/Overview/en-US/index.md#cross-platform-deployment) for the corresponding guides, dependencies and backend capabilities.

## Documentation

[Overview](Resources/Docs/Overview/en-US/index.md) · [User guide](Resources/Docs/User/en-US/index.md) · [Tutorials](Resources/Docs/Tutorials/en-US/index.md) · [Examples](VeroScript/Resources/Scripts/examples/README.md) · [Developer guide](Resources/Docs/Developer/en-US/index.md) · [Documentation index](Resources/Docs/README.md) · [Release notes](Resources/Docs/Releases/en-US/index.md) · [VeroScript 0.7.1](Resources/Docs/Releases/en-US/0.7.1.md)

## Repository

The runtime, tools, optional services and language/platform/editor integrations are maintained together. Each independently used module has a source README; detailed guides are maintained by the owning module under `Resources/Docs`.

[Source layout](Resources/Docs/source-layout.md) · [Contribution standards](Resources/Docs/Standards/en-US/README.md) · [Release maintenance](VeroScriptInstaller/Resources/Docs/Developer/en-US/release-validation.md#release-source-preparation)

## Development approach

The vast majority of this project's code was developed with AI assistance. The maintainer is responsible for project maintenance, issue handling, and release decisions.

VeroScript also aims to be a scripting language suited to AI-assisted authoring and rapid iteration, and welcomes experimentation with vibe coding.

## License

VeroScript's own code is released under the [MIT License](LICENSE). Commercial use,
modification, and redistribution are permitted. Copies or substantial portions
of the software, including binary distributions, must retain the copyright and
license notice. Modified source does not require a separate change label.

Release packages carry the complete notice in `LICENSE`. A single-file
application may embed the notice and expose it through a license view or
command; an SPDX identifier or a web link alone does not replace the notice.

Third-party components retain their own licenses. See
[third-party notices](Resources/Licenses/README.md).
