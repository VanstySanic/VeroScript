# VeroScript Language Server

`veroscript-lsp` ist der VeroScript Language Server. Er kommuniziert über Standardeingabe und Standardausgabe mithilfe von JSON-RPC-Nachrichten mit `Content-Length`-Framing. Ein Editor oder ein anderer LSP-Client sollte die ausführbare Datei des Language Servers aus derselben VeroScript-Distribution wie das Projekt starten.

Der Server verwendet Compiler und Tooling-Engine direkt. Er teilt daher Sprachregeln, Importe, Präprozessorzustand, Host-Binding-Metadaten und Diagnosekatalog mit dem Befehlszeilenwerkzeug. Ein Editor sollte beiden Prozessen dieselben Projekteinstellungen übergeben, statt einen zweiten Parser zu implementieren.

Hover liefert strukturiertes Markdown zurück: eine Symbolüberschrift, eingezäunte VeroScript-Signaturen mit Überladungen in separaten Zeilen, Dokumentation und einen Definitionsort. Native Tooling- und CLI-Hover-Zusammenfassungen bleiben Klartext.

## Lebenszyklus und Transport

Die reguläre Anfragereihenfolge lautet:

1. `initialize` senden;
2. auf die Antwort warten und `initialized` senden;
3. Dokument-, Workspace- und Sprachfunktions-Nachrichten senden;
4. `shutdown` senden und auf dessen Antwort warten; und
5. die Benachrichtigung `exit` senden.

Die Benachrichtigung `exit` bricht eingereihte und laufende semantische Analysen ab, sodass das Beenden des Prozesses nicht auf die Analysefrist wartet.

Der Server nimmt JSON-RPC-Nachrichten entgegen, während eine Anfrage läuft. Der Protokoll-Worker wendet Dokumentaktualisierungen in Übertragungsreihenfolge an. Ein Client kann für eine ausstehende Anfrage `$/cancelRequest` senden. Eine abgebrochene Anfrage liefert den JSON-RPC-Fehlercode `-32800`. Symbol-Scans geschlossener Workspaces prüfen Abbruch kooperativ beim Aufzählen von Dateien und zwischen einzelnen Dateianalysen. Anfragen besitzen zudem eine begrenzte Serverfrist, sodass eine veraltete Editorabfrage keinen großen Workspace-Scan unbegrenzt am Leben halten kann. Die Eingabewarteschlange ist begrenzt und erzeugt Gegendruck, statt unbegrenzt zu wachsen.

Kündigt der Client dynamische Registrierung für `workspace/didChangeWatchedFiles` an, sendet der Server nach `initialized` `client/registerCapability` und fordert Watcher für `**/*.vs` und `**/*.[vV][sS][lL][iI][bB]` an. Clients ohne Unterstützung für dynamische Registrierung können diese Muster selbst konfigurieren und `workspace/didChangeWatchedFiles`-Benachrichtigungen explizit senden.

`Content-Length` wird in UTF-8-Bytes gemessen. Header und Body werden durch eine leere CRLF-Zeile getrennt. Protokollfehler oder fehlerhaftes JSON werden auf den Fehlerstream des Prozesses geschrieben. Ein `exit` ohne vorheriges erfolgreiches `shutdown` liefert ein Prozessergebnis ungleich null.

Datei-URIs folgen den standardmäßigen LSP-Regeln für Datei-URIs. Eine UNC-URI wie `file://server/share/module.vs` bleibt ein Netzwerkpfad und übersteht Round-Trips, ohne ihre Host- oder Freigabekomponenten zu verlieren.

## Semantische Analyse und Anfragebudgets

Dokumentaktualisierungen werden in Empfangsreihenfolge angewendet. Die Analyse semantischer Tokens läuft auf einem separaten Worker mit eigenen Dokument- und Binding-Snapshots, sodass Hover und Vervollständigung antworten können, während die Einfärbung läuft. Gültige geparste Snapshots und vollständige Token-Streams werden für unveränderte Dokumente wiederverwendet. Dokument- oder Abhängigkeitsänderungen machen betroffene Ergebnisse ungültig; Änderungen an Analyseeinstellungen, überwachten Dateien und Bindings lösen eine Neuanalyse aus. Das Ändern ausschließlich von Anfragebudgets, Tracing oder Ergebnislimits behält bestehende semantische Snapshots bei; Limits für die Workspace-Suche aktualisieren die Symbolsuche, ohne geparste Programme zu verwerfen. Vor der Wiederverwendung eines gecachten Ergebnisses werden Festplattenabhängigkeiten sowohl anhand von Dateimetadaten als auch anhand des Inhalts-Digests geprüft, sodass das Neuschreiben einer ungeöffneten Festplattenabhängigkeit mit gleicher Dateigröße und gleicher Änderungszeit betroffene `definition`-, `references`- und `rename`-Ergebnisse dennoch ungültig macht. Überholte Analysen liefern `-32801` und können keine veralteten Tokens veröffentlichen.

<a id="installed-gui-diagnostics"></a>

Bei Projekten mit aktivierter installierter GUI-Analyse laufen Dokumentdiagnosen im Hintergrund. Sobald eine Vorbereitung validiert wurde, kann der Server sie beim Wechsel zwischen kürzlich genutzten Dokumenten wiederverwenden, um semantische Tokens, Gehe zu Definition, Hover, Vervollständigung und Signaturhilfe zu beantworten. Änderungen am Dokument, an seinen Eingaben oder an der Paketumgebung können die Vorbereitung ungültig machen und eine frische Analyse auslösen.

In großen Projekten können Kaltanalysen oder umfangreiche Bearbeitungen das Standardbudget für semantische Tokens dennoch überschreiten; läuft eine Anfrage für semantische Hervorhebung ab (`-32001`), versuchen Sie es erneut, sobald die Hintergrundanalyse für die aktuelle Dokumentversion abgeschlossen ist. Anfragen derselben Version teilen exakte semantische Snapshots mit strikter Generationsisolierung, sodass abgebrochene oder überholte Arbeit keine veralteten Ergebnisse durchsickern lassen kann (`TOOL-01`). Umbenennungsanfragen (`textDocument/rename`) validieren semantische Bindungen nach der Umbenennung, lehnen konfliktreiche Umbenennungen ab und bewahren Override-Kanten virtueller Methoden, sodass eine Umbenennung niemals eine bestehende Überschreibung bricht oder versehentlich einen neuen Override-Dispatch einführt (`TOOL-03`). Workspace-Bearbeitungen verwenden versionierte `documentChanges`, und veraltete `codeAction/resolve`-Anfragen oder auf der Festplatte geänderte Ziele werden sicher abgelehnt. Das Kontingent `maxWorkspaceFiles` zählt nur geschlossene Festplattendateien und benachteiligt keine offenen Editorpuffer.

Das Schließen und erneute Öffnen derselben URI startet einen neuen Dokumentlebenszyklus: Alte Ergebnis-IDs semantischer Tokens werden verworfen, selbst wenn die Versionsnummer neu beginnt. Eine Delta-Anfrage mit einer alten ID erhält vollständige Token-Daten; verwenden Sie die neu zurückgegebene `resultId` für nachfolgende Anfragen.

Budgets beginnen, sobald der Protokoll-Worker eine Anfrage verteilt. Die Wartezeit in der Warteschlange der semantischen Analyse zählt zum Analysebudget; Zeit in der Eingabewarteschlange zählt nicht dazu. Abgebrochene Arbeit liefert `-32800`, abgelaufene Arbeit liefert `-32001`. Eingereihte abgelaufene Anfragen werden freigegeben, ohne auf eine laufende Analyse zu warten. Aus Kompatibilitätsgründen setzt das alleinige Setzen von `lspRequestTimeoutMs` auch das Analysebudget; setzen Sie `lspAnalysisTimeoutMs` explizit, um beide zu trennen. Tracing meldet Zeiten für `lex`, `preprocess`, `parse`, Importauflösung (`imports`), Symbole, Abfragen, Kodierung und Analysewarteschlange. `load` schließt seine verschachtelten Parsing-/Präprozessierungs-/Importphasen ein; Zeitwerte dürfen nicht als exklusive Kosten addiert werden.

Client-Timeouts müssen zusätzlich Wartezeiten in der Protokollwarteschlange sowie Dokumentaktualisierungs- und Diagnosearbeit berücksichtigen. Diese kooperativen Analysebudgets garantieren keine maximale Ende-zu-Ende-Antwortzeit.

## Initialisierung und Konfiguration

`initialize.locale` ist eine BCP-47-Sprachpräferenz für Diagnosen und andere vom Tooling erzeugte Anzeigetexte. Setzen Sie sie vor dem Öffnen von Dokumenten. Der Language Server wendet das Objekt `veroscript` in `initializationOptions` an und akzeptiert dasselbe Objekt in `workspace/didChangeConfiguration.settings`:

```json
{
	"locale": "en-US",
	"initializationOptions": {
		"veroscript": {
			"importPaths": ["src", "shared"],
			"stdlibPath": "stdlib",
			"defines": ["FEATURE_SCORE=1"],
			"implicitImportPaths": [],
			"allowCircularImports": true,
			"allowProjectWideAccess": false,
			"lspTraceAnalysis": false,
			"maxCompletionItems": 512,
			"maxWorkspaceSymbolResults": 2000,
			"maxReferenceResults": 5000,
			"maxWorkspaceFiles": 10000,
			"maxWorkspaceFileBytes": 2097152,
			"bindingCatalogPaths": ["bindings/core.json", "bindings/game.json"],
			"predefinedMacros": [
				{
					"name": "FEATURE",
					"parameters": ["value"],
					"variadic": false,
					"body": "value",
					"sourceName": "host"
				}
			]
		}
	}
}
```

| Einstellung | Typ | Bedeutung |
| --- | --- | --- |
| `importPaths` | String-Array | Zusätzliche Modulsuchwurzeln. |
| `stdlibPath` | String | Suchwurzel für die Standardbibliothek. Ein leerer Wert löscht die benutzerdefinierte Wurzel. |
| `defines` | String-Array | Objektartige Präprozessordefinitionen wie `FEATURE_SCORE=1`. |
| `implicitImportPaths` | String-Array | Dateien, die jeder analysierten Quelle nach regulären Sichtbarkeitsregeln bereitgestellt werden. |
| `allowCircularImports` | Boolean | Ob zyklische Modulabhängigkeiten akzeptiert werden. |
| `allowProjectWideAccess` | Boolean | Ob nicht exportierte Deklarationen projektweit geteilt werden dürfen. |
| `lspRequestTimeoutMs` | Integer | Frist für interaktive Anfragen in Millisekunden (50–30000), Standard 2000. |
| `lspAnalysisTimeoutMs` | Integer | Budget für semantische Voll-/Delta-Analysen in Millisekunden (50–30000), Standard 5000. Wird eine der beiden Fristen explizit gesetzt, nutzen Hintergrunddiagnosen für Projekte mit installierten Paketen ebenfalls das effektive Analysebudget. Ohne beide Überschreibungen verwendet ein neuer Server ein separates Diagnosebudget von 60000 ms. |
| `lspTraceAnalysis` | Boolean | Analysezeiten über `window/logMessage` ausgeben, Standard `false`. |
| `maxCompletionItems` | Integer | Maximale Anzahl an Vervollständigungseinträgen in einer Liste (32–5000); eine gekürzte Liste wird als unvollständig markiert. |
| `maxWorkspaceSymbolResults` | Integer | Maximale Anzahl an Symbolen einer `workspace/symbol`-Anfrage (64–20000). |
| `maxReferenceResults` | Integer | Maximale Anzahl an Fundstellen einer Referenzanfrage (64–50000). |
| `maxWorkspaceFiles` | Integer | Maximale Anzahl geschlossener `.vs`-Dateien, die unterhalb von LSP-Workspace-Wurzeln indexiert werden (1–100000). |
| `maxWorkspaceFileBytes` | Integer | Maximale Dateigröße pro geschlossener Workspace-Datei bei der Indexierung (1024–67108864 Bytes). |
| `bindingCatalogPaths` | String-Array | Geordnete Host-Binding-Katalogdateien. Kataloge werden zusammengeführt und doppelte Definitionen abgelehnt. |
| `predefinedMacros` | Objekt-Array | Funktionsmakros im Host-Stil mit `name`, `parameters`, `variadic`, `body` und optionalem `sourceName`. |

Pfade und Makrodefinitionen sollten dem CLI-Aufruf für dasselbe Projekt entsprechen. `bindingCatalogPaths` wird beim Serverstart und erneut bei Änderungen an den Dateien geprüft. Ein geänderter Katalog wird neu geladen und alle offenen Dokumente werden neu analysiert; ein Katalog registriert für sich allein keine Laufzeit-Callbacks.

Die `initialize`-Antwort enthält außerdem `serverInfo` mit Servername, generierter Produktversion, Host-Plattform und JIT-Fähigkeit. Diese Felder beschreiben die laufende Distribution; Clients dürfen sie anzeigen, sollten aber keine bestimmte Version fest kodieren und keine Sprachsemantik aus Plattform oder JIT-Wert ableiten.

## Angekündigte Fähigkeiten

Der Server kündigt folgende LSP-Fähigkeiten an:

| Fähigkeit | Vertrag |
| --- | --- |
| Textsynchronisation | Öffnen-/Schließen-Benachrichtigungen, inkrementelle Änderungen und Speicherbenachrichtigungen mit Text. |
| Vervollständigung | Auslösezeichen `.`, `:` und `@`; Vervollständigungseinträge enthalten aufgelöste Dokumentation, sofern verfügbar. Resolve bewahrt sie und hebt `detail` nur dann als Markdown hervor, wenn Dokumentation fehlt. |
| Hover | Aufgelöste Symboldetails sowie zusammenhängende Quell- oder Host-Dokumentation. Quell-Tags `@param` und `@return(s)` verwenden lokalisierte Beschriftungen. |
| Definition und Deklaration | Definitions- und Deklarationsanfragen lösen auf VeroScript-Deklarationsorte auf. |
| Typdefinition | Navigiert zu einer passenden Klassen-, Struktur-, Schnittstellen-, Enum- oder Typalias-Deklaration mit Wiederherstellung bei unvollständigen Puffern. |
| Implementierung | Findet konkrete abgeleitete Typen sowie passende Schnittstellen- und virtuelle Überschreibungen; leitet Implementierung nicht auf Definition um. |
| Dokumentsymbole | Verschachtelte Symbole einschließlich Benutzer- und Standardnamensräumen. |
| Auswahlbereiche | Übergeordnete Bereiche für Token, Zeile und Gesamtdokument. |
| Dokumentlinks | Löst zitierte `import`- und `#include`-Ziele über Modulsuchpfade und offene Dokumente auf. |
| Faltungsbereiche | Lexer-sichere Faltungsbereiche für Blöcke, zusammenhängende Kommentare und Importgruppen. |
| Semantische Tokens | Vollständige Tokens und vollständige Delta-Aktualisierungen; Bereichsanfragen werden nicht angekündigt. |
| Signaturhilfe | Auslösezeichen `(` und `,`. |
| Referenzen und Hervorhebungen | Workspace-Referenzen sowie lese-/schreibbewusste Dokumenthervorhebungen. |
| Umbenennung | `prepareRename` wird vor `rename` unterstützt. |
| Formatierung | Ganzdokument-, zeilenerweiterte Bereichsformatierung sowie lokale On-Type-Formatierung nach `;`, `}` oder Zeilenumbruch. |
| Code-Aktionen | `source.formatDocument`, sichere Entfernung doppelter Importe über `source.organizeImports` sowie `refactor.rewrite` für generierte Methodenimplementierungen; `codeAction/resolve` wird unterstützt. |
| Workspace-Symbole | Groß-/kleinschreibungsunabhängiger Abgleich über offene Puffer, konfigurierte Workspace-Wurzeln und verfügbare Host-/Soft-Symbole. |

## Protokollmethoden

Der Server akzeptiert diese Lebenszyklus- und Synchronisationsnachrichten:

- `initialize`, `initialized`, `shutdown` und `exit`;
- `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave` und `textDocument/didClose`;
- `workspace/didChangeConfiguration`, `workspace/didChangeWorkspaceFolders` und `workspace/didChangeWatchedFiles`; sowie
- `$/cancelRequest` zum Abbrechen einer ausstehenden Anfrage.

Die Feature-Anfragemethoden sind:

- `textDocument/completion` und `completionItem/resolve`;
- `textDocument/hover`, `textDocument/definition`, `textDocument/declaration`, `textDocument/typeDefinition` und `textDocument/implementation`;
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` und `typeHierarchy/subtypes`;
- `textDocument/documentSymbol`, `textDocument/selectionRange`, `textDocument/documentLink` und `textDocument/foldingRange`;
- `textDocument/semanticTokens/full` und `textDocument/semanticTokens/full/delta`;
- `textDocument/signatureHelp`, `textDocument/references` und `textDocument/documentHighlight`;
- `textDocument/prepareRename` und `textDocument/rename`;
- `textDocument/formatting`, `textDocument/rangeFormatting`, `textDocument/onTypeFormatting`, `textDocument/codeAction` und `codeAction/resolve`; sowie
- `workspace/symbol` und `workspaceSymbol/resolve`.

## Dokumentsynchronisation

Der Server verwendet inkrementelle LSP-Synchronisation (`textDocumentSync.change = 2`). Jede Änderung wird in der vom Client gesendeten Reihenfolge auf das aktuelle In-Memory-Overlay angewendet. Der Server akzeptiert sowohl Volltextänderungen als auch bereichsbezogene Änderungen. LSP-Zeilen- und Zeichenpositionen sind nullbasiert und verwenden UTF-16-Codeeinheiten.

Dokumentversionen steigen innerhalb jedes Öffnen-Lebenszyklus einer URI monoton an. Ein `didChange`, dessen Version nicht neuer als die zuletzt akzeptierte Version ist, wird ignoriert, wodurch verhindert wird, dass verzögerte Editornachrichten neueren Text überschreiben. `didSave` darf den vollständigen Text enthalten und aktualisiert das Overlay, bevor Diagnosen veröffentlicht werden. `didClose` entfernt das Overlay und löscht zuvor veröffentlichte Diagnosen für diese URI.

Offene Puffer überschreiben während der Importauflösung Dateien auf der Festplatte. Dadurch kann ein importiertes Modul anhand seines aktuellen Editorinhalts analysiert werden, noch bevor es gespeichert wurde.

`initialize.workspaceFolders` (oder `rootUri`) legt explizite Indexwurzeln für geschlossene Dateien fest. `workspace/didChangeConfiguration` wendet neue Workspace-Einstellungen an und analysiert offene Dokumente neu. `workspace/didChangeWorkspaceFolders` fügt diese Wurzeln hinzu oder entfernt sie, bevor offene Dokumente neu analysiert werden. Eine `workspace/didChangeWatchedFiles`-Benachrichtigung macht den Workspace-Symbolindex ungültig und analysiert offene Dokumente neu, sodass Änderungen auf der Festplatte sichtbar werden.

## Diagnosen und Sprachfunktionen

Nach `didOpen`, einem akzeptierten `didChange`, `didSave` oder einer Änderung der Workspace-Konfiguration veröffentlicht der Server `textDocument/publishDiagnostics`. Diagnosen werden nach Quelldatei gruppiert, einschließlich importierter Dateien, die der Analyzer meldet. Wird eine Datei fehlerfrei, veröffentlicht der Server ein leeres Diagnose-Array, damit veraltete Editormarkierungen verschwinden. Jede Diagnose enthält ihren LSP-Schweregrad, die Meldung, den stabilen Code (sofern verfügbar) sowie `source: "veroscript"`.

Die Abfrageergebnisse folgen dem Sprachmodell statt der Groß-/Kleinschreibung von Bezeichnern:

- Die Vervollständigung gruppiert aufrufbare Überladungen mit demselben sichtbaren Namen in einem Eintrag und listet jede quellsichtbare Signatur in einer eigenen Detailzeile auf. Im Aufrufkontext verwendet ein überladenes aufrufbares Element einen leeren Argument-Tabstopp, z. B. `Select(${0})`, statt zu raten, welche Überladungsparameter einzufügen sind. Ein nicht überladenes aufrufbares Element kann ein LSP-Snippet wie `Helper(${1:count}, ${2:name})` enthalten; Vervollständigungen generischer Typen können Snippets wie `HostPair<${1}, ${2}>` enthalten. Folgt auf den Ersetzungsbereich ein `<` (mit optionalen Leerzeichen oder Tabulatoren), lässt der Server das generische Snippet weg und fügt nur den Typnamen ein, um ein zweites `<` zu vermeiden. Die Vervollständigung aufrufbarer Elemente lässt ihr Snippet weg, wenn dem Ziel bereits eine öffnende Klammer `(` folgt, um doppelte Aufrufsyntax zu vermeiden. Snippet-Text wird nur gesendet, wenn der Client `textDocument.completion.completionItem.snippetSupport` ankündigt; andernfalls fällt die Einfügung auf Klartext zurück. Mit Snippet-Unterstützung verwenden variadische Host-Formatierungsfunktionen im Aufrufkontext einen leeren Argument-Tabstopp, z. B. `print(${0})`, statt Platzhaltern aus kombinierten Überladungsdetails. Ohne Snippet-Unterstützung wird nur der Funktionsname eingefügt. Host-Kataloge und Soft-Builtins nehmen an der Vervollständigung teil.
- An einer gültigen leeren oder Bezeichnerpräfix-Position im Rumpf einer Klasse oder Struktur kann die Vervollständigung Deklarationen für zugängliche geerbte virtuelle Mitglieder erzeugen, die nicht `final` und noch nicht implementiert sind, sowie für geeignete Schnittstellenmethoden, einschließlich nicht implementierter Anforderungen und überschreibbarer virtueller Standardimplementierungen. Generische Signaturen werden für den abgeleiteten Typ spezialisiert. Das Annehmen eines Kandidaten fügt ein Methodengerüst mit einem bearbeitbaren `throw 0;`-Rumpf ein; reine Schnittstellenimplementierungen fügen kein `override` hinzu. An einer leeren Cursorposition stehen dieselben Kandidaten als `refactor.rewrite`-Code-Aktionen bereit. Clients ohne Snippet-Unterstützung erhalten reinen Methodentext.
- Eine Vervollständigung aus einem qualifizierten Namensraum behält ihren Blattnamen in `label` und verwendet ein verfügbares Aufruf- oder generisches Typ-Snippet in `insertText` (sowie `textEdit.newText`, sofern vorhanden), wenn der Client Unterstützung ankündigt; andernfalls fügt sie den Blattnamen als Klartext ein. Ihr Container steht im standardmäßigen Feld `labelDetails.description`. Die optionalen Metadaten `$valencePresentation` stellen Valence gerenderten Label-/Deklarationstext und UTF-16-Semantikspannen bereit; andere LSP-Clients können sie ignorieren. Sie ändern niemals Filterung, Sortierreihenfolge oder den eingefügten Text.
- Die Vervollständigung von Namensraumsegmenten behält das Blatt in `label` und `filterText`. An einer Ausdrucks- oder Anweisungsstelle fügt das Annehmen eines Namensraums `::` ein, sofern auf den Ersetzungsbereich noch kein Trennzeichen folgt; `using namespace`-Ziele fügen nur das Blatt ein.
- Die Vervollständigung sortiert textuelle Trefferqualität vor kontextueller Priorität: exakt, groß-/kleinschreibungsunabhängig exakt, Präfix, Wortgrenzen-/Camel-Case-Treffer, enthalten, dann Teilsequenz-Treffer. Ihr `sortText` trägt diese vollständige Reihenfolge. Der erste Eintrag wird nur dann als `preselect` markiert, wenn seine Stufe (exakt, groß-/kleinschreibungsunabhängig exakt oder Präfix) strikt besser ist als jeder andere zurückgegebene Eintrag.
- Primitive und Container-Wörter sind eingebaute Typen. Eine primitive Schreibweise bleibt ein `keyword` in Vervollständigung, Hover und semantischen Tokens; eine Container-Schreibweise ist ein `type`/Typalias. Beide liefern lokalisierte Hover-Details, haben keine Quelldefinition und können nicht umbenannt werden.
- `completionItem/resolve` behält den ursprünglichen Vervollständigungseintrag bei und bewahrt mitgelieferte Dokumentation. Fehlt Dokumentation, ist aber `detail` vorhanden, stellt Resolve `detail` als Markdown-Dokumentation bereit.
- Hover liest zusammenhängende Kommentare vor Quelldeklarationen. Vervollständigungseinträge für im Quellcode definierte Präprozessormakros können ihren vorangehenden Kommentar tragen; Host-Vervollständigungsdokumentation stammt aus Binding-Metadaten. Hover formatiert Quell-Tags `@param`, `@return` und `@returns` mit lokalisierten Beschriftungen.
- Hover, Definition, Typdefinition, Referenzen, Umbenennung und semantische Tokens behandeln jedes bestätigte Namensraumsegment als Namensraum. Dies umfasst verschachtelte Benutzernamensräume und den reservierten Baum `std::`. Unvollständige Eingaben werden als Editorzustand behandelt; Hover kann den letzten strukturell nutzbaren Snapshot verwenden, wenn das aktuelle Token unverändert ist.
- `textDocument/declaration` ist mit der Definitionssuche kompatibel, da VeroScript in diesem Protokoll kein separates Vorwärtsdeklarationsziel besitzt.
- `textDocument/implementation` liefert abgeleitete Typen sowie passende Schnittstellen- oder virtuelle Mitgliedsüberschreibungen zurück; nur nicht-finale `virtual`-, `override`- oder `abstract`-Mitglieder mit passenden Parameter- und `const`-Signaturen qualifizieren sich. Mehrdeutige Typnamen-Treffer werden ausgelassen, und die Anfrage gibt sich nicht als Definitionssuche aus.
- `textDocument/prepareRename` validiert das Symbol und liefert seinen exakten Bereich sowie den Platzhalter zurück. Benutzernamensräume können zusammen mit ihren qualifizierten Verwendungen umbenannt werden. Standardbibliotheks-Namensräume sind schreibgeschützt und liefern einen Umbenennungsfehler.
- Die Typdefinitionssuche bevorzugt semantische Navigation und kann eine passende Typdeklaration aus einer parsertoleranten Gliederung oder einem unvollständigen Deklarationskopf wiederherstellen.
- Auswahlbereiche verschachteln sich vom Token unter dem Cursor über dessen Zeile bis zum gesamten Dokument.
- Dokumentlinks erkennen zitierte Modulpfade nach `import` oder `#include` (einschließlich eines optionalen `export`-Präfixes). Sie nutzen den Core-Modulresolver einschließlich des aktuellen Verzeichnisses, konfigurierter Suchpfade, Standardbibliotheks-Wurzeln und ungespeicherter offener Dokumente. Nicht aufgelöste Ziele behalten einen lokalen Link.
- Semantik-Token-Delta liefert eine vollständige Daten-Nutzlast, wenn das vorherige Ergebnis unbekannt oder veraltet ist. Stimmt die Ergebniskennung überein, liefert es die kleinste zusammenhängende Integer-Stream-Bearbeitung (oder eine leere Bearbeitungsliste) sowie eine neue Ergebniskennung.
- Die vollständige Legende der semantischen Tokens lautet `namespace`, `type`, `class`, `enum`, `interface`, `struct`, `variable`, `property`, `enumMember`, `function`, `method`, `macro`, `keyword`, `decorator`, `decoratorArgument`, `constant`, `label`, `string`, `number`, `comment` und `preprocessor`. Eine lexikalische Basis klassifiziert außerdem Sprach-/Typwörter, Direktivenköpfe und Makronamen. Sie deckt jede gültige physische Zeile ohne überlappende LSP-Spannen ab und bleibt verfügbar, während sich die Deklarationsanalyse von unvollständigen Eingaben erholt.
- Mitgliedsvervollständigung und Navigation folgen den strikten `.`- / `::`-Regeln: `obj.` bietet Instanzmitglieder und über Instanzen zugängliche statische Mitglieder an; `Type::` bietet statische Mitglieder, verschachtelte Typen, Enum-Werte und geeignete qualifizierte Methoden an; `obj.Ancestor::` bietet direkt aufrufbare Instanzmethoden von Basisklassen an; und `Super::` bietet zugängliche Felder und Methoden der unmittelbaren Basisklasse an. Vervollständigung, Hover, Signaturhilfe, Gliederung, Definition, Referenzen und Umbenennung erkennen außerdem `concept`-Deklarationen, `template<Concept T>`-Kurzformen, nachgestellte `requires (...)`-Klauseln und zweistufige `const`-Referenzsignaturen (`T&`, `T const&`, `const T&`, `const T const&`).
- Bereichsformatierung erweitert eine Auswahl sicher auf vollständige physische Zeilen und bewahrt die Einrückung umschließender Blöcke. Die Formatierung bewahrt wortgetreue Token-Abstände für Makroargumente, die an `#`-Stringifizierung beteiligt sind (`TOOL-02`). Ganzdokument-, Bereichs- und On-Type-Formatierung beachten `insertSpaces`: `insertSpaces=false` gibt einen Tabulator pro Ebene aus; andernfalls bestimmt `tabSize` die Leerzeichen pro Ebene, begrenzt auf 16 und standardmäßig vier bei fehlendem oder ungültigem Wert. On-Type-Formatierung wendet dieselbe lokale zeilensichere Bearbeitung nach `;`, `}` oder einem Zeilenumbruch an.
- Eine Code-Action-Anfrage liefert `source.formatDocument`, sofern `context.only` dies nicht ausschließt. Sie liefert außerdem `source.organizeImports` nur dann, wenn exakt doppelte Importzeilen identifiziert und sicher entfernt werden können; diese Aktion entfernt ausschließlich diese Duplikate.
- An einer leeren Cursorposition im Rumpf einer Klasse oder Struktur kann eine Code-Action-Anfrage außerdem `refactor.rewrite`-Aktionen für dieselben generierten Methodenimplementierungen liefern, die auch von der Vervollständigung angeboten werden. `context.only` kann diese Aktionen nach `refactor` oder `refactor.rewrite` filtern.
- Workspace-Symbolabfragen unterscheiden nicht zwischen Groß- und Kleinschreibung und trennen an Leerraum. Sie vergleichen Symbolnamen, qualifizierte Namen, Container, Details und Dateilabels; sowohl `::` als auch das ältere Trennzeichen `.` werden akzeptiert. Exakte und Präfix-Treffer stehen vor Fuzzy-Teilsequenz-Treffern. Jeder Eintrag trägt eine stabile `data.veroscriptSymbolId`; `workspaceSymbol/resolve` aktualisiert die Detail- und Container-Felder und behält bei unbekannter ID den ursprünglichen Eintrag bei.
- Dokumentsymbole und Workspace-Symbole stellen Namensraum-Container bereit. Dieselbe Deklarationsidentität wird selbst dann nur einmal zurückgegeben, wenn sie über mehrere importierte Pfade beobachtet wird. Host-Katalogeinträge ohne Quelldatei verwenden die URI `veroscript:host-bindings` und einen Nullbereich.

Gibt es für eine Anfrage kein zutreffendes Ergebnis, liefert der Server das für diese Methode passende LSP-`null` oder ein leeres Ergebnis zurück. Nicht unterstützte Methoden liefern JSON-RPC `-32601`; fehlerhafte Parameter liefern `-32602`, wenn die Methode ein bestimmtes Dokument oder eine bestimmte Position erfordert.

## Lokalisierung

Der Server verwendet dieselbe Lokalisierungsrichtlinie wie CLI und Runtime. Die Sprache in `initialize.locale` ändert die Darstellung von Diagnosen und Tooling, nicht die Skriptsemantik oder Symbolauflösung. Nachrichten-IDs und -Codes bleiben die stabile Integrationsgrenze; Clients sollten nicht anhand übersetzter Meldungstexte verzweigen. Fehlende übersetzte Dateien oder Schlüssel fallen auf den Katalog `en-US` zurück.

## Verwandte Referenzen

- [Tooling-Modul](index.md) für die C++-Abfrage- und Workspace-Oberfläche.
- [CLI-Referenz](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) für Kompilierungsoptionen, Skriptargumente und Paketbefehle.
- [Host-Bindings und Binding-Kataloge](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md) für Katalogfelder, Validierung und Laufzeitregistrierung.
- [Debugging](debugging.md) für den separaten DAP-Transport.

## Vom Host bereitgestellte Modulquellen

Der eigenständige Runtime-Language-Server verwendet für jede geöffnete Datei die installierten Pakete. Er sucht das nächstgelegene Projekt innerhalb des enthaltenden Workspace-Ordners. Gehört die Datei zu mehreren Ordnern, verwendet er den spezifischsten Ordner. Dateien außerhalb des Workspaces — einschließlich Dateien, die mit einer leeren Workspace-Ordnerliste geöffnet wurden — beginnen die Suche in ihrem eigenen Verzeichnis. Ist kein Projekt ausgewählt, kann der Server die aktuelle Runtime- oder SDK-Komponentenumgebung verwenden.

Für ein Projekt oberhalb der Workspace-Grenze setzen Sie `initializationOptions.veroscript.packageEnvironmentPath` auf dessen Verzeichnis. Relative Pfade beginnen im Startverzeichnis des Servers. Setzen Sie `packageComponentRoot` auf `true`, um stattdessen eine verifizierte Runtime- oder SDK-Komponente auszuwählen. Ein Host, der eine aufgelöste Modulumgebung über die Tooling-API übergibt, behält diese Umgebung für seine Verbindung bei.

Die Paketanalyse verwendet installierte öffentliche Module und Binding-Kataloge und liest die Umgebung nach Paketstatusänderungen neu ein. Führen Sie den Paketmanager explizit aus, um Abhängigkeiten zu installieren oder eine ausstehende Transaktion wiederherzustellen. Der Server protokolliert das betroffene Projekt und den Diagnosecode des Paketmanagers, wenn seine Umgebung nicht verwendet werden kann.

Festplattenquellen verwenden Datei-URIs. Clients, die dynamische Modulquellen unterstützen, setzen bei der Initialisierung `capabilities.experimental.veroscriptModuleEnvironment.dynamicModuleSources` auf `true`. Kündigt der Server dieselbe Fähigkeit an, übergeben Sie die gesamte zurückgegebene `veroscript-module:`-URI im Feld `uri` einer `veroscript/moduleSource`-Anfrage. Die URI identifiziert Projekt, installierte Generation und Kompilierungs-Snapshot. Die Antwort liefert schreibgeschützten Text und spiegelt die zugehörige Identität wider. Ist der Snapshot abgelaufen, liefert der Server `-32801`, sodass der Client den Benutzer zu einer erneuten Navigation auffordern kann. Feste vom Host bereitgestellte Umgebungen kündigen weiterhin ihren Initialisierungs-Fingerprint an und liefern für nicht verfügbare Quellen `null`.

Für eine gewöhnliche Typdeklaration in einer kompilierten Bibliothek kann der Server den beibehaltenen präprozessierten Text in einer schreibgeschützten Ansicht öffnen. Die `veroscript/moduleSource`-Antwort für diese Ansicht enthält `sourceView: "preprocessed"`. Der Server lässt Positionen weg, wenn er den Quelltext oder die entsprechenden Koordinaten nicht verifizieren kann.

<a id="rename-line-endings"></a>

## Zeilenenden beim Umbenennen

Sowohl `textDocument/prepareRename` als auch `textDocument/rename` lehnen ein einzelnes CR ab. Enthält ein von der Umbenennung betroffenes Dokument eines, liefert der Server keine Bearbeitungen zurück. Konvertieren Sie die betroffenen Dokumente nach LF oder CRLF und versuchen Sie es erneut.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/lsp.md) · [de-DE](lsp.md) · [es-ES](../es-ES/lsp.md) · [fr-FR](../fr-FR/lsp.md) · [it-IT](../it-IT/lsp.md) · [ja-JP](../ja-JP/lsp.md) · [ko-KR](../ko-KR/lsp.md) · [pt-BR](../pt-BR/lsp.md) · [ru-RU](../ru-RU/lsp.md) · [zh-CN](../zh-CN/lsp.md) · [zh-TW](../zh-TW/lsp.md)
