# Wartung der Bytecode-VM

Core verantwortet Sprachoperationen, Werte, logische Frames, Ausführungssteuerung, Bereinigung und Dispatch-Verträge. Dieses Modul verantwortet den vollständigen Interpreter in `Private/VeroScriptBytecodeVmExecution.cpp`, die Member-Ausführung sowie die Diagnose. Die statische Bibliothek und das dynamische Modul verlinken das Header-only-Target `VeroScriptExecutionContract`, keine zweite Core-Binärdatei. `BytecodeVm::CreateFactory` erhält Dienste vom tatsächlichen Eigentümer-Core.

`FVmInvocation` erhält bereits vorbereitete Core-Frames. Bewahren Sie dessen Domänen-/Kontext-/Programmgeneration, Aufruftoken und Frame-Grenze; bereiten Sie Argumente nicht doppelt vor und betreten Sie den Frame nicht zweimal. Setzen Sie `bEntered` vor der ersten semantischen Operation. `NotEntered` ist nur gültig, solange keine Ausführung begonnen hat. Continuations, Instrumentierung, Ausführungssteuerung sowie das Verhalten bei unvollständiger Bereinigung/Zurücksetzung bleiben Core-Verträge.

Jeder aktive Kontext besitzt eine Instanz; synchroner Wiedereintritt nutzt seine aktive Instanz. Das offizielle Backend unterstützt die Neubindung im Leerlauf innerhalb derselben Domäne und desselben Threads. Lösen Sie veraltete Programme vor dem Austausch und behalten Sie Factory/Modul bei, solange Instanzen existieren. Die allozierende Factory zerstört ihre Instanzen; der Query-Deskriptor stellt die Zerstörung der Factory im allozierenden Modul bereit.

Der dynamische Einstiegspunkt ist `veroscript_vm_query`. Validieren Sie vor der Verwendung der Factory die Produkt-`CoreVersion`, Deskriptorgröße, `BuildVmModuleAbi()`, ID/Version und Fähigkeiten. Die Produktkodierung ist `major:8/minor:8/patch:16`; sie unterscheidet sich von der C-ABI-Versionskodierung. Die generierte Implementierungsidentität verfolgt die Modulquelldateien. Übereinstimmung bei öffentlichen Headern, Compiler, STL, CRT, Plattform und Layout ist selbst bei identischen Produktversionszeichenfolgen erforderlich.

`VS_VEROSCRIPT_VM_VERSION` ist die numerische CMake-Cache-Einstellung `major.minor.patch` für das eigenständige VM-Produkt; ihr Standardwert ist `0.7.1`. Sie liefert das generierte `VEROSCRIPT_VM_VERSION`, Factory-/Modul-Versionsdeskriptoren sowie die installierte CMake-Paketversion. Vollständige Paketierer übergeben die registrierte `Vm`-Produktversion und lehnen veraltete Caches oder nicht übereinstimmende Artefakte ab. Halten Sie diese Produktversion getrennt von `CoreVersion`, Dienst-ABI sowie Implementierungs-/Header-Fingerabdrücken; eine Änderung der Version macht inkompatible Binärdateien nicht nutzbar.

Das eigenständige CMake-Projekt konsumiert ein installiertes `VeroScriptExecutionContract`; die Root-Integration stellt für Tests zusätzlich den tatsächlichen Core bereit. `VeroScriptVmBackendStaticTests` und optional `VeroScriptVmBackendDynamicTests` prüfen beide Formen. `Resources/Tests/Contract.cpp` und `Package.py` decken Vertrags- und Paketnutzung ab. Änderungen erfordern Prüfungen von Fähigkeiten, Fallback-vor-Eintritt, Wiedereintritt, Ausführungssteuerung, Bereinigung/Zurücksetzung, Eigentümer-Lebensdauern sowie installierten Konsumenten. iOS/Web bauen statische Assemblies; Desktop-Ergebnisse ersetzen keine Geräte-/Plattformvalidierung.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/de-DE/vm-backends.md)

<!-- docs-navigation -->

---

[Entwickler](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
