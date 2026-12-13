# VeroScript – Gesamtübersicht

[Quellcode auf GitHub](https://github.com/VanstySanic/VeroScript)

Diese Übersicht verbindet Sprache, Werkzeuge, Host-SDKs und Wartungsleitfäden nach Aufgabenstellung. Folgen Sie den Modulreferenzen für detaillierte Semantik, APIs und Grenzen; modulübergreifende Zusammenhänge und Lesepfade werden hier gepflegt.

<a id="cross-platform-deployment"></a>

## Plattformübergreifende Bereitstellung

| Bereitstellung | Zielkonfigurationen | Leitfaden |
| --- | --- | --- |
| Desktop-Runtime und SDKs | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) | [Installation und Verteilung](../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md) |
| Mobile-Einbettung | Native Android- und iOS-Adapter sowie C#-, Visual-Basic-, Python-, JavaScript/TypeScript-, Lua- und Rust-Mobile-Einbettung (experimentell) | [Mobile-SDK](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md) |
| Browser / WebAssembly | WebAssembly | [WebAssembly-SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md) |

Wählen Sie ein Release-Paket für Ihr Betriebssystem und Ihre CPU-Architektur. Paketverfügbarkeit und Validierungsstatus variieren je nach Produkt und Version; prüfen Sie die jeweiligen Plattformhinweise zu Abhängigkeiten, verfügbaren Backends und Bereitstellungsanforderungen.

## Lesepfad wählen

| Ziel | Einstieg | Weiterführend |
| --- | --- | --- |
| Skripte schreiben und ausführen | [Einführung](../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md) → [Sprachgrundlagen](../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/index.md) | [CLI](../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md), [Standardbibliothek](../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/index.md), [Beispielindex](../../../../VeroScript/Resources/Docs/User/de-DE/examples.md) |
| Installieren, aktualisieren oder verteilen | [Installation und Verteilung](../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md) | [Pakete](../../../../VeroScriptCli/Resources/Docs/User/de-DE/packages.md), [CLI-Referenz](../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) |
| Skripte in einen Host einbetten | Unten ein SDK auswählen | [Interop-Grenzen](../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md), [Toolchain und Integration](../../User/de-DE/toolchain/index.md) |
| Bearbeiten, diagnostizieren und debuggen | [CLI-Referenz](../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) | [LSP](../../../../VeroScriptTooling/Resources/Docs/User/de-DE/lsp.md), [Debugging](../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md), [Diagnose-Lokalisierung](../../../../VeroScript/Resources/Docs/User/de-DE/localization.md) |
| Implementierung entwickeln oder warten | [Entwickler-Lesepfad](#developer-reading-path) | [Alle Entwicklerhandbücher](../../Developer/de-DE/index.md) |

Bestätigen Sie die installierten Komponenten und Versionen, bevor Sie ein Ausführungs-Backend, Host-Bindungen oder eine Paketkonfiguration wählen. Befehle und SDK-Beispiele erfordern die entsprechenden Komponenten; Referenzdokumentation ersetzt keine Build- und Laufzeit-Abnahmeprüfungen.

## Host-SDK auswählen

| Host | Benutzerreferenz | Wartungseinstieg |
| --- | --- | --- |
| Natives C++ | [C++-SDK](../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/index.md) | [C++-Module](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/de-DE/index.md) |
| C-ABI oder eigener Host | [Interop-SDK](../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md) | [ABI und Lebensdauer](../../../../VeroScriptInterop/Resources/Docs/Developer/de-DE/abi-and-lifetime.md) |
| CPython | [Python-SDK](../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/index.md) | [Python-Module](../../../../Extensions/Language/Python/Resources/Docs/Developer/de-DE/index.md) |
| .NET / C# | [C#-SDK](../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/index.md) | [C#-Module](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/de-DE/index.md) |
| Desktop-JVM / Java | [Java-SDK](../../../../Extensions/Language/Java/Resources/Docs/User/de-DE/index.md) | [Java-Modul](../../../../Extensions/Language/Java/Resources/Docs/Developer/de-DE/index.md) |
| JavaScript / TypeScript (Node.js & React Native) | [Sprachadapter – JavaScript / TypeScript](../../User/de-DE/toolchain/source-adapters.md#javascript) | [Adapter-Wartung](../../Developer/de-DE/source-adapters.md#javascript) |
| Lua 5.4 (Desktop & Mobile) | [Sprachadapter – Lua](../../User/de-DE/toolchain/source-adapters.md#lua) | [Adapter-Wartung](../../Developer/de-DE/source-adapters.md#lua) |
| Rust (Desktop & Mobile) | [Sprachadapter – Rust](../../User/de-DE/toolchain/source-adapters.md#rust) | [Adapter-Wartung](../../Developer/de-DE/source-adapters.md#rust) |
| Visual Basic (.NET Desktop & Mobile) | [Sprachadapter – Visual Basic](../../User/de-DE/toolchain/source-adapters.md#visual-basic) | [Adapter-Wartung](../../Developer/de-DE/source-adapters.md#visual-basic) |
| Android & iOS (Natives Mobile) | [Mobile-SDK](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md) | [Mobile-Modul](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/de-DE/index.md) |
| Browser / WebAssembly | [WebAssembly-SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md) | [WebAssembly-Modul](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/de-DE/index.md) |

Prüfen Sie den Vertrag des gewählten SDKs hinsichtlich Werten, Handles, Callbacks, Threading und Freigabe. Unterstützte Quellteilmengen, AOT-Einschränkungen und Zielumgebungen werden in der jeweiligen Moduldokumentation definiert; ein Sprachname allein begründet keine Kompatibilität.

<a id="developer-reading-path"></a>

## Entwickler-Lesepfad

1. Lesen Sie [Kernarchitektur und Pipeline](../../../../VeroScript/Resources/Docs/Developer/de-DE/architecture-and-pipeline.md) und [Ausführung und Zustand](../../../../VeroScript/Resources/Docs/Developer/de-DE/execution-and-state.md) für Kompilierungs-, Ausführungs- und Zustandsgrenzen; fahren Sie mit [JIT und Nebenläufigkeit](../../../../VeroScript/Resources/Docs/Developer/de-DE/jit-and-concurrency.md) fort, wenn Sie an Backends oder Nebenläufigkeit arbeiten.
2. Verfolgen Sie Host-Grenzen über [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/de-DE/index.md), [C++-Sitzungen](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/de-DE/session.md) und die jeweiligen Sprachadapter-Leitfäden.
3. Verfolgen Sie Werkzeuggrenzen über [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/de-DE/index.md) und [Tooling-Protokolle](../../../../VeroScriptTooling/Resources/Docs/Developer/de-DE/architecture-and-protocols.md).
4. Prüfen Sie vor einem Release [Build und Assets](../../../../VeroScript/Resources/Docs/Developer/de-DE/build-and-assets.md), [Installer-Build und Bündelung](../../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/build-and-bundle.md) sowie das [Verfahren zur Release-Validierung](../../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/release-validation.md).

Frühere Validierungsergebnisse gelten nur für die jeweils protokollierten Quellen, Artefakte und Umgebungen. Folgen Sie dem [Verfahren zur Release-Validierung](../../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/release-validation.md) für Produkt-Builds, Integritätsprüfungen und Laufzeit-Abnahmeprotokolle; bewahren Sie Nachweise in ignorierten Ausgabeverzeichnissen auf.

## Dokumentation und Veröffentlichung

Nutzen Sie den [Benutzereinstieg](../../User/de-DE/index.md) für die vollständige Modulübersicht. Dokumentationszuständigkeiten, lokalisierte Pflege, Validierungsbefehle sowie die Paketierung von All/User werden im [Leitfaden zur Dokumentationspflege](../../Developer/de-DE/index.md) beschrieben.

Veröffentlichte Dokumentlinks und Anker funktionieren offline; Quellcodeverweise und externe Websites erfordern eine Netzwerkverbindung. Verwenden Sie die Sammlung User für Nutzung und Tutorials und All für Wartungsleitfäden und Standards. Keine der beiden Sammlungen enthält History.

[Benutzerdokumentation](../../User/de-DE/index.md) · [Entwicklerdokumentation](../../Developer/de-DE/index.md)

<!-- locale-navigation -->

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
