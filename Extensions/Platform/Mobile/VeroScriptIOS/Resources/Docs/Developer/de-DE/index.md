# iOS — Entwicklerdokumentation

iOS verantwortet den Objective-C/Objective-C++-Adapter und die statische XCFramework-Integration. Halten Sie UI-Dispatch und Anwendungslebenszyklus im Adapter beziehungsweise Host; bewahren Sie die Geräte-/Simulator-Identität in jedem Slice.

Gemeinsame Verantwortlichkeiten für eingebettete Builds, Lebensdauer, Paketausgaben und Lokalisierung werden unter [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/de-DE/index.md) gepflegt.

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py ios --out-root dist/mobile/ios
```

Die iOS-Paketierung erfordert macOS/Xcode, drei Slice-Builds sowie `LC_BUILD_VERSION`-, CPU- und Mindest-iOS-Prüfungen für jedes Archivobjekt. Lehnen Sie macOS- oder gemischte Plattformarchive ab. Tatsächliche Objective-C/Swift-App-Verlinkung, Signierung, Hintergrund-/Fortsetzungsverhalten, Abbruch und Ressourcenmessungen bleiben Release-Kriterien.

[Benutzerdokumentation](../../User/de-DE/index.md)

## Mobile Ressourcen und Lokalisierung

Das gemeinsame mobile Kataloginventar, die Bereitstellungspfade und der explizite Ladevorgang werden unter [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/de-DE/index.md#mobile-localization) gepflegt.

Eigentümerschaft von Übersetzungspuffern, Fehlerbehandlung und Export-Wartung sind unter [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/de-DE/abi-and-lifetime.md#localization-abi) spezifiziert.

<a id="ios-acceptance-evidence"></a>

Pflegen Sie Nachweise jeweils pro exakter Quell-/Artefaktidentität, Xcode- und SDK-Version, Deployment-Target, Laufzeit-Betriebssystem und Geräte-/Simulator-Architektur. Bauen Sie Geräte-`arm64` sowie Simulator-`arm64`/`x86_64` getrennt mit `CMAKE_SYSTEM_NAME=iOS` und dem passenden `iphoneos`- bzw. `iphonesimulator`-Sysroot; eingebettete Builds nutzen statisches Interop. Validieren Sie die zusammengeführten Archive und das XCFramework, bevor Sie sie aus Objective-C++-, Swift-, C-ABI- und statischen AOT-Anwendungen heraus nutzen. Prüfen Sie Importe, NSError-/Factory-Bridging, Bundle-Ressourcen, schreibbare Cache-Wiederverwendung, Ablehnung von Berechtigungen, Abbruch, Parsing/Wiederherstellung bei kleinem Stack, ARC-Lebensdauer sowie Hintergrund-/Fortsetzungsverhalten in einer echten Anwendung. Ein kompilierter Geräte-Slice ist keine Ausführung auf physischen Geräten; Simulator-Signierung und Screenshots qualifizieren weder Geräte-Signierung noch natives Metal oder Leistung. Das Kompilieren gegen mindestens iOS 15.0 ersetzt keine Laufzeitvalidierung unter iOS 15. Bewahren Sie tatsächliche Belege und Quellunterschiede in temporären Nachweisen auf, nicht als datierte Statusabsätze in den Handbüchern; vorhandene Simulator-Belege genehmigen niemals automatisch einen späteren Build.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
