# Tooling-Architektur und -Protokolle

`VeroScriptTooling` ist die Sprachdienstschicht, die von der Befehlszeile, LSP, DAP und weiteren Hosts gemeinsam genutzt wird. Sie nutzt die öffentlichen Verträge des Sprachkerns und trennt semantische Abfragen vom Protokolltransport.

LSP und DAP teilen sich die privaten JSON-Wert-, Parser- und Serialisierungs-Implementierungen in `Private/Internal/VeroScriptToolingJson.h` und `.cpp`. Das Maskieren von Zeichenketten nutzt `Shared/Private/VeroScriptJsonString.h`. Framing, Anfragekorrelation, Scheduling, Abbruch und protokollspezifische Felder verbleiben in den jeweiligen Adaptern. Bewahren Sie bei Änderungen an der gemeinsamen Implementierung deterministische Objektreihenfolge, numerische Konvertierung, das bestehende Tiefenlimit und die Fehlertexte.

## Geschichteter Datenfluss

Die vorgesehene Abhängigkeitsrichtung lautet:

1. Der Sprachkern besitzt Parsing, semantische Analyse, Modulladen, Laufzeitmetadaten, Diagnosen und Debugger-Semantik.
2. `VeroScriptWorkspace` stellt Projektkontext, Dokument-Overlays, Quell- und Importauflösung, Präprozessorkontext, Binding-Kataloge und dateiübergreifenden Zustand bereit.
3. Öffentliche Feature-Dienste fragen einen Quell- oder Workspace-Zustand ab und liefern stabile Tooling-Ergebnistypen zurück.
4. LSP- und DAP-Adapter serialisieren diese Ergebnisse und verantworten den Transport.

Feature-Dienste lesen keinen Editorzustand und schreiben keine Quelldateien. Adapter rekonstruieren keine semantischen Ergebnisse aus Protokolltext, wenn ein öffentlicher Dienst das Ergebnis bereits bereitstellt.

## Öffentliche Feature-Familien

`VeroScriptAnalyzer` stellt workspace-bewusste Diagnosen bereit. Diagnosen behalten stabile Kennungen, Schweregrad, Quellbereiche und Ersetzungsargumente. Eine Analyse kann Probleme in importierten Dateien melden; der LSP-Adapter gruppiert sie nach Dateilabel und veröffentlicht jede URI separat, einschließlich einer leeren Liste, wenn alte Diagnosen gelöscht werden müssen.

`VeroScriptOutline`, `VeroScriptNavigation`, `VeroScriptHover`, `VeroScriptCallHelp`, `VeroScriptComplete`, `VeroScriptFindReferences`, `VeroScriptDocumentHighlight`, `VeroScriptRename`, `VeroScriptFormat` und `VeroScriptWorkspaceSymbols` stellen parsertolerante Struktur, semantische Suche, Vervollständigung, Aufrufhilfe, Referenzen, Bearbeitungen, Formatierung und Workspace-Suchen bereit.

Die Feature-Schicht behandelt bestätigte Namensraumsegmente als Namensräume, einschließlich verschachtelter Benutzernamensräume und des Standardbaums `std::`. Host-Binding-Kataloge und Soft-Builtins können an Suche, Vervollständigung, Hover und Workspace-Symbolen teilnehmen. Reine Host-Symbole verwenden den vorgesehenen virtuellen Host-Bindings-Ort, wenn ein Protokollergebnis eine URI erfordert.

Die Vervollständigung gruppiert aufrufbare Überladungen mit demselben sichtbaren Namen in einem Eintrag und führt jede quellsichtbare Signatur in einer eigenen Detailzeile auf. Im Aufrufkontext verwendet der gruppierte Eintrag einen leeren Argument-Tabstopp, statt Parameter einer einzelnen Überladung zu raten. Ein nicht überladener aufrufbarer oder generischer Eintrag kann Snippet-Einfügetext enthalten, wenn der Client `textDocument.completion.completionItem.snippetSupport` ankündigt; andernfalls sendet der LSP-Adapter Klartext-Einfügungen. Im Aufrufkontext lässt die Vervollständigung aufrufbarer Elemente ihr Snippet weg, wenn dem Vervollständigungsziel bereits eine öffnende Klammer `(` folgt — auch über Leerraum oder Kommentare hinweg —, um doppelte Aufrufsyntax zu vermeiden.
Rename validiert das Ziel vor dem Erzeugen von Bearbeitungen und löst jede Referenz vor der Änderung erneut auf. Standardbibliotheks-Namensräume können nicht umbenannt werden.
Die Referenzsammlung dedupliziert Token-Positionen über eine anfragelokale Menge und löst jede vorhandene Pfadschreibweise pro Durchlauf einmal auf.
Referenz- und Umbenennungsdurchläufe nutzen `Internal/VeroScriptSourceQuerySession`, um das exakt geparste Programm der aktuellen Datei für ihre Punktabfragen beizubehalten. Dieser Zustand ist anfragelokal, prüft Festplattenabhängigkeiten und verwendet weder wiederhergestellte noch prozessorgesteuerte Programme wieder.
Aufgelöste lokale Variablen in Blöcken oder aufrufbaren Einheiten, deren Deklarationen zur aktuellen Quelle gehören, erfordern kein Durchsuchen anderer geöffneter Module mit derselben Schreibweise.
Die Formatierung liefert Textbearbeitungen zurück; die Tooling-Schicht wendet sie niemals selbst an.

`FCompletionItem::MatchQuality` ist der primäre textuelle Sortierschlüssel; `SortPriority` bricht nur Gleichstände gleicher Trefferqualität. Protokolladapter bewahren diese Reihenfolge über LSP `sortText` und setzen `preselect` nur für einen eindeutig besseren exakten, groß-/kleinschreibungsunabhängig exakten oder Präfix-Treffer. Primitive Typwörter sind eingebaute `Keyword`-Einträge, während Container-Wörter `TypeAlias`/`type`-Einträge sind. Beide zeigen lokalisierte Details an, behalten stabile Typkennungen, besitzen keine Quelldefinition und lehnen Umbenennung ab.

Die Vervollständigung qualifizierter Namensräume behält den Blattnamen im standardmäßigen LSP-`label` und Einfügetext (`insertText` sowie, wenn ein Ersetzungsbereich existiert, `textEdit.newText`), einschließlich eines verfügbaren Aufruf- oder generischen Typ-Snippets, wenn der Client `textDocument.completion.completionItem.snippetSupport` ankündigt; andernfalls sendet sie den reinen Blattnamen als Klartext. Den Container sendet sie in `labelDetails.description`. Für Valence überträgt das optionale Feld `$valencePresentation` finalen Label-/Deklarationstext und UTF-16-Semantikspannen; andere LSP-Clients können es ignorieren. Präsentationsmetadaten ändern niemals Filterung, Sortierung oder Einfügung.

Die Vervollständigung von Namensraumsegmenten unterscheidet sich von der Vervollständigung von Namensraummitgliedern. An Ausdrucks- oder Anweisungsstellen behält ein Namensraumeintrag sein Blatt in `label` und `filterText` und hängt beim Einfügen nur dann `::` an, wenn dem Ersetzungsbereich noch kein Trennzeichen folgt. Ein `using namespace`-Ziel fügt nur das Blatt ein. Unterstützt der Client Snippets, verwenden variadische Host-Formatierungsfunktionen wie `print` im Aufrufkontext einen leeren Argument-Tabstopp (`print(${0})`) statt Platzhaltern, die aus kombinierten Überladungsdetails abgeleitet wurden.

Für semantische Tokens kombiniert der LSP-Adapter aufgelöste Spannen mit einer Lexer-Basis für Sprach-/Typwörter, Direktiven, Makros sowie Literale und Kommentare. Die Basis bleibt bei unvollständiger Eingabe verfügbar, und Überlappungen werden vor der Kodierung des LSP-Streams entfernt.

Konstruktor-Initialisierungslisten nehmen an der Bearbeitungsunterstützung teil: Die Vervollständigung bietet ungenutzte direkte Basisklassen und legal initialisierbare direkte Felder an, während die Signaturhilfe ein Feldziel über seinen deklarierten Typ auflöst und die Konstruktorüberladungen dieses Typs anzeigt. Unvollständige spätere Einträge werden wiederhergestellt, ohne den Initialisierer als gewöhnliche Anweisung zu behandeln.

## LSP-Protokollvertrag

`VeroScriptLspStdio` verantwortet `Content-Length`-Framing, JSON-RPC-Korrelation, Anfrageverteilung, Abbruch, Diagnoseveröffentlichung und Lebenszykluszustand. Reine Protokollkonfigurationsänderungen (Budgets, Tracing und Ergebnislimits) behalten semantische Snapshots bei. Analyseeinstellungen machen sie ungültig; Limits für die Workspace-Suche machen den Symbolindex ungültig, ohne geparste Programme zu verwerfen. Die angekündigten Feature-Anfragen sind:

- `textDocument/completion`
- `completionItem/resolve`
- `textDocument/hover`
- `textDocument/definition`
- `textDocument/declaration` (der VeroScript-Deklarationsort)
- `textDocument/typeDefinition`
- `textDocument/implementation`
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` und `typeHierarchy/subtypes`
- `textDocument/documentSymbol`
- `textDocument/selectionRange`
- `textDocument/documentLink`
- `textDocument/foldingRange`
- `textDocument/semanticTokens/full`
- `textDocument/semanticTokens/full/delta`
- `textDocument/signatureHelp`
- `textDocument/references`
- `textDocument/documentHighlight`
- `textDocument/prepareRename`
- `textDocument/rename`
- `textDocument/formatting`
- `textDocument/rangeFormatting` (die Auswahl wird auf vollständige physische Zeilen erweitert)
- `textDocument/onTypeFormatting`
- `textDocument/codeAction` (`source.formatDocument`, `source.organizeImports` und `refactor.rewrite`)
- `workspace/symbol` und `workspaceSymbol/resolve`

Die Lebenszyklus- und Synchronisationsbenachrichtigungen sind `initialize`, `initialized`, `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave`, `textDocument/didClose`, `shutdown` und `exit`. `workspace/didChangeConfiguration` aktualisiert Workspace-Einstellungen. Der Server akzeptiert außerdem Workspace-Ordner- und überwachte Datei-Benachrichtigungen sowie `$/cancelRequest`, das für eine abgebrochene Anfrage `-32800` zurückgibt.

Auslösezeichen der Vervollständigung sind `.`, `:` und `@`; Auslösezeichen der Signaturhilfe sind `(` und `,`; die Vorbereitung von Rename wird angekündigt. `completionItem/resolve` bewahrt mitgelieferte Dokumentation und hebt `detail` eines Eintrags nur dann als Markdown hervor, wenn keine Dokumentation vorhanden ist. Auswahlbereiche verschachteln sich von Token über Zeile bis zum Dokument, Dokumentlinks lösen zitierte Importe und Includes auf, und Semantik-Token-Deltas liefern basierend auf der vorherigen Ergebniskennung entweder vollständige Daten oder eine Ersetzungsbearbeitung. `source.formatDocument` ist die Formatierungsaktion; der Server bietet außerdem `source.organizeImports` an, wenn exakt doppelte Importe sicher entfernt werden können. An einer leeren Cursorposition innerhalb eines Klassen- oder Struct-Rumpfs bietet `refactor.rewrite` generierte Implementierungen für zugängliche geerbte virtuelle Mitglieder und geeignete Schnittstellenmethoden an, einschließlich rein virtueller Anforderungen und überschreibbarer virtueller Standardimplementierungen. Bereichsformatierung unterstützt Teilauswahlen, erweitert sie auf vollständige physische Zeilen und liefert den tatsächlichen Ersetzungsbereich zurück.

LSP-Positionen sind nullbasiert und verwenden UTF-16-Zeichenoffsets. Die C++-Tooling-Typen verwenden einsbasierte Quellpositionen und Byte-Spalten; der Adapter führt die einzige Konvertierung zwischen diesen Verträgen aus. Inkrementelle Änderungen werden akzeptiert, und eine Dokumentversion, die nicht neuer als die verfolgte Version ist, wird ignoriert.

## Konfiguration und Lokalisierung

Der Server liest `veroscript`-Einstellungen aus `initializationOptions` und aus `workspace/didChangeConfiguration.settings`. Die Einstellungen umfassen Import- und implizite Importpfade, `stdlibPath`, Defines, vordefinierte Makros, Richtlinien für zirkuläre Importe und projektweiten Zugriff sowie geordnete `bindingCatalogPaths`.

Binding-Kataloge werden der Reihe nach zusammengeführt; doppelte Definitionen werden abgelehnt. Ein geänderter Katalog wird bei der nächsten Nicht-Lebenszyklus-Anfrage neu geladen, und offene Dokumente werden neu analysiert. Ein Katalog beschreibt Host-Symbole und Dokumentation; er registriert keine Laufzeit-Callbacks.

`initialize.locale` ist eine BCP-47-Präferenz. Der Prozess behält seinen über die Umgebung gewählten Katalog bei, wenn die Präferenz nicht unterstützt wird, und fehlende übersetzte Dateien oder Schlüssel fallen auf `en-US` zurück. Diagnosekennungen, Nachrichtenargumente, Binding-Kennungen, Typ- und Mitgliedsnamen, Protokollfelder, URIs, Pfade und Quelltext werden nicht übersetzt.

## Invarianten

Implementierungen müssen bewahren:

- den öffentlichen Quellpositions- und Bereichsvertrag;
- die an ein Ergebnis gebundene Dokumentidentität und akzeptierte Version;
- Abbruch, Anfragekorrelation und Übertragungsreihenfolge;
- stabile Diagnosekennungen und Ersetzungsargumente;
- die Unterscheidung zwischen einem leeren Feature-Ergebnis und einem Protokollfehler; sowie
- die Regel, dass Tooling Bearbeitungen erzeugt, sie aber nicht anwendet.

Für die benutzerseitige Methodenliste, Konfigurationsbeispiele und das Editorverhalten siehe die [VeroScript Language Server-Referenz](../../User/de-DE/lsp.md).

## Debug- und DAP-Grenze

Die Debug-Schicht besitzt zwei Verträge. `VeroScriptDebugSession` verantwortet Kompilierung, Haltepunkte, Schrittausführung, VM-Inspektion, Ausdrucksauswertung, Variablenänderungen, Ausgabeerfassung und JIT-/Backend-Auswahl. `VeroScriptDapAdapter` bildet diese Operationen lediglich auf DAP-förmige Anfrage- und Ereignisdaten ab. Er darf weder JSON, Stdio-Framing, TCP-Framing noch eine zweite Haltepunkt- oder Auswertungs-Engine hinzufügen.

`VeroScriptDebugSession::BindBreakpoint` verantwortet die Auflösung physischer Zeilen und Präprozessor-Zuordnungen und registriert ausschließlich exakte kompilierte Quelllabels. Für eine ungültige Anfrage oder eine nicht ausführbare Anfrage ohne geeigneten Ort liefert sie ein unregistriertes Ergebnis mit lokalisiertem Anzeigetext. Der Adapter bewahrt die externe DAP-ID, meldet die tatsächlich gebundene Zeile und veröffentlicht ein `Breakpoint`- bzw. Wire-`breakpoint`-Ereignis mit `changed`, nachdem ein vor dem Start gesetzter Haltepunkt neu gebunden wurde.

`FDapLaunchArgs` trägt Quelltext oder einen Pfad, Overlays für das Debugging mehrerer Dateien, Binding-Informationen, Importrichtlinien, Stopp beim Einstieg, Aufruftiefe und das angeforderte Backend. Es trägt außerdem Skriptargumente, Standardbibliotheks-Wurzeln, startlokale Umgebungsüberschreibungen, Arbeitsverzeichnis und initiale Standardeingabe. Der Adapter bestimmt das effektive Backend vor dem Laden; das Anhängen eines Debuggers verwendet `Vm`, selbst wenn die Anfrage `Mixed` oder `Jit` gewählt hat. `Initialize` meldet Engine-Versionszeichenkette, Host-Plattform und JIT-Fähigkeit; diese Werte sind jedoch unabhängige Felder und werden nicht als Produktversion zusammengesetzt.

Der Adapter-Lebenszyklus ist synchron: `ConfigurationDone` besitzt den Lauf bis zur Rückkehr, und ein Stopped-Ereignis ist der einzige gültige Zeitpunkt für Continue-, Step-, Stack-, Scope-, Variable- und Evaluate-Operationen. `Disconnect` setzt einen aktiven Lauf fort und leert die Session nach dessen Rückkehr. Ein Wire-Transport muss `initialized` nach der Initialize-Antwort senden, nicht aus `VeroScriptDapAdapter::Initialize()` selbst.

### DAP-Transportvertrag

Der `bReadOnly`-Status des Core-Debuggers wird über `FDebugVariable` und `FDapVariable` an `presentationHint.attributes = ["readOnly"]` bei DAP-Variablen durchgereicht. Verschachtelte unveränderliche Variant-Nutzdaten behalten diesen Status bei, einschließlich Watch-Ergebnissen. Der Core-Debugger bleibt dafür verantwortlich, Änderungen an unveränderlichen Werten abzulehnen.

`VeroScriptDapStdio::Run` liest und schreibt standardmäßiges DAP-JSON mit `Content-Length`-Framing über vom Aufrufer bereitgestellte Streams. `FDapStdioRunOptions` liefert Standardwerte für Bindings, Katalogpfade, Skriptargumente, Standardbibliothekspfade, Umgebung, Arbeitsverzeichnis und initiale Eingabe. Live-Bindings haben Vorrang vor Katalogpfaden; Katalog-Stubs reichen für Kompilierung und Analyse aus, aber native Aufrufe erfordern eine Live-Binding-Registry. Live-Bindings werden ausgeliehen und müssen `Run` überleben.

Der Stdio-Adapter akzeptiert `program` oder Inline-`source`, ein optionales `fileLabel`, `workspace`, `cwd` oder `workingDirectory`, `stopOnEntry`, `args`, `input`, `env` oder `environment`, `stdlibSearchPaths` oder `stdlibPath`, Importpfade, Defines, Binding-Katalogpfade, Richtlinien für zirkuläre Importe und Projektzugriff, `backend` und `maxCallDepth`. Skriptargumente werden ohne Hinzufügen des Skriptpfads an `main(string[] args)` übergeben. Die DAP-Protokolleingabe wird dem Skript nicht als Standardeingabe bereitgestellt; `input` ist der initiale Stream-Inhalt. Umgebungsüberschreibungen gelten nur für den Lauf und werden danach wiederhergestellt. Anfragewerte werden nach Möglichkeit gegen den Workspace aufgelöst.

Der Adapter validiert Protokolleingaben und begrenzte Sammlungen vor der Ausführung: bis zu 4096 Skriptargumente, 2048 Import-, implizite Import- oder Standardbibliothekspfade sowie 1024 Umgebungseinträge. Ungültiges JSON, ungültige Backend-Namen oder Aufruftiefenwerte führen zu lokalisierten Protokolldiagnosen. `Initialize` liefert Adaptername, symbolische Version, Plattform, JIT-Fähigkeit und Fähigkeitsflags; diese maschinenlesbaren Felder und Protokollmethodennamen werden nicht lokalisiert.

`VeroScriptDapTcp::Run` verwendet dasselbe DAP-Framing über IPv4 und bedient Clients sequenziell. `FDapTcpRunOptions::BindAddress` ist standardmäßig `127.0.0.1`; eine leere Adresse oder `0.0.0.0` lauscht auf allen Schnittstellen, daher ist Loopback der empfohlene sichere Standard. `Port == 0` fordert einen ephemeren Port an, der nach Bereitschaft des Sockets über `OnListening` gemeldet wird. `MaxSessions == 1` bedient einen Client; `0` bedeutet unbegrenzte Sessions, und negative Werte werden auf eins normalisiert. Ein nicht terminierendes Attach-Disconnect schließt den Client und ermöglicht die nächste Session. Eine Terminate-Anfrage beendet die Listen-Schleife sauber; TCP bildet das DAP-Host-Terminierungsergebnis auf eine erfolgreiche Server-Rückkehr ab, während andere Listen-, Accept- oder Session-Fehler ungleich null bleiben.

## LSP-Workspace- und Anfragevertrag

`VeroScriptLspStdio::Run` ist ein JSON-RPC-Server mit `Content-Length`-Framing. Der aktuelle Server führt die Dokumentanalyse auf einem Worker aus, sodass Abbruchnachrichten während einer laufenden Anfrage beobachtet werden können. Es handelt sich um einen LSP-Dienst über dem Tooling-Workspace, nicht um einen zweiten Compiler oder ein separates Quellmodell.

### Initialisierung und Workspace-Wurzeln

Der Client kann mit `initialize.locale` einen BCP-47-Katalog auswählen. Ein nicht unterstütztes Tag lässt den Prozess- oder Host-Katalog unverändert. `initializationOptions` kann ein `veroscript`-Objekt mit den unten aufgeführten Einstellungen enthalten.

Die Workspace-Erkennung folgt einer bewussten Rangfolge:

- `workspaceFolders` steuert, sofern als Array vorhanden, die Wurzeln selbst dann, wenn es leer ist; nutzbare Ordner-URIs werden zu Indexierungswurzeln für geschlossene Dateien, und ein leeres Array bedeutet keine Wurzeln.
- `rootUri` dient nur dann als Fallback, wenn `workspaceFolders` nicht als Array übergeben wurde.
- `FLspStdioRunOptions::DefaultWorkspaceRoots` wird nur verwendet, wenn die Initialisierung weder `workspaceFolders` noch `rootUri` liefert.

Workspace-Wurzeln sind Indexierungswurzeln, keine Importpfade. Sie werden rekursiv nur nach `.vs`-Dateien durchsucht; die Verzeichnisse `.git`, `.verocache`, `build`, `dist`, `Binaries` und `Intermediate` werden übersprungen. Offene Dokumente und explizite Quell-Overlays haben Vorrang vor einer aus einer Wurzel gelesenen Datei. `workspace/didChangeWorkspaceFolders` aktualisiert die Wurzeln, und `workspace/didChangeWatchedFiles` macht den Index für geschlossene Dateien ungültig und analysiert offene Dokumente neu.

Der Server kündigt Öffnen-/Schließen-Synchronisation, inkrementelle Textänderungen und Speicherbenachrichtigungen inklusive Dokumenttext an. Während der Bearbeitung behält er den letzten strukturell nutzbaren Snapshot für Symbolabfragen offener Dokumente, damit ein vorübergehend unvollständiger Puffer nicht unnötig alle Navigationsdaten löscht. Der Live-Puffer bleibt maßgeblich für Diagnosen und Anfragen, die den aktuellen Quelltext erfordern.

### Angekündigte LSP-Schnittstelle

Die `initialize`-Antwort kündigt folgende stabile Protokollschnittstelle an:

- Vervollständigung und `completionItem/resolve` mit den Auslösezeichen `.`, `:` und `@`.
- Hover, Definition, Deklaration, Typdefinition, Implementierung sowie Vorbereitung und Abfrage von Typhierarchien.
- `documentSymbol`, `selectionRange`, `foldingRange`, `documentLink`, vollständige semantische Tokens und Semantik-Token-Deltas. Bereichsbezogene semantische Tokens werden nicht angekündigt.
- Signaturhilfe, Referenzen, Dokumenthervorhebungen, `prepareRename` und `rename`.
- Vollständige Dokumentformatierung, Bereichsformatierung und Formatierung während der Eingabe. Die Formatierung während der Eingabe wird durch `;`, `}` oder einen Zeilenumbruch ausgelöst.
- `workspace/symbol` und `workspaceSymbol/resolve`.
- Quellcode-Aktionen für `source.formatDocument`, `source.organizeImports` und `refactor.rewrite`, einschließlich `codeAction/resolve`.

Die Implementierungssuche unterscheidet sich bewusst von der gewöhnlichen Navigation: Sie liefert konkrete abgeleitete oder überschreibende Deklarationen und leitet eine Implementierungsanfrage nicht einfach auf die ursprüngliche Definition um. Workspace-Symbolergebnisse können offene Dokumente, geschlossene Dateien unterhalb der konfigurierten Wurzeln sowie Soft-/Host-Symbole enthalten, wenn die jeweiligen Katalogoptionen aktiviert sind.

### Anfrageabbruch und Schutzmechanismen

Der Server akzeptiert `$/cancelRequest`, während eine andere Anfrage verarbeitet wird. Eine langlaufende Workspace-Symbolsammlung erhält zudem eine kooperative Abbruchprüfung. Eine abgebrochene oder abgelaufene Anfrage liefert den LSP-Abbruchfehler zurück und darf keinen unvollständigen Workspace-Symbolindex veröffentlichen oder cachen.

Die standardmäßigen Server-Schutzgrenzen sind:

- 2.000 ms Frist für interaktive Anfragen; 5.000 ms Frist für semantische Analyse.
- 512 Vervollständigungseinträge pro Antwort.
- 2.000 Workspace-Symbole pro Antwort.
- 5.000 Referenzpositionen pro Antwort.
- 10.000 indexierte Workspace-Dateien.
- 2 MiB maximale Quellgröße für eine indexierte Workspace-Datei.

Die entsprechenden `veroscript`-Einstellungen sind `lspRequestTimeoutMs`, `lspAnalysisTimeoutMs`, `maxCompletionItems`, `maxWorkspaceSymbolResults`, `maxReferenceResults`, `maxWorkspaceFiles` und `maxWorkspaceFileBytes`. Werte werden auf sichere, vom Server definierte Bereiche begrenzt. Workspace-Symboloptionen dürfen die Ressourcenlimits für eine einzelne C++-Abfrage absenken, aber niemals die auf `VeroScriptWorkspace` konfigurierten Grenzen umgehen.

### Formatierung und Quellcode-Aktionen

`VeroScriptFormat` arbeitet lexikalisch. `FFormatOptions` verwendet standardmäßig vier Leerzeichen pro Einrückungsebene; setzen Sie `bInsertSpaces=false`, um einen Tabulator pro Ebene auszugeben. Die LSP-Formatierung respektiert die Felder `options.insertSpaces` und `options.tabSize` der Anfrage: `insertSpaces=false` gibt einen Tabulator pro Ebene aus; andernfalls bestimmt `tabSize` die Leerzeichen pro Ebene, begrenzt auf 16 und standardmäßig vier bei fehlendem oder ungültigem Wert. Defines und vordefinierte Makros werden für Aufrufer akzeptiert, die formatieren und anschließend neu analysieren, die Formatierung selbst expandiert jedoch keine Makros.

Die Bereichsformatierung erweitert eine Auswahl auf vollständige physische Zeilen und liefert den tatsächlichen Ersetzungsbereich in `FRangeFormatResult` zurück. Das verhindert, dass ein Fragment innerhalb eines Tokens oder einer Zeile eine ungültige Teilbearbeitung erzeugt. Eine fehlgeschlagene Formatierung liefert eine leere LSP-Bearbeitung, statt das Dokument durch ein nicht vertrauenswürdiges Ergebnis zu ersetzen.

Die angekündigten Quellcode-Aktionen sind bewusst konservativ. Dokumentformatierung liefert bei Erfolg eine einzelne Bearbeitung für das gesamte Dokument. Importe organisieren entfernt nur doppelte Importzeilen mit identischem lexikalischem Text; sind Blockkommentar-Trennzeichen vorhanden, lehnt es Bearbeitungen ab, da zeilenorientiertes Vergleichen Code nicht sicher von kommentiertem Text trennen kann. `codeAction/resolve` liefert die bereits materialisierte Aktion zurück, ohne ihre Bearbeitungsnutzdaten zu ändern.

### C++-Workspace-Vertrag

`VeroScriptWorkspace::WorkspaceSymbols` führt offene Puffer, explizite Overlays und geschlossene Dateien unterhalb von `WorkspaceRoots` zusammen. `MaxWorkspaceFiles` und `MaxWorkspaceFileBytes` gelten für die Erkennung geschlossener Dateien; sie sind keine Limits für die Importauflösung. `FWorkspaceSymbolsOptions::ShouldCancel` wird für einen einzelnen Abfrageaufruf ausgeliehen und niemals gespeichert. Eine abgebrochene Abfrage setzt `bCancelled`; dieselbe Regel gilt, wenn `ImplementationDocument` an eine abgebrochene Workspace-Symbolabfrage delegiert. Aufrufer müssen deren Symbole oder Implementierungen als unvollständig behandeln und dürfen sie weder cachen noch veröffentlichen.

Der Workspace-Symbol-Cache wird nur für die standardmäßige, nicht angepasste Abfrage genutzt und durch Dokument- oder Konfigurationsänderungen ungültig gemacht. Abfragespezifische Optionen, explizite Overlays, Wurzeln, Limits und Abbruchprüfungen fließen nicht in dieses gecachte Ergebnis ein.

## Dokumentationskommentare im Quellcode

Vervollständigungsabfragen hängen Dokumentation aus zusammenhängenden `//`-/`///`- oder `/* ... */`-Kommentaren unmittelbar vor im Quellcode definierten Präprozessormakros an; Host-Vervollständigungsdokumentation stammt aus Binding-Metadaten. `completionItem/resolve` bewahrt mitgelieferte Dokumentation und verwendet `detail` nur dann als Markdown, wenn keine Dokumentation vorhanden ist. Hover extrahiert zusammenhängende Kommentare vor Quelldeklarationen und formatiert `@param name text`, `@return text` und `@returns text` mit Beschriftungen aus dem aktiven Lokalisierungskatalog; unbekannte Tags verbleiben im Kommentartext. Dies ist eine Präsentationskonvention des Toolings und ändert die Kommentarverarbeitung des Compilers nicht.

## Scheduling semantischer Tokens

Semantische Tokens verwenden einen separaten Analyse-Worker. Der geordnete Protokoll-Worker besitzt Dokumentaktualisierungen, Anfragezustand und Ausgabe; Analysejobs besitzen Kopien von Puffern, Optionen und Bindings und veröffentlichen unveränderliche geparste bzw. Token-Snapshots erst nach Versions- und Abhängigkeitsprüfung. Vollständige und Delta-Anfragen derselben Version verwenden vollständige Streams wieder. Hover, Definition und Vervollständigung verwenden gültige geparste Snapshots wieder; wiederhergestellte Färbungs-Snapshots werden nicht als ursprüngliche ASTs für Punktabfragen genutzt. Abbruch- und Fristprüfungen erreichen Lexing, Präprozessierung, Parsing, Importe, Symboldurchlauf und Kodierung. Ein eingereihter Abbruch weckt den Protokoll-Worker; abgelaufene Jobs verlassen die Warteschlange, ohne auf eine laufende Analyse zu warten. Standardwerte sind 2.000 ms für interaktive Anfragen und 5.000 ms für semantische Analyse. `lspAnalysisTimeoutMs` trennt das Analysebudget und `lspTraceAnalysis` aktiviert Profiling. Siehe die [Anfragebudgets](../../User/de-DE/lsp.md).

### Callback-, Cache- und Lebenszyklusverträge

`FSemanticTokensOptions::ShouldCancel` und `RecordStage` werden nur für den synchronen Abfrageaufruf ausgeliehen und laufen auf dessen Analyse-Thread. Captures müssen bis zur Rückkehr des Aufrufs gültig bleiben. Ein Abbruch liefert `bCancelled` ohne Tokens; unvollständige Ergebnisse dürfen weder veröffentlicht noch gecacht werden. Ausnahmen von Profiling-Beobachtern werden ignoriert. `FSemanticTokensResult::Snapshot` besitzt Programm- und Quellspeicher, ist jedoch opaker interner Tooling-Zustand und keine unterstützte externe Cache- oder Wiederverwendungs-API.

Wiederverwendung erfordert übereinstimmenden Dokumentinhalt und -version, Konfiguration sowie Abhängigkeiten. Festplattenstempel werden vor dem Lesen importierter Quellen/Pakete erfasst und vor Veröffentlichung oder Wiederverwendung erneut geprüft; ungültige Stempel verhindern die Wiederverwendung. Overlay-Änderungen machen ebenfalls betroffene Importe ungültig. Das Schließen und erneute Öffnen einer URI löscht ihren geparsten und Token-Zustand sowie alte Ergebnis-IDs, selbst wenn die neue Dokumentversion bei einer kleineren Zahl neu beginnt. Änderungen an der Analysekonfiguration machen laufende Jobs ungültig. Gleiche Quelllabels vermeiden unnötige Dateisystem-Kanonisierung; ungleiche Labels verwenden weiterhin kanonischen Pfadvergleich.

`VeroScriptLspResponsivenessTest.py` testet den echten Stdio-Prozess: Voll-/Delta-Wiederverwendung, Hover während der Analyse, Abbruch, Fristen, Abhängigkeitsbearbeitungen, Konfigurationsänderungen sowie Schließen/Wiederöffnen. Lexer- und Workspace-Tests decken Wiederholung nach Abbruch sowie Festplattenänderungen zwischen Laden und Snapshot-Erstellung ab. Halten Sie diese Regressionstests bei den zugehörigen Tooling-/Core-Tests.

Unter Darwin erstellt `Private/Internal/VeroScriptLspThread.h` die Protokoll- und Semantik-Worker mit 8 MiB `pthread`-Stacks. Andere Plattformen nutzen `std::thread`. Bewahren Sie das Join- und Eigentumsverhalten; der größere Worker-Stack erhöht weder Parser- noch Analyselimits. Die JSON-Gleitkommaausgabe nutzt den gemeinsamen privaten Formatierungshelfer aus [Core-Dezimalkonvertierung](../../../../../VeroScript/Resources/Docs/Developer/de-DE/architecture-and-pipeline.md#floating-formatting-support).

## Geteilte Abfragevorbereitung und inkrementelle Wiederverwendung

`FPreparedQuerySession` (geschlüsselt über `vs-pqs-v3`) koordiniert das Teilen laufender und abgeschlossener Vorbereitungen, dateiübergreifende Snapshot-Wiederverwendung, sperrfreie Validierung vorbereiteter Zustände (`CORE-04`) sowie abbruchsicheres Parsing generierter Deklarationen über LSP-Worker hinweg. Vor der Wiederverwendung eines gecachten Programm- oder Token-Snapshots werden Festplattenabhängigkeiten sowohl anhand von Metadaten als auch anhand des Inhalts-Digests geprüft, sodass Neuschreibungen gleicher Größe und gleicher Änderungszeit abhängige Ergebnisse ungültig machen. Ist ein inkrementelles Cache-Verzeichnis konfiguriert (`CORE-11`), verwendet `FCompileReuseSession` mitgliedsbezogene Nachweise (`FSymbolProofIndex`, `CompileInputProofVersion = 3`) und `VSIC v3`-Modul-Shards wieder und fällt bei Abweichung, Beschädigung, Warnungen, Prozessoren mit `Cacheable = false` oder nicht beschreibbaren Verzeichnissen stillschweigend auf In-Memory-Kompilierung zurück.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/architecture-and-protocols.md) · [de-DE](architecture-and-protocols.md) · [es-ES](../es-ES/architecture-and-protocols.md) · [fr-FR](../fr-FR/architecture-and-protocols.md) · [it-IT](../it-IT/architecture-and-protocols.md) · [ja-JP](../ja-JP/architecture-and-protocols.md) · [ko-KR](../ko-KR/architecture-and-protocols.md) · [pt-BR](../pt-BR/architecture-and-protocols.md) · [ru-RU](../ru-RU/architecture-and-protocols.md) · [zh-CN](../zh-CN/architecture-and-protocols.md) · [zh-TW](../zh-TW/architecture-and-protocols.md)
