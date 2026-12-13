# WebAssembly-Build- und Artefaktvertrag

## Build- und Prüfwerkzeuge

Bauen Sie die Engine mit Emscripten und CMake. Die verifizierte Emscripten-SDK-Version ist `4.0.23`.
Für die Verifizierung sind Node.js 20 oder neuer mit npm sowie ein Chromium-Browser erforderlich. Die verifizierte Node.js-Version ist `24.19.0`.

## Emscripten-Module

Das WebAssembly-CMake-Target verlinkt `VeroScriptWebAssembly` mit Core und erzeugt zwei ausführbare Module
aus dem gemeinsamen Moduleinstiegspunkt: `veroscript-engine` mit Unterstützung für interaktive Eingabe
und `veroscript-engine-fast` ohne diese Unterstützung. Beide betten `stdlib/` und
`localization/` in das virtuelle Dateisystem ein.

Die generierten Module exportieren Allokationsfunktionen, Abfragen für die WebAssembly-ABI-Version und
Thread-Fähigkeiten, Erstellungs-/Zerstörungsfunktionen, Sprachauswahl, Katalogerkennung,
Quellcode-Ausführung/-Prüfung, Quellcode-Optionen sowie Einstiegspunkte für interaktive Kontexte. Die
Exportliste ist Bestandteil des generierten SDK-Vertrags.

## SDK-Quellcodegenerierung

Der Build kopiert den TypeScript-Quellcode und die Deklarationen in das WebAssembly-Ausgabeverzeichnis.
Native öffentliche Header, generierte TypeScript-Deklarationen und Paritätstests
müssen übereinstimmen. Eine generierte Datei darf nicht manuell bearbeitet werden, um eine Abweichung zu verdecken.

Regenerieren Sie Deklarationen vom Repository-Stammverzeichnis aus mit dem SPDX-Hinweis und Tab-Einrückung über den folgenden Befehl. Führen Sie anschließend `npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run typecheck` aus, um die Parität zu prüfen.

```sh
npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run generate:declarations
```

## Release-Prüfungen

Das Artefakt-Audit erfordert den vollständigen Satz aus interaktiven und Fast-Modulen, generierten
Deklarationen sowie dem SDK-Quellcode. Browser-Smoketests prüfen Headless-Ausführung,
interaktive Eingabe, Event-Loop-Verhalten, Web-Worker-Ausführung und Worker-Beendigung.
Größenbudgets sind Grenzwerte für die Release-Prüfung, keine ABI-Limits.

## Export- und Deklarationsparität

Die generierte Emscripten-Exportliste muss die Abfrage der Thread-Fähigkeiten,
Sprach- und Katalogabfragen, Quellcode-Options-/Kontextaufrufe, Erstellung/Ausführung/Zerstörung
kompilierter Programme, interaktive Programmausführung sowie Kontextprüfungen enthalten.
Die TypeScript-Bindung muss additive Exporte für kompilierte Programme per Feature-Erkennung abfragen,
damit Artefakte aus früheren Versionen ohne diese Fähigkeit nutzbar bleiben, ohne
nicht unterstützte Operationen vorzutäuschen.

Browser-Tests müssen ausgeliehene Arrays virtueller Dateien, Wiederverwendung und Bereinigung von Programm-Handles,
frischen Zustand pro Programmlauf, interaktive Eingabe während einer Programmunterbrechung,
Spracherkennung und -auswahl, Lebensdauer von Ergebniszeigern sowie den
Thread-Fähigkeitszweig abdecken. Keine dieser Prüfungen ändert den Sprach- oder Bytecode-Versionsvertrag.

## Interaktiver Stack-Arbeitsbereich

Die interaktive Engine alloziiert bei einer Unterbrechung der Ausführung einen 1-MiB-Asyncify-Sicherungsstack aus dem Wasm-Heap und gibt ihn nach der Wiederherstellung wieder frei. Dies unterstützt das Warten auf Eingaben innerhalb verschachtelter gebundener Methodenaufrufe. Tiefer nativer Wiedereintritt unterliegt weiterhin dem Aufrufstack des Hosts. Die Fast-Engine besitzt keinen Asyncify-Arbeitsbereich.

Der Sicherungsstack ist vom 16-MiB-C/C++-Stack getrennt und bewahrt native Frames, wenn gebundene Methoden erneut in die VM eintreten. Release-Gates unterbrechen und stellen 32 verschachtelte gebundene Methodenaufrufe zweimal bei der Quellcode- und kompilierten Programmausführung sowohl mit `vm` als auch mit `mixed` wieder her. Sie prüfen zudem, dass Core 128 verschachtelte native Wiedereintritte mit `diag.call_stack_overflow` ablehnt, bevor Eingabe angefordert wird, und dasselbe Programm anschließend mit geringerer Verschachtelung in Node und Chromium erfolgreich erneut ausführt.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/build-and-artifacts.md) · [de-DE](build-and-artifacts.md) · [es-ES](../es-ES/build-and-artifacts.md) · [fr-FR](../fr-FR/build-and-artifacts.md) · [it-IT](../it-IT/build-and-artifacts.md) · [ja-JP](../ja-JP/build-and-artifacts.md) · [ko-KR](../ko-KR/build-and-artifacts.md) · [pt-BR](../pt-BR/build-and-artifacts.md) · [ru-RU](../ru-RU/build-and-artifacts.md) · [zh-CN](../zh-CN/build-and-artifacts.md) · [zh-TW](../zh-TW/build-and-artifacts.md)
