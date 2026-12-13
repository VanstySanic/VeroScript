# Technische Dokumentation zu VeroScript Tooling

`VeroScriptTooling` ist die öffentliche Analyse-, Sprachdienst-, Workspace- und Debugger-Integrationsschicht, die von CLI-, IDE-, LSP- und DAP-Hosts gemeinsam genutzt wird. Diese Seiten beschreiben Entwicklerverträge und Implementierungsgrenzen. Sie sind keine Editor- oder Befehlszeilen-Anleitungen.

## Öffentliche Einstiegspunkte

Die öffentlichen C++-Abfragedienste sind `VeroScriptAnalyzer`, `VeroScriptCallHelp`, `VeroScriptComplete`, `VeroScriptHover`, `VeroScriptNavigation`, `VeroScriptOutline`, `VeroScriptFindReferences`, `VeroScriptDocumentHighlight`, `VeroScriptRename`, `VeroScriptFormat` und `VeroScriptWorkspaceSymbols`.

Zustands- und Protokoll-Einstiegspunkte sind `VeroScriptWorkspace`, `VeroScriptLspStdio` und `VeroScriptDebugger`. Die Debug-Integration wird durch `VeroScriptDebugSession`, `VeroScriptDapAdapter`, `VeroScriptDapStdio` und `VeroScriptDapTcp` bereitgestellt. `VeroScriptToolingTypes` und `VeroScriptDapTypes` definieren die gemeinsamen Ergebnis-, Options-, Protokoll- und Debugger-Datenstrukturen.

Wichtige öffentliche Ergebnis- und Optionstypen umfassen `FTextPosition`, `FTextRange`, `FDiagnostic`, `FTextEdit`, `FDocumentOverlay`, `FWorkspaceOptions`, `FAnalyzeOptions`, `FCompletionResult`, `FHoverResult`, `FReferencesResult`, `FRenameResult` und `FWorkspaceSymbolsResult`. Die exakten Felder und Standardwerte werden durch die öffentlichen Header definiert; diese Dokumentation erläutert die dienstübergreifenden Verträge darum herum.

## Schichtenmodell

Der Sprachkern besitzt Parsing, semantische Analyse, Modulladen, Diagnosen, Laufzeitmetadaten und Debugger-Semantik. `VeroScriptTooling` nutzt diese öffentlichen Verträge und darf keinen privaten Compiler- oder VM-Zustand über die C++-Einbettungsschicht inspizieren.

`VeroScriptWorkspace` besitzt Dokument-Overlays, Projekt- und Modulkontext, Quell- und Importauflösung, Präprozessorkontext, Binding-Kataloge und dateiübergreifenden Zustand. Feature-Dienste fragen einen expliziten Quell-, Datei- oder Workspace-Zustand ab. Sie greifen nicht auf globalen IDE-Zustand zu und schreiben keine Benutzerdateien.

LSP- und DAP-Adapter serialisieren strukturierte Tooling-Ergebnisse. Sie verantworten Framing, Anfragekorrelation, Fähigkeitsankündigung, Abbruch, Protokollfehler und Ereignisreihenfolge; sie dürfen Parsing, Auflösung, Formatierung, Bytecode-Auswertung, Haltepunktsemantik oder Lebensdauer von Debugger-Objekten nicht neu implementieren.

## Quellkoordinaten und Bearbeitungen

Die C++-Abfrage-API verwendet die öffentlichen Textpositions- und Bereichstypen. Abfragepositionen sind einsbasierte Quellkoordinaten. Der LSP-Adapter konvertiert sie in die nullbasierten UTF-16-Positionen des Protokolls und zurück. Hosts dürfen keine zweite, unabhängige Koordinatenkonvertierung durchführen.

Ergebnisse und Bearbeitungen sind an die Dokumentidentität und den Quellzustand gebunden, mit denen sie erzeugt wurden. Ein Host wendet `FTextEdit`-Werte erst an, nachdem er geprüft hat, dass das Dokument noch dieselbe Version oder dasselbe Overlay hat. Die Tooling-Schicht wendet Bearbeitungen niemals selbst an.

## Lokalisierung und Diagnosen

Diagnosen sind strukturierte Datensätze mit stabilen Kennungen, Quellpositionen, Schweregrad und Ersetzungsargumenten. Das gemeinsame Katalogsystem lokalisiert die Anzeigemeldung und fällt auf Englisch zurück, wenn eine Sprache oder Meldung nicht verfügbar ist. Diagnosekennungen, Argumente, Protokollmethoden, JSON-Felder, Sprach-Tags, Pfade, URI-Werte, Symbolnamen sowie Quell-/Codefragmente sind technische Daten und dürfen nicht übersetzt werden.

Der LSP-Wert `initialize.locale` ist eine BCP-47-Präferenz. Der Prozess bewahrt den über die Umgebung gewählten Katalog, wenn diese Präferenz nicht unterstützt wird. Sprachbewusste Beschreibungen von Standardnamensräumen folgen derselben Fallback-Regel. Kennungen, Typen, Mitglieder, Signaturen und Dokumentationsschlüssel in Binding-Katalogen bleiben exakte Bezeichner; Binding-Kataloge sind keine übersetzten Ressourcen.

## Detailseiten

- [Tooling-Architektur und -Protokolle](architecture-and-protocols.md)
- [Workspace, LSP und DAP](workspace-and-debug.md)
- [Test- und Erweiterungsregeln für Tooling](testing-and-extension.md)

## Debug-Session- und DAP-Schnittstelle

`VeroScriptDebugSession` ist die protokollneutrale synchrone Debugger-Schnittstelle. `LoadSource` und `LoadFile` akzeptieren `FDebugLoadOptions`, einschließlich Importpfaden, Defines, Quell-Overlays, eines optionalen `IHostBindingCatalog`, impliziter Importe sowie der Richtlinien für zirkuläre Importe und projektweiten Zugriff. Haltepunkte werden über Dateilabel und einsbasierte Zeile identifiziert, mit optionaler Bedingung.

Die Session bietet Ausführungsmodi, angefordertes Ausführungs-Backend, maximale Aufruftiefe, JIT-Richtlinie und den letzten `FJitStats`-Snapshot. Im angehaltenen Zustand können Hosts `FDebugStackFrame`- und `FDebugVariable`-Werte inspizieren, Ausdrücke auswerten sowie lokale Variablen oder Kindwerte ändern. `FDebugRunResult` trennt Standardausgabe und Fehlerausgabe von strukturierten Diagnosen; Erfolg und Skript-Exit-Code sind unabhängig voneinander.

`VeroScriptDapAdapter` ist ein prozessinterner DAP-förmiger Adapter. Er besitzt weder JSON-Kodierung noch Nachrichten-Framing oder einen Transport. Der Lebenszyklus lautet `Initialize` -> `Launch` oder `Attach` -> `SetBreakpoints` -> `ConfigurationDone`. Letzteres läuft synchron und sendet die Ereignisfolge `Stopped`, `Output`, `Exited` und `Terminated` über den Ereignishandler. Aufrufe für Continue, Stepping, Stack, Scope, Variable, Evaluate und Set-Variable sind aus einem Stopped-Ereignis-Callback heraus zulässig. `Attach` verwendet dieselbe Ladesemantik wie `Launch`; es handelt sich nicht um ein Anhängen an eine laufende VM, und ein angehängter Debugger erzwingt `Vm` als effektives Backend.

Prozessinterne Live-Bindings werden über `FDapLaunchArgs::Bindings` übergeben. Ein Prozess außerhalb des Hosts verwendet Katalogdaten, statt diesen Zeiger auszuleihen. DAP-Fähigkeiten und Ereignisnamen werden exakt aus `FDapCapabilities` und `EDapEventKind` übernommen; sie werden nicht lokalisiert.

## Maßgebliche Quelle

Aktualisieren Sie bei Verhaltensänderungen den relevanten öffentlichen Header in `Public/`, die entsprechende `Private/`-Implementierung, gezielte Feature-/LSP-/DAP-Tests sowie diese technischen Seiten gemeinsam. Prüfen Sie bei jeder Änderung eines öffentlichen Vertrags Ergebnisformen, Quellkoordinaten, Dokumentversionen, Workspace-Invalidierung, Protokollfähigkeiten, Diagnosen, Lokalisierung, Abbruch und Debugger-Integration.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
