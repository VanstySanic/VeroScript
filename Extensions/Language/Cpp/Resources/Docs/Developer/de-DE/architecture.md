# Architektur der C++-Gruppe

## Abhängigkeitsrichtung

Die C++-Gruppe ist eine Adapter- und Toolchain-Schicht oberhalb von `VeroScript/`. `VeroScriptCpp` stellt Einbettungs- und Session-Operationen bereit. `VeroScriptCppAot` hängt direkt vom Kern ab. `VeroScriptCppFrontend` besitzt das gemeinsame C++17-Deklarationsmodell; `VeroScriptCppBindGen` und `VeroScriptCppTranspiler` nutzen dieses Modell unabhängig voneinander. Keiner der Konsumenten darf den Frontend-AST verändern, um seine eigene Absenkungsrichtlinie zu vereinfachen.

Der Kern bindet keine Header der C++-Tools ein. `VeroScriptInterop` ist eine separate, stabile C-ABI und keine Implementierungsabhängigkeit des C++-Frontends, von BindGen oder vom Transpiler. Die C++-Einbettungsschicht darf die öffentlichen Laufzeit- und Bindungsschnittstellen des Kerns verwenden.

## Native Debug-Grenze

`VeroScriptSessionDebug.h` definiert die C++-Session-Brücke, die von einem Host oder einer Tooling-Live-Domain genutzt wird. Die Session besitzt die Brückenregistrierung und begrenzt den gemeinsamen Debugger-Besitz auf ihre tatsächlichen Ausführungs-VMs. Code-Ersetzung/Rollback und Abbau benachrichtigen die Brücke; Abbau-VMs erben ihren Debugger bewusst nicht. Die Grenze exportiert entliehene Programm-, Bindungs-, Quellcode- und Ausführungskontextdaten. Der Host kopiert synchronisierte Metadaten und bedient eingereihte Debug-Befehle im Ausführungsthread an einem angehaltenen Safe Point. Es besteht keine Abhängigkeit von Cpp zu Tooling. Tooling besitzt die Domain-Registry, den DAP-Adapter und den Transport-Lebenszyklus; UE besitzt Editor/PIE, die Objekt-Lebensdauerintegration und die Pause-Richtlinie des Game-Threads.

`VeroScriptCppSessionDebugTests` überprüft Live-Argumentmutation, Objektaufrufe, vorgehaltene Callbacks, Interpreter-Auswahl, Reload-Rollback, Ausnahmebereinigung, Entfernen/Ersetzen der Brücke sowie die Befehlseinplanung im Protokoll-Thread. Diese öffentliche Grenze ändert das C++-Layout der Session: Native Hosts müssen mit dem SDK neu gebaut werden. `VeroScriptCppJitContractTests` verwendet eine unabhängige öffentliche Factory-Implementierung, um die explizite Backend-Auswahl über Konfiguration und Stream-Einstiegspunkte sowie den Übergang von aufgewärmtem Code zu echtem VM-Debugging und zurück nach dem Trennen zu überprüfen. Es hängt von keiner konkreten JIT-Implementierung ab. Der installierte SDK-Konsument prüft das Anhängen des Debuggers, Live-Mutation lokaler Variablen und die anschließende Ausführung nach dem Entfernen mithilfe exportierter Header und Bibliotheken. TCP-Beispieltests verwenden einen isolierten Kindprozess mit begrenzter E/A und geordnetem Herunterfahren; sie lösen keinen Server-Thread ab, der lokalen Session-Zustand entleiht.

## Quellcodestruktur

Jedes native Modul stellt unterstützte Header unter `Public/` bereit und hält Implementierungen sowie Tests unter `Private/`. CMake ermittelt die privaten Quelldateien rekursiv, schließt fokussierte Testquellen vom Bibliotheks-Target aus und erstellt Test-Executables separat. Ein öffentlicher Header muss in den Public-Header-Tests ohne Abhängigkeit von einem privaten Include-Pfad kompilieren.

## Gemeinsames Ausgabemodell

Das Frontend meldet Diagnosen mit Code, Meldung, Quellcodeposition sowie Token-/Deklarationsdaten. BindGen und Transpiler bewahren diese Diagnosen in ihren Ergebnisobjekten. Projektoperationen sammeln alle Eingaben ein, bevor Kataloge, Referenzen, Source Maps oder Manifeste erzeugt werden. Ausgabe-Hilfsfunktionen lehnen Pfade ab, die auf dieselbe Datei verweisen, und ersetzen Dateien erst, nachdem die gesamte Operation erfolgreich war.

## Änderungsregeln

Änderungen an einer öffentlichen Struktur, einem Enum, einer Quellcodeposition, einem generierten Dateiformat, einem CMake-Target oder einer Regel der unterstützten Teilmenge erfordern Aktualisierungen der entsprechenden fokussierten Tests und der jeweiligen Themenseite. Eine README darf einen Befehl erläutern, doch für das Verhalten sind der öffentliche Header und die Tests maßgeblich.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/architecture.md) · [de-DE](architecture.md) · [es-ES](../es-ES/architecture.md) · [fr-FR](../fr-FR/architecture.md) · [it-IT](../it-IT/architecture.md) · [ja-JP](../ja-JP/architecture.md) · [ko-KR](../ko-KR/architecture.md) · [pt-BR](../pt-BR/architecture.md) · [ru-RU](../ru-RU/architecture.md) · [zh-CN](../zh-CN/architecture.md) · [zh-TW](../zh-TW/architecture.md)
