# Tooling-Modul

`VeroScriptTooling` ist die öffentliche Analyseschicht rund um den VeroScript-Sprachkern. Sie eignet sich für Editor-, Language-Server-, statische Prüf- und Debugger-Integrationen. Sie ersetzt nicht die Laufzeit-Einbettungs-API.

## Abfrageoberfläche

Die öffentliche C++-Oberfläche gliedert sich in folgende Operationen:

| Bereich | Zweck |
| --- | --- |
| Analyzer | Quelltext oder Dateien parsen und analysieren sowie strukturierte Diagnosen zurückgeben. |
| Formatter | Einen vollständig formatierten Quellersatz erzeugen. Die Formatierung arbeitet lexikalisch und expandiert keine Makros. |
| Vervollständigung und Aufrufhilfe | Kontextabhängige Vervollständigung, gruppierte Überladungskandidaten, Signaturhilfe, generierte geerbte/Schnittstellen-Methodenimplementierungen, Host-Metadaten, Soft-Builtins und Präprozessoreinträge. |
| Hover und Navigation | Aufgelöste Deklarationen, Dokumentationskommentare, Definitionen und namensraumbewusste Bereiche. |
| Gliederung und semantische Tokens | Dokumentsymbole und deklarationsbasierte Hervorhebung einschließlich Namensraum-, Makro-, Annotations- und Host-Symbolen. |
| Referenzen und Hervorhebungen | Dateiübergreifende Referenzen, Lese-/Schreibinformationen und Dokumenthervorhebungen. Inaktive Präprozessorzweige werden ausgeschlossen. |
| Umbenennung | Validierung, exakter Vorbereitungsbereich und Workspace-Textbearbeitungen. Benutzernamensräume werden unterstützt; Standardbibliotheks-Namensräume sind schreibgeschützt. |
| Workspace | Offene Puffer-Overlays, Analyse mehrerer Dokumente, Importauflösung und Workspace-Symbolsuche. |
| LSP-Transport | `VeroScriptLspStdio::Run` stellt JSON-RPC über Stdio bereit, einschließlich Completion Resolve, Typnavigation, Auswahlbereichen, Dokumentlinks, Semantik-Token-Deltas, Bereichsformatierung, Formatierungs-Code-Aktionen, Abbruch und Workspace-Invalidierung. |
| DAP-Transport | Die Debug-Session- und Adapter-Oberflächen ermöglichen Editor-Debugging über DAP. |

Generierte Methoden-Vervollständigungseinträge setzen `FCompletionItem::bOverrideMember`; `bImplementsInterfaceMember` ist `true`, wenn eine generierte Methode eine rein virtuelle Schnittstellenanforderung erfüllt; Überschreibungen virtueller Standardmethoden werden als geerbte Überschreibungen klassifiziert. `Documentation` verwendet die aktive Tooling-Locale. `InsertText` enthält das generierte Methodengerüst, und `bInsertTextSnippet` kennzeichnet seine Snippet-Platzhalter. Überladungskandidaten mit demselben Namen erscheinen als ein Eintrag mit jeder Signatur in einer eigenen Detailzeile. Der LSP sendet generierte Kandidaten als explizite Textbearbeitungen und verwendet reinen Methodentext, wenn der Client keine Snippets unterstützt.

Alle von der C++-Abfrage-API zurückgegebenen Quellpositionen sind einsbasiert. Offene Dokument-Overlays haben Vorrang vor Festplattendateien, sodass eine Workspace-Abfrage ungespeicherte Importe sieht. `FWorkspaceOptions` enthält Importpfade, Standardbibliotheks-Suchwurzeln, Defines, vordefinierte Makros, implizite Importe, projektweiten Zugriff und optionale Host-Binding-Metadaten. Sowohl `FAnalyzeOptions` als auch `FWorkspaceOptions` stellen außerdem `IncrementalCacheDirectory` (zur Aktivierung des lokalen inkrementellen `VSIC v3`-Festplattencaches) und `MaxParallelCompileThreads` (`0` nutzt die begrenzte Core-Standardrichtlinie, `1` erzwingt Single-Threaded-Kompilierung) bereit.

`FWorkspaceSymbolsOptions.WorkspaceRoots` liefert Wurzeln für die Symbolindexierung geschlossener Dateien und ist bewusst von `ImportPaths` getrennt: Das Indexieren eines Projekts macht nicht jedes indexierte Verzeichnis zu einem impliziten Importpfad. Die Grenzen `MaxWorkspaceFiles` und `MaxWorkspaceFileBytes` schützen Scans großer oder nicht vertrauenswürdiger Workspaces. `ShouldCancel` wird während eines langen Scans kooperativ geprüft; ein abgebrochenes Ergebnis setzt `FWorkspaceSymbolsResult::bCancelled` und darf nicht als frischer Index veröffentlicht oder gecacht werden. Die Workspace-Symbolsammlung entfernt doppelte Deklarationsidentitäten, sodass dieselbe über mehrere Importe beobachtete Deklaration nur einmal zurückgegeben wird.

`VeroScriptWorkspace::ImplementationDocument` findet abgeleitete Typen, passende Schnittstellen- oder virtuelle Mitgliedsüberschreibungen sowie separat definierte oder durch Annotationen generierte Funktions-/Methodenrümpfe. Deklarationsnavigation zielt weiterhin auf die Deklaration. `SourceImplementation` besitzt den Dateinamen des Rumpfs und speichert seine physische Position; ein leerer Dateiname bedeutet, dass kein separater Rumpf gebunden wurde. Die direkte Implementierungssuche für freie Funktionen und nicht-virtuelle Methoden durchsucht nicht den Workspace.

Native einbettende Hosts können `AnnotationProcessing` in Workspace-/Abfrageoptionen, `FLspStdioRunOptions` und `FDapStdioRunOptions`/`FDapLaunchArgs` übergeben. Verwenden Sie dieselbe eingefrorene Prozessor-Registry wie bei der Kompilierung. LSP-Factories und Abhängigkeitsleser müssen sicher für nebenläufige Protokoll-/Analyse-Worker sein. Aufgezeichnete Abhängigkeitsinhalte und deren Existenz werden vor der Wiederverwendung des semantischen Caches geprüft; Ergebnisse von Prozessoren mit `Cacheable=false` werden normal zurückgegeben, aber nicht gecacht.

Generierte Deklarationen behalten ihre virtuelle Identität für Abfragen, und Umbenennung wird abgelehnt. `GeneratedOrigin` identifiziert die physische erzeugende Annotation; standardmäßige LSP-Definitions-/Implementierungs- und Workspace-Symbolpositionen verwenden diesen Ursprung. Generierte Mitglieder bleiben für Vervollständigung und Signaturhilfe verfügbar, werden jedoch in der Gliederung eines physischen Dokuments weggelassen. Die Navigation führt keinen Prozessor erneut aus, um den Ursprung zu ermitteln.

Programm-Debugging erfasst generierten Code während des Ladens. Generierte Stack-Quellen tragen eine `sourceReference`; DAP `source` liefert den unveränderlichen erfassten Text zurück. `TryGetGeneratedSource` stellt denselben schreibgeschützten Text für native Debug-Hosts bereit. Ein Online-Domänen-Host kann die optionale Domänenmethode mithilfe der generierten Dokumente seines vorbereiteten Programms gemäß den Threading-Regeln der Domäne für angehaltene Abfragen implementieren.

`FormatRangeDocument` formatiert eine Auswahl über vollständige physische Zeilen und liefert den Ersetzungsbereich zurück; es schreibt nicht bloß ein einzelnes Token- oder Zeilenfragment um. Die Überladung, die `FWorkspaceSymbolsOptions` akzeptiert, wendet dieselben Workspace-Limits und die Abbruchprüfung auf die Implementierungssuche an; wird sie abgebrochen, wird `FNavigationResult::bCancelled` gesetzt und es sollten keine unvollständigen Definitionen veröffentlicht werden. `FormatDocument` und `FormatRangeDocument` besitzen Überladungen, die eine Einrückungsbreite sowie eine Leerzeichen-oder-Tabulatoren-Präferenz akzeptieren. Eine Breite von null behält den Workspace-Standard von vier Leerzeichen bei; `bInsertSpaces=false` gibt einen Tabulator pro Ebene aus. Der zustandslose Formatter akzeptiert dieselbe Stiloption. Der zustandslose Einstiegspunkt `VeroScriptFormat::FormatRangeSource` bietet denselben Vertrag über vollständige physische Zeilen ohne offenen Workspace.

Der Formatter verwendet Allman-Klammern für Blockrümpfe. `else`, `else if`, `catch`, `finally` sowie das abschließende `while` von `do…while` beginnen in neuen Zeilen, ausgerichtet an der vorangehenden schließenden Klammer. Ausdrucksinitialisierer behalten ihre Syntax; Literal-Inhalte und Präprozessordirektiven bleiben ohne Expansion erhalten.

Die Bereichsformatierung liefert keine Bearbeitungen zurück, wenn eine Grenze innerhalb eines Blockkommentars, einer rohen Zeichenkette oder einer mehrzeiligen Präprozessordirektive liegt. Wählen Sie die vollständige Direktive oder den folgenden gewöhnlichen Code aus, um weiter zu formatieren; Makrotext und Zeilenfortsetzungen bleiben unverändert.

Tooling löst Bezeichner aus dem geparsten Programm und dem Host-Katalog auf; es leitet semantische Arten nicht aus Groß-/Kleinschreibung ab. Der reservierte Baum `std` und Benutzernamensräume sind erstklassige Namensraumsymbole. Dadurch bleiben Vervollständigung, Hover, Navigation, Referenzen, Umbenennung, Gliederung und semantische Tokens konsistent, während ein qualifizierter Ausdruck bearbeitet wird.

Vervollständigungseinträge können die LSP-Snippet-Grammatik verwenden. Aufrufbare Einträge können Parameterplatzhalter einfügen, und generische Typeinträge können Typargument-Platzhalter einfügen. Der LSP-Adapter sendet Snippet-formatierten Einfügetext nur dann, wenn der Client `textDocument.completion.completionItem.snippetSupport` ankündigt; andernfalls sendet er Klartext. Das Ergebnis enthält außerdem stabile Sortierprioritäten und einen Ersetzungsbereich, damit ein Editor den Eintrag anwenden kann, ohne bereits getippte Geltungsbereichs- oder generische Trennzeichen zu duplizieren.

Namensraumsegment-Einträge unterscheiden sich von Mitgliedseinträgen: An Ausdrucks- oder Anweisungsstellen hängen sie `::` an `InsertText` an, wenn auf den Ersetzungsbereich noch kein Trennzeichen folgt. Folgt bereits `::` oder zielt die Vervollständigung auf `using namespace`, wird nur das Blatt eingefügt.

Bei einem Mitglied eines qualifizierten Namensraums behalten `FCompletionItem::Label` und `InsertText` den Blattnamen und ein etwaiges vorhandenes Snippet, während `LabelDescription` den qualifizierten Namensraum separat trägt. Im LSP ist dies standardmäßig `labelDetails.description`; Snippet-Text wird nur an Clients gesendet, die `textDocument.completion.completionItem.snippetSupport` ankündigen, andernfalls wird Klartext verwendet. Der Server kann zusätzlich `$valencePresentation` für Valences gerendertes Label/Deklaration sowie UTF-16-Semantikspannen senden; andere LSP-Clients können diese Erweiterung ignorieren. Diese Präsentationsfelder ändern niemals Filterung, Sortierung oder den eingefügten Text.

Die Vervollständigung ordnet die textuelle Trefferqualität vor der kontextuellen Priorität ein: exakt, groß-/kleinschreibungsunabhängig exakt, Präfix, Wortgrenzen- oder Camel-Case-Treffer, enthalten, dann Teilsequenz-Treffer. `FCompletionItem::MatchQuality` ist der primäre Schlüssel und `SortPriority` löst Gleichstände auf, daher sollten Integrationen die Ergebnisreihenfolge bewahren; das LSP-Feld `sortText` überträgt dieselbe vollständige Reihenfolge. Der LSP markiert den ersten Eintrag nur dann als `preselect`, wenn seine Stufe (exakt, groß-/kleinschreibungsunabhängig exakt oder Präfix) strikt besser ist als jeder andere zurückgegebene Eintrag. Primitive und Container-Typwörter sind eingebaute Typen: Primitive Schreibweisen bleiben `keyword`-Einträge in Vervollständigung, Hover und semantischen Tokens, während Container-Schreibweisen `type`- bzw. Typalias-Einträge sind. Beide haben keine Quelldefinition, und Umbenennung wird abgelehnt. Ihr beschreibender Hover-Text folgt der aktiven Tooling-Locale; Typkennungen und Protokollfelder bleiben unverändert.

Der LSP-Adapter stellt außerdem Completion-Item-Resolve, Typdefinitions- und Implementierungsnavigation, Token-/Zeilen-/Dokument-Auswahlbereiche, Import- und Include-Dokumentlinks, vollständige und minimale Delta-Semantik-Tokens, Ganzdokument-, zeilenerweiterte Bereichs- und On-Type-Formatierung sowie die Code-Aktionen `source.formatDocument`, sichere Duplikat-Import-Entfernung über `source.organizeImports` und generierte Methoden über `refactor.rewrite` bereit. Er akzeptiert Abbruch sowie Benachrichtigungen zu Workspace-Ordnern oder überwachten Dateien zur Invalidierung; die Symbolindexierung geschlossener Dateien wird zwischen diesen Änderungen gecacht. `VeroScriptLspStdio::Run` akzeptiert `FLspStdioRunOptions`, einschließlich `DefaultWorkspaceRoots` für die Indexierung geschlossener Dateien, wenn der Client weder `workspaceFolders` noch `rootUri` angibt; clientseitige Wurzeln ersetzen diesen Standard.

Der Analyzer und alle Abfragen akzeptieren Präprozessordefinitionen und Quell-Overlays. Binding-Kataloge fügen Host-Funktionen, Typen, Mitglieder, Annotationen, generische Vorlagen und Dokumentation demselben Abfragemodell hinzu. Ein Katalog enthält ausschließlich Metadaten; der Host muss weiterhin das passende Laufzeitverhalten registrieren.

Für Lebenszyklus, Fähigkeiten, Einstellungen, Abbruch und die exakten LSP-Methoden auf Protokollebene siehe [Language Server Protocol](lsp.md). Für den separaten Debugger-Transport siehe [Debugging](debugging.md).

## Debug Adapter Protocol

Der Prozess `veroscript-dap` unterstützt DAP über Standardeingabe/-ausgabe oder TCP. Die CLI-Form lautet:

```powershell
veroscript --debug hello.vs
veroscript --debug --dap-port=4711 hello.vs
```

`--dap-port` erfordert `--debug` und einen Port von 1 bis 65535. TCP bindet standardmäßig an `127.0.0.1`; `--dap-bind=<address>` ändert die Bind-Adresse und erfordert den TCP-Modus. DAP `launch` oder `attach` liefern Programm und Argumente. Das Debugging verwendet die VM, daher spiegelt seine Leistung nicht die gemischte oder JIT-Ausführung wider.

Der Adapter implementiert Quellzeilen-Haltepunkte über `setBreakpoints`. Ausnahme- und Funktions-Haltepunkte sind nicht implementiert. Eine leere `setExceptionBreakpoints`-Anfrage ist nur als Löschoperation für den standardmäßigen Client-Start-Handshake erfolgreich; nicht-leere Ausnahmefilter und alle `setFunctionBreakpoints`-Anfragen liefern eine fehlgeschlagene DAP-Antwort. Ein Client darf diese Haltepunktklassen nicht als aktiviert anzeigen.

Ein vor `launch` oder `attach` gesetzter Quell-Haltepunkt ist ausstehend und nicht verifiziert. Nach dem Laden des Codes sendet der Adapter das standardmäßige `breakpoint`-Ereignis mit `reason: "changed"` und derselben DAP-ID. Er verifiziert nur eine Zeile, die zu genau einer kompilierten Quelle gehört, nach der Präprozessierung aktiv bleibt und einen ausführbaren Ort besitzt; er fällt niemals auf einen Abgleich nach Basisnamen zurück. Clients müssen die zurückgegebene physische Zeile verwenden, die innerhalb einer Funktion auf die nächste ausführbare Zeile vorrücken kann. Siehe [Debugging](debugging.md) für die vollständigen Bindungsregeln.

Für prozessinterne Integrationen folgt `VeroScriptDapAdapter` dem Lebenszyklus `Initialize` → `Launch` oder `Attach` → `SetBreakpoints` → `ConfigurationDone`. Der prozessinterne Aufruf `ConfigurationDone` läuft synchron; Wire-Hosts müssen ihn auf einem Ausführungs-Worker aufrufen, damit der Protokoll-Thread weiterhin `pause`, `terminate` und Anfragen im angehaltenen Zustand verarbeiten kann. `Attach` lädt ein Programm mit demselben Loader wie `Launch`; es hängt sich nicht an eine bereits laufende VM an. `Pause` und `Terminate` sind threadsichere kooperative Steuerungen, und `IsStopped()`/`IsRunning()` geben den aktuellen Ausführungszustand an.

`VeroScriptDapStdio::Run` akzeptiert `FDapStdioRunOptions` für Standardwerte wie `DefaultProgram`, `DefaultScriptArgs`, `DefaultStdlibSearchPaths`, `DefaultEnvironment`, `DefaultWorkingDirectory` und `DefaultInput`. Ein Einbettungs-Host kann `LiveBindings` setzen, um seine registrierten Host-Funktionen zu verwenden; der nicht im Besitz befindliche Katalog muss während des gesamten DAP-Laufs gültig bleiben. Ohne Live-Bindings liefert `bindingCatalogPaths` Metadaten-/Stub-Bindings für Analyse und Start.

`VeroScriptDapTcp::Run` akzeptiert `FDapTcpRunOptions`. `MaxSessions=0` akzeptiert weiterhin Clients, bis der Host stoppt, `Port=0` wählt einen ephemeren Port und meldet ihn über `OnListening`, und `BindAddress` sollte normalerweise `127.0.0.1` sein. `bAnnounceListen=false` deaktiviert die standardmäßige Bereitschaftsmeldung auf dem Fehlerstream. Der Stdio-Host liefert `0` für eine saubere Session, `1` für einen Protokoll- oder E/A-Fehler und `2`, wenn der Client die Host-Terminierung anfordert.

### Protokollunabhängige Debug-Sessions

`VeroScriptDebugSession` ist die wiederverwendbare C++-Schicht unterhalb des DAP-Adapters. Verwenden Sie sie, wenn ein Host oder ein eigener Adapter Laden, Haltepunkte, synchrone Stopp-Callbacks, Inspektion und Laufergebnisse benötigt, ohne das DAP-Wire-Protokoll zu implementieren. `LoadSource` und `LoadFile` akzeptieren dieselben Importpfade, Defines, vordefinierten Makros, Quell-Overlays, optionalen Binding-Kataloge, impliziten Importpfade, Importrichtlinien und Standardbibliotheks-Wurzeln wie die Workspace-Schicht.

`BindBreakpoint` ist der strenge Quell-Haltepunktpfad für einen Adapter. Sie löst eine einsbasierte physische Zeile gegen genau eine kompilierte Quelle auf und liefert `FBreakpointBinding`: eine von null verschiedene `Id` und die tatsächliche physische `Line` bei erfolgreicher Bindung oder eine lokalisierte `Message`, wenn keine Bindung möglich ist. Eine Zeile innerhalb einer Funktion kann auf die nächste ausführbare Zeile vorrücken; Aufrufer müssen die zurückgegebene Zeile verwenden, statt die angeforderte anzunehmen.

Konfigurieren Sie laufspezifische Argumente, Umgebung, Arbeitsverzeichnis, Eingabe, maximale Aufruftiefe, das angeforderte Backend oder die JIT-Richtlinie vor `Run`. Das zurückgegebene `FDebugRunResult` enthält `bSuccess`, strukturierte `Diagnostics`, getrenntes `Output` und `ErrorOutput` sowie `ExitCode`. Der Debugger erzwingt weiterhin `Vm` als effektives Backend; das angeforderte Backend und die JIT-Richtlinie bleiben als Konfiguration erhalten, und JIT-Statistiken zeichnen hauptsächlich die daraus resultierende Invalidierung auf.

`SetStopHandler` läuft synchron, während die Ausführung angehalten ist. Der Handler kann `GetStackTrace`, `GetLocals`, `GetChildren`, `Evaluate`, `SetLocal` und `SetChild` verwenden und anschließend mit `SetRunMode` zwischen `Continue`, `StepIn`, `StepOver` oder `StepOut` wählen. `RequestPause()` und `RequestCancel()` sind threadsichere kooperative Steuerungen für einen asynchronen Host. Gewöhnliche Session-Konfiguration und `Run`-Aufrufe müssen auf dem steuernden Thread bleiben; halten Sie die Session am Leben, bis eine angeforderte Operation zurückkehrt.

## Öffentliche Bibliotheksgrenze und Lokalisierung

Verwenden Sie die mit dem SDK ausgelieferten öffentlichen Tooling-Header. Reine Implementierungsdateien gehören nicht zur unterstützten Integrationsfläche. Das Tooling-Modul nutzt dieselben Lokalisierungskataloge wie CLI und Runtime. Diagnosecodes und Nachrichtenargumente bleiben über alle Anzeigesprachen hinweg stabil; die Sprachwahl ändert die Darstellung, nicht die Skriptsemantik. Siehe [Diagnoselokalisierung](../../../../../VeroScript/Resources/Docs/User/de-DE/localization.md).

## Aktuelle syntaxbewusste Editorabdeckung

Vervollständigung, Gliederung, Hover, Signaturhilfe und semantische Tokens erkennen Deklarationsgruppen gleichen Typs, `do`/`while`, klassische `for`-Klauseln mit Ausdruckslisten sowie vorzeichenbehaftete 8-Bit-`char`-Literale. Ein Initialisierer wird aufgelöst, bevor seine eigene Deklaration eingeführt wird; ein überschattender Name oder eine lokale Variable eines verschachtelten Lambdas sickert nicht in einen späteren Deklarationsinitialisierer oder einen `for`-Schrittausdruck durch. Eine mehrzeilige rohe Zeichenkette erhält ein String-Semantik-Token pro physischer Zeile, und Text, der innerhalb dieses Literals wie ein Kommentarzeichen aussieht, wird niemals als Kommentar klassifiziert.

## Workspace-Analysebeobachter

`VeroScriptWorkspace::AnalyzeAll(OnDocument)` ruft seinen Beobachter synchron einmal pro Dokument mit einem ausgeliehenen Pfad und Analyseergebnis auf. Kopieren Sie Daten, die den Callback überleben müssen. Der Beobachter darf Dokumente in diesem Workspace während der Analyseiteration weder öffnen noch schließen oder anderweitig verändern.

## VM-Auswahl für eingebettete Analyse und Debugging

Direkte Tooling-Hosts wählen einen Interpreter explizit aus. Verwenden Sie `VeroScriptDebugSession::SetVmBackendFactory`/`SetVmBackendPath` vor der Ausführung oder geben Sie `VmBackendFactory`/`VmBackendPath` in `FDebugLoadOptions` oder `FDapStdioRunOptions` an. Factory und Pfad schließen einander aus. Die Auswahl friert ein, sobald die Ausführung beginnt; Leeren oder Neuladen behält die Domäne bei und erlaubt keinen Austausch. Eine fehlgeschlagene Auswahl bewahrt das vorherige Backend. Ein passender Runtime-Launcher liefert sein Produkt-Backend mit; das alleinige Linken von Tooling tut dies nicht.

Abfragen, die Skript-Kompilierungserweiterungen ausführen, nutzen die `ScriptCompileExtensions`-Optionen einschließlich `VmBackendFactory` oder `VmBackendPath` auf den Analyse-/Workspace-Optionen. Debug-Ladevorgänge erben ihren gewählten Interpreter, sofern kein explizites Compile-Erweiterungs-Backend angegeben wurde. Parsing und gewöhnliche Analyse ohne Ausführung solcher Erweiterungen benötigen keine VM. Halten Sie das gewählte Backend und dessen besitzende Ressourcen während der Host-Operation am Leben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
