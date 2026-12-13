# Lokalisierungsressourcen und Bereitstellung

Diese Seite richtet sich an Katalog-Maintainer sowie Build- und Paketautoren. Für Sprachauswahl, eigene Kataloge und SDK-Nutzung siehe [Lokalisierung von Diagnosen](../../User/de-DE/localization.md).

## Quelleigentümerschaft und Bereitstellung

Quellkataloge gehören zu jedem Modul oder Bereich unter `Resources/Localization/<culture>/`. Nur Meldungen, die von mehreren Python-Werkzeugen verwendet werden, gehören zum gemeinsamen Python-Bereich. Builds und Pakete stellen die von ihren Abhängigkeiten benötigten Kataloge im bereitgestellten Verzeichnis `localization/` zusammen. Runtime-/Core-SDK-Pakete enthalten CLI-, Tooling-, LSP-, DAP- und Interop-Abhängigkeiten; WebAssembly enthält Core- und C++-Einbettungskataloge; Python-Pakete enthalten Core-, C++-, Interop- und Python-Werkzeugkataloge. IDE- und Installer-UI-Kataloge bleiben separat.

```text
VeroScript/Resources/Localization/<culture>/
  language.json, runtime.json, shared.json, host-binding.json, memory.json, i18n.json
Extensions/Language/Cpp/VeroScriptCpp/Resources/Localization/<culture>/embedding.json
VeroScriptInterop/Resources/Localization/<culture>/interop.json
VeroScriptTooling/Resources/Localization/<culture>/
  tooling.json, lsp.json, dap.json
Extensions/Language/Python/Resources/Localization/<culture>/python-tools.json
Extensions/Language/Python/VeroScriptPythonFrontend/Resources/Localization/<culture>/python-frontend.json
Extensions/Language/Python/VeroScriptPythonBindGen/Resources/Localization/<culture>/python-bindgen.json
Extensions/Language/Python/VeroScriptPythonTranspiler/Resources/Localization/<culture>/python-transpiler.json
Extensions/Language/Python/VeroScriptPythonAot/Resources/Localization/<culture>/python-aot.json
VeroScriptInstaller/App/Resources/Localization/<culture>/
```

Bei direkter Ausführung aus einem Quell-Checkout entdeckt der Kern seine eigenen Kataloge, und jedes SDK- oder Tooling-Modul fügt sein eigenes Verzeichnis `Resources/Localization` hinzu. Explizit geladene und bereitgestellte Kataloge bleiben maßgeblich; Quellressourcen ergänzen keinen erfolgreich geladenen Ersatz.

## Quellerkennung

`VERO_LOCALIZATION_DIR` wählt ein vollständiges Lokalisierungs-Stammverzeichnis aus. Ist die Variable nicht gesetzt oder kann nicht geladen werden, prüft der Kern der Reihe nach die folgenden Orte und stoppt beim ersten gültigen Baum:

1. `localization` neben der ausführbaren Datei, danach `../assets/localization` relativ zum Verzeichnis der ausführbaren Datei;
2. bis zu acht übergeordnete Verzeichnisse des Ausführungsverzeichnisses: jeweils `localization`, danach die Kernkataloge eines an diesem übergeordneten Verzeichnis oder unter seinen unmittelbaren Repository-Kindern entdeckten Quellmoduls;
3. `localization` im aktuellen Arbeitsverzeichnis;
4. Quellmodul-Erkennung im aktuellen Verzeichnis, seinem übergeordneten Verzeichnis und dem darüberliegenden Verzeichnis; ein entdecktes Modul steuert `VeroScript/Resources/Localization` bei.

Die Quellerkennung akzeptiert ein Modul mit `VeroScript/Public/VeroScriptVersion.h` oder ein Repository mit `CMakeLists.txt` und genau einem solchen unmittelbaren Kind. Das äußere Verzeichnis darf umbenannt sein; ein fehlendes oder mehrdeutiges Quellmodul wird ignoriert. `InitializeModuleFromEnvironment` fügt einen modulrelativen Baum `Resources/Localization` nur hinzu, nachdem die Initialisierung Quellkataloge ausgewählt hat. Erfolgreich geladene explizite oder bereitgestellte Bäume behalten ihren eigenen Ressourcensatz.

## Release-Prüfungen

- Jede Distribution muss ein vollständiges und gültiges `en-US`-Verzeichnis enthalten;
- jede zusätzliche von einem Release benötigte Sprache muss kopiert, eingebettet oder mit dem Ziel-Host paketiert werden;
- übersetzte Kulturpfade und MessageIds müssen Teilmengen der englischen Basis sein;
- verwenden Sie nicht das alte domänenorientierte Layout `en.json`/`zh-CN.json`; das aktuelle Format lautet `<culture>/<component>.json`;
- Diagnose-IDs sind stabiler als Anzeigetext, daher sollten Hosts, LSP und DAP `MessageId` für Programmlogik verwenden;
- prüfen Sie nach dem Paketieren den verfügbaren Sprachsatz, den englischen Fallback für fehlende Schlüssel und die Platzhalterersetzung in Diagnosen.


## Mobile Ressourcen und Lokalisierung

Das gemeinsame mobile Kataloginventar, die Bereitstellungspfade und das explizite Ladeverfahren werden in [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/de-DE/index.md#mobile-localization) gepflegt.

Eigentümerschaft von Übersetzungspuffern, Fehler und Export-Wartung sind in [Interop](../../../../../VeroScriptInterop/Resources/Docs/Developer/de-DE/abi-and-lifetime.md#localization-abi) spezifiziert.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/localization-and-resources.md) · [de-DE](localization-and-resources.md) · [es-ES](../es-ES/localization-and-resources.md) · [fr-FR](../fr-FR/localization-and-resources.md) · [it-IT](../it-IT/localization-and-resources.md) · [ja-JP](../ja-JP/localization-and-resources.md) · [ko-KR](../ko-KR/localization-and-resources.md) · [pt-BR](../pt-BR/localization-and-resources.md) · [ru-RU](../ru-RU/localization-and-resources.md) · [zh-CN](../zh-CN/localization-and-resources.md) · [zh-TW](../zh-TW/localization-and-resources.md)
