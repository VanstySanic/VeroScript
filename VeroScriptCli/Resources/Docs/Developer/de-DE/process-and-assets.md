# CLI-Prozess- und Asset-Vertrag

## Einstiegspunkte

`VeroScriptCli` ist eine schlanke Prozessschicht für `veroscript`, `veroscript-lsp` und `veroscript-dap`. Der reguläre Einstiegspunkt verteilt Kompilierungs-, Prüf-, Ausführungs- und Paketoperationen. REPL- und Watch-Code ergänzen die interaktive Quell- und Dateiänderungs-Orchestrierung. Die Einstiegspunkte für LSP und DAP delegieren das Sprachverhalten an Tooling.

Die CLI darf Compiler-, VM-, Debugger- oder Workspace-Semantik nicht duplizieren. Unterbefehlsnamen, Optionen, Umgebungsvariablen, Exit-Codes, Diagnose-IDs und Ausgabeformate sind Kompatibilitätstoken und werden nicht lokalisiert.

## Asset-Auflösung

Die Auflösung unterscheidet zwischen Quellstämmen, SDK-Stämmen, `bin`-Verzeichnissen, Standardbibliotheksverzeichnissen und Lokalisierungsverzeichnissen. Eine ausführbare Datei und ihre Laufzeit-Assets müssen aus einer kompatiblen Installation stammen. Umgebungsvariablen- und `PATH`-Fallbacks dienen der Auffindung und sind keine Erlaubnis zum Mischen von Installationen.

## Prozessverhalten

Stdout, stderr, die Behandlung von Diagnosezeilen, Eingabeströme, Prozessabbruch und die Weiterleitung von Exit-Codes müssen für IDE-, SDK- und Shell-Verbraucher stabil bleiben. LSP-/DAP-Framing gehört zu den Transportimplementierungen von Tooling; die CLI verantwortet lediglich Prozessstart und -beendigung.

## Unicode-Prozessgrenze

Der Windows-Einstiegspunkt `wmain` konvertiert UTF-16-Argumente einmalig in UTF-8, bevor `VeroScript::Cli::Run` aufgerufen wird. Halten Sie die besitzenden Zeichenketten und das Argumentzeiger-Array über den gesamten Aufruf hinweg am Leben. Dateioperationen verwenden die UTF-8-Pfadhelfer. `VeroScriptUnicodeCliTests` prüft Nicht-ASCII-Quell- und Importpfade, Skriptargumente sowie Paketausführung in den Modi VM, Mixed und JIT-bevorzugt. Terminalanzeige und Pipe-Dekodierung bleiben in der Verantwortung des Verbrauchers.

## Registrierungs- und Dispatch-Vertrag

Core stellt `VeroScriptCommandLine.h` bereit; die CLI verwaltet Registry, Argument-Parser und Dispatch. Natives `Create` ruft `INativeExtensionHost::GetService("veroscript.cli", "0.1.1", error)` ab, wandelt den gefundenen Dienst in `ICommandLineExtensionService` um und registriert synchron einen eigenen `FCommandLineModule`-Deskriptor. Die Registrierung schließt vor dem Dispatch; eine fehlerhafte Deklaration macht den gesamten Stapel ungültig. Ein Modul mit kombinierten Rollen muss in Nicht-CLI-Hosts einen fehlenden CLI-Dienst tolerieren. Jedes Modul muss mindestens einen Befehl oder eine Option deklarieren; die Deklaration einer Option erfordert einen `Configure`-Callback.

IDs und Namen bestehen aus groß-/kleinschreibungssensitiven ASCII-Buchstaben, Ziffern, Unterstrichen und Bindestrichen, sind höchstens 64 Zeichen lang und dürfen weder mit einem Bindestrich beginnen noch enden. Core-Befehle und -Optionen sind reserviert. Die Registry akzeptiert höchstens 256 Module sowie 256 Befehle plus Optionen pro Modul; Beschreibungen, Nutzungshinweise und Wertbezeichnungen lehnen Steuerzeichen ab und sind auf 8192 Bytes begrenzt. Optionen erfordern standardmäßig einen Wert und sind nicht wiederholbar; ein vorhandenes Flag liefert eine einzelne leere Zeichenkette, und eine fehlende Option besitzt keinen Map-Eintrag. Verwenden Sie `--name=value`, wenn der Wert einer anderen Option ähnelt.

`Configure`-Callbacks validieren und speichern den Zustand einmalig in Reihenfolge der Modul-IDs vor der regulären Ausführung oder Befehlsverteilung; es werden nur die Werte des jeweiligen Moduls übergeben. Sie dürfen keine Skripte ausführen. Die Hilfe überspringt Konfiguration und Befehlsausführung, während natives Laden und Registrieren weiterhin erfolgen. `Run`-Callbacks erhalten unveränderte UTF-8-Argumente, Sprach-Tag, Streams und die gewählte Umgebung. Begrenzen Sie die Lebensdauer entliehener Kontexte/Zustände auf den Dispatch; halten Sie keine starken Referenzen zurück auf die Umgebung, die die Registrierung besitzt. Warten Sie auf Worker (`join`), bevor natives `Destroy` zurückkehrt. Der Host behält den Code, fängt Callback-Ausnahmen ab und validiert Exit-Codes im Bereich `0..255`. Blockierende native Befehle verantworten ihren eigenen Abbruch.

Das [NativeModule-Quellbeispiel](../../../Examples/NativeModule/README.md) demonstriert die Kompilierung mit passendem SDK und die Paketintegration. `VeroScriptCliModulesTests` und `VeroScriptCliRegistryTests` decken Parsing, Namenskonflikte, Unicode, Lebensdauern, Aktivieren/Deaktivieren und Argumentgrenzen ab.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/process-and-assets.md) · [de-DE](process-and-assets.md) · [es-ES](../es-ES/process-and-assets.md) · [fr-FR](../fr-FR/process-and-assets.md) · [it-IT](../it-IT/process-and-assets.md) · [ja-JP](../ja-JP/process-and-assets.md) · [ko-KR](../ko-KR/process-and-assets.md) · [pt-BR](../pt-BR/process-and-assets.md) · [ru-RU](../ru-RU/process-and-assets.md) · [zh-CN](../zh-CN/process-and-assets.md) · [zh-TW](../zh-TW/process-and-assets.md)
