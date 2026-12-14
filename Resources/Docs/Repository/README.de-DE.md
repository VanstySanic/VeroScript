# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · **Deutsch** · [Español](README.es-ES.md) · [Français](README.fr-FR.md) · [Italiano](README.it-IT.md) · [日本語](README.ja-JP.md) · [한국어](README.ko-KR.md) · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-TW.md)

VeroScript ist eine plattformübergreifende, einbettbare Skriptsprache mit Compiler, Standardbibliothek, unabhängiger Bytecode-VM, optionalem nativem JIT und Befehlszeilenwerkzeugen. Sie bietet C++-Einbettung, eine C11-Prozess-ABI, Python-, C#- und Desktop-Java-SDKs, mehrsprachige Desktop- und Mobile-Integrationen sowie ein WebAssembly-SDK.

[Website](https://veroscript.org/) · [Quellcode](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## Schnellstart

VeroScript befindet sich in einer frühen Entwicklungsphase. Neue Versionen können inkompatible Änderungen einführen. Prüfen Sie vor einem Upgrade die [Versionshinweise](../Releases/de-DE/index.md) auf Kompatibilitätsänderungen und erforderliche Migrationsschritte.

1. Prüfen Sie die [Runtime-Downloads](https://github.com/VanstySanic/VeroScript/releases) für Ihr Betriebssystem und Ihre CPU-Architektur. Falls kein passendes Paket aufgeführt ist, lesen Sie die [Anleitung zum Erstellen aus dem Quellcode](../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/build-and-bundle.md).
2. [Installieren oder entpacken Sie die Runtime](../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md) und stellen Sie anschließend `veroscript` über `PATH` bereit.
3. [Führen Sie Ihr erstes Skript aus](../Tutorials/de-DE/getting-started/01-first-script.md) und prüfen Sie, ob im Terminal `Hello, World!` ausgegeben wird.

## Plattformen

| Bereitstellung | Zielkonfigurationen |
| --- | --- |
| Desktop-Runtime und Core-SDKs | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) |
| Host-Sprach-SDKs und -Adapter | C++, C (Interop), Python, C#, Java (Desktop-JVM) sowie [JavaScript, TypeScript, Lua, Rust und Visual Basic](../User/de-DE/toolchain/source-adapters.md) |
| Mobile-Einbettung | Native Android- und iOS-Adapter sowie C#-, Visual-Basic-, Python-, JavaScript/TypeScript- (React Native), Lua- und Rust-Mobile-Einbettung (experimentell) |
| Browser und WebAssembly-Hosts | WebAssembly-SDK |

Paketverfügbarkeit und Validierungsstatus variieren je nach Produkt und Version. Die zugehörigen Leitfäden, Abhängigkeiten und Backend-Fähigkeiten finden Sie in der [Plattformübersicht](../Overview/de-DE/index.md#cross-platform-deployment).

## Dokumentation

[Übersicht](../Overview/de-DE/index.md) · [Benutzerhandbuch](../User/de-DE/index.md) · [Tutorials](../Tutorials/de-DE/index.md) · [Beispiele](../../../VeroScript/Resources/Scripts/examples/README.md) · [Entwicklerhandbuch](../Developer/de-DE/index.md) · [Dokumentationsindex](../README.md) · [Versionshinweise](../Releases/de-DE/index.md) · [VeroScript 0.8.1](../Releases/de-DE/0.8.1.md)

## Repository

Runtime, Werkzeuge, optionale Dienste sowie Sprach-, Plattform- und Editor-Integrationen werden gemeinsam gepflegt. Jedes eigenständig nutzbare Modul besitzt eine Quell-README; detaillierte Leitfäden werden vom jeweiligen Modul unter `Resources/Docs` gepflegt.

[Quellstruktur](../source-layout.md) · [Beitragsrichtlinien](../Standards/de-DE/README.md) · [Release-Wartung](../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/release-validation.md#release-source-preparation)

## Entwicklungsansatz

Der überwiegende Teil des Codes dieses Projekts wurde mit KI-Unterstützung entwickelt. Der Maintainer ist für Projektpflege, Issue-Bearbeitung und Release-Entscheidungen verantwortlich.

VeroScript strebt zudem an, eine Skriptsprache zu sein, die sich gut für KI-gestütztes Schreiben und schnelle Iterationen eignet, und begrüßt Experimente mit Vibe Coding.

## Lizenz

Der eigene Code von VeroScript steht unter der [MIT-Lizenz](../../../LICENSE). Kommerzielle Nutzung, Änderung und Weiterverbreitung sind erlaubt. Kopien oder wesentliche Teile der Software, einschließlich binärer Distributionen, müssen den Urheberrechts- und Lizenzhinweis beibehalten. Geänderter Quellcode erfordert keine gesonderte Änderungskennzeichnung.

Release-Pakete enthalten den vollständigen Hinweis in `LICENSE`. Eine Einzeldatei-Anwendung kann den Hinweis einbetten und über eine Lizenzansicht oder einen Befehl bereitstellen; eine SPDX-Kennung oder ein Weblink allein ersetzt den Hinweis nicht.

Komponenten von Drittanbietern behalten ihre jeweiligen eigenen Lizenzen. Siehe [Hinweise zu Drittanbietern](../../Licenses/README.md).
