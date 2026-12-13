# WebAssembly-ABI, Artefakte und Release-Vertrag

## Drei öffentliche Schnittstellen

`VeroScriptWebAssembly.h` ist die C++-Fassade, `VeroScriptWebAssemblyC.h` ist die WebAssembly-C-ABI, und der TypeScript-Wrapper samt Deklarationen bildet das Browser-SDK. Halten Sie gemeinsame Ergebnisfelder, Backend-Namen, Sprachkennungen und das Eingabeverhalten über diese Schnittstellen hinweg konsistent. Die separate native Interop-ABI definiert nicht die WebAssembly-ABI.

## Namen und Kompatibilität

Verwenden Sie Modul und CMake-Target `VeroScriptWebAssembly`, den C++-Namensraum `VeroScript::WebAssembly` und den TypeScript-Einstiegspunkt `veroscript-webassembly.ts`. Das SDK-Archiv heißt `VeroScriptWebAssemblySDK`; der Installer heißt `VeroScriptWebAssemblyInstaller`. Bewahren Sie die C-ABI-Namen `vero_web_*`, `VeroWeb*` und `VERO_WEB_*` in der ABI-Version `0.1.1`. Das Installer-Profil `web`, die Komponente `web-sdk` und die Produkt-ID `dev.veroscript.web` kennzeichnen bestehende Installationsdatensätze.

## Artefakte und Release-Verifizierung

Veröffentlichen Sie den vollständigen Satz aus acht Dateien: die `.mjs`/`.wasm`-Paare für interaktiv und Fast, Wrapper `.ts`/`.d.ts` sowie beide Engine-Deklarationen `.d.mts`. Dateien der Standardbibliothek und Lokalisierung sind im virtuellen Dateisystem eingebettet. Führen Sie eine Typprüfung der Bindungen und Deklarationen durch, prüfen Sie das vollständige Inventar und testen Sie das generierte SDK in Headless-Chromium einschließlich interaktiver Eingabe, Web Workern und Worker-Beendigung. Das Artefakt-Audit erzwingt Release-Download-Budgets von 17 MiB für interaktives Wasm und 11 MiB + 64 KiB für Fast-Wasm. Dies sind Release-Grenzen, keine ABI-Limits; eine bestandene Quellprüfung allein stellt keine Browser-Abnahme dar.

Die aktuelle Basislinie umfasst exakte Numerik sowie verschachtelte, lokale und generische Typbereiche.

Das Web-Produkt bindet `VeroScriptBytecodeVm` statisch ein. Quellprüfungen, Compiler-Erweiterungen, direkte Ausführungen und wiederverwendbare Programme nutzen diesen explizit ausgewählten Interpreter.

Beide Wasm-Engines unterstützen initialisierte Captures, `mutable`-Closures und lokale `static`-Variablen über Core. Wert-Captures sind standardmäßig schreibgeschützt; kopierte Funktionswerte teilen ihre Umgebung, während eine neue Lambda-Auswertung eine neue Umgebung erzeugt. Lokale `static`-Variablen werden bei der ersten Verwendung initialisiert und nach einem Initialisierungsfehler erneut versucht. Jeder Programmlauf startet frisch einschließlich seiner lokalen `static`-Variablen; dies gilt auch für interaktive Läufe. Die Web-ABI und die TypeScript-API bleiben unverändert.

## ABI und Lokalisierung

Semantische Laufzeitversion, WebAssembly-ABI-Version, Bytecode-Version, Fähigkeits-Flags und ausgewählte Sprache sind getrennte Werte. Ermitteln Sie verfügbare BCP-47-Katalogkennungen zur Laufzeit. Übersetzen Sie keine API-Bezeichner, Protokollfelder, Diagnose-IDs oder Versionen und leiten Sie kein Verhalten aus einer festen Sprachenzahl ab.

## Programm- und Eingabefähigkeiten

Halten Sie C-ABI-Exporte, TypeScript-Deklarationen und Fähigkeitserkennung in Übereinstimmung. Einmal-Kompilieren erfordert Exporte für Kompilieren, Ausführen und Zerstören; die interaktive Programmausführung erfordert zusätzlich den interaktiven Asyncify-Export. Ein fehlender additiver Export bedeutet, dass die Fähigkeit nicht verfügbar ist; erfinden Sie niemals ein Programm-Handle.

Quellkontext-Arrays enthalten übereinstimmende Anzahlen von UTF-8-Pfaden und -Quellen, die nur für den Aufruf ausgeliehen werden. Programm-Handles gehören zu ihrer erzeugenden Laufzeit und können nicht zwischen Laufzeitinstanzen verschoben werden. Das Ergebnis-JSON enthält Diagnosen, Ausgabe, angeforderte Backend-Richtlinie, Zeitmessungen und JIT-Zähler. Die Release-Verifizierung muss Handle-Wiederverwendung, frischen Zustand pro Lauf, Zerstörung, interaktive Unterbrechung und Sprachauswahl abdecken.

<a id="web-execution-policy"></a>

Die veröffentlichten Module wählen kein JIT-Backend aus. `vm` interpretiert Bytecode; `mixed` bleibt der Standard und führt ebenfalls über die VM aus. `jit` liefert die strukturierte Diagnose `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory`, bevor Anwendungsinitialisierer oder `main` ausgeführt oder Eingaben angefordert werden. Native JIT-Ausführungsstufen gehören zu `Modules/Execution/VeroScriptAsmJit`; Web-Module enthalten dieses JIT-Backend weder noch laden sie es dynamisch. Bestehende Aufrufer, die `jit` verwendet haben, müssen `vm` oder `mixed` wählen. Die Richtliniennamen und C-ABI-IDs bleiben stabil; `result.backend` verzeichnet die angeforderte Richtlinie, und alle JIT-Zähler sind Null.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/release-contract.md) · [de-DE](release-contract.md) · [es-ES](../es-ES/release-contract.md) · [fr-FR](../fr-FR/release-contract.md) · [it-IT](../it-IT/release-contract.md) · [ja-JP](../ja-JP/release-contract.md) · [ko-KR](../ko-KR/release-contract.md) · [pt-BR](../pt-BR/release-contract.md) · [ru-RU](../ru-RU/release-contract.md) · [zh-CN](../zh-CN/release-contract.md) · [zh-TW](../zh-TW/release-contract.md)
