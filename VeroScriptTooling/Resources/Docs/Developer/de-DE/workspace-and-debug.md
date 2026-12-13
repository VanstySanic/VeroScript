# Workspace, LSP und DAP

## Workspace-Zustand

`VeroScriptWorkspace` ist die zustandsbehaftete Grenze für Projekt- und Modulkontext. Sie besitzt Overlays geöffneter Dokumente, Quell- und Importauflösung, dateiübergreifende Analyse, Workspace-Symbole, Präprozessorkontext und Binding-Katalog-Eingaben. Ein offenes Overlay hat Vorrang vor der entsprechenden Datei auf der Festplatte. Das Schließen des Dokuments beendet die Lebensdauer dieses Overlays.

`TryGetDocument` liefert eine eigene Kopie eines einzelnen offenen Puffers. Ein fehlender Pfad liefert `false` und lässt die Ausgabe unverändert. Verwenden Sie `SnapshotDocuments` für Abfragen, die alle Puffer benötigen; LSP-Lesevorgänge für einzelne Dokumente kopieren keine unbeteiligten Quellen.

Workspace-Optionen umfassen Importpfade, den Standardbibliothekspfad, implizite Importe, Defines, vordefinierte Makros, die Richtlinie für zirkuläre Importe, projektweiten Zugriff sowie geordnete Binding-Katalogpfade. Kataloge werden der Reihe nach zusammengeführt; doppelte Definitionen werden abgelehnt. Ein Katalog beschreibt Host-Funktionen, Typen, Mitglieder, Annotationen, Vorlagen und Dokumentation. Er registriert kein Laufzeitverhalten.

Der LSP lädt Binding-Kataloge neu, wenn sich Dateizeitstempel oder -größen ändern oder ein Katalog-Watcher eine Änderung meldet. Er lädt den vollständigen Ersatz, bevor er ihn in den Workspace eintauscht; ein nicht verfügbarer oder unvollständiger Katalog behält die letzten gültigen Bindings bei und meldet über `window/logMessage` einen Offline-Status. Ein späterer gültiger Snapshot aktualisiert die Analyse.

## Dokumentlebenszyklus und Invalidierung

Der LSP-Host erstellt bei `textDocument/didOpen` ein Overlay, wendet bei `textDocument/didChange` inkrementelle Änderungen an, aktualisiert es bei `textDocument/didSave` aus dem optionalen Feld `text` und entfernt es bei `textDocument/didClose`. Diagnosen werden nach dem Öffnen, nach einer akzeptierten Änderung, beim Speichern und nach einer Änderung der Workspace-Konfiguration veröffentlicht.

Dokumentversionen werden pro URI verfolgt. Eine Änderung, deren Version älter oder gleich der zuletzt akzeptierten Version ist, wird ignoriert, sodass verzögerte Client-Nachrichten keinen neueren Text überschreiben können. Das erneute Öffnen einer URI startet eine neue Overlay-Lebensdauer.

Der LSP-Host kann während einer laufenden Anfrage weiter Eingaben lesen, die Anfrageverarbeitung ist jedoch begrenzt und erfolgt in Übertragungsreihenfolge. Ein Client kann eine ausstehende Anfrage mit `$/cancelRequest` abbrechen; der Server meldet JSON-RPC `-32800`.

## Ablauf der Sprachfunktionen

Die direkten Dienste und ihr Geltungsbereich sind:

- `VeroScriptAnalyzer`: workspace-bewusste Diagnosen einschließlich importierter Dateien;
- `VeroScriptComplete`: kontext- und präfixbewusste Vervollständigung;
- `VeroScriptCallHelp`: aufrufbare Signaturen und Hilfe zur Argumentposition;
- `VeroScriptHover`: aufgelöste Symbol- und Typinformationen;
- `VeroScriptNavigation`: Definitions- und Deklarationspositionen;
- `VeroScriptFindReferences`: Referenzen im angeforderten Quellkontext;
- `VeroScriptDocumentHighlight`: auf die aktuelle Datei gefilterte Referenzen;
- `VeroScriptOutline`: parsertolerante Dokumentsymbole;
- `VeroScriptWorkspaceSymbols`: abgeflachte Symbole über den gesamten Workspace;
- `VeroScriptRename`: validierte Ziele und neu aufgelöste Referenzbearbeitungen; sowie
- `VeroScriptFormat`: Textbearbeitungen für das gesamte Dokument oder auf vollständige Zeilen erweitert.

Der LSP-Adapter stellt diese Dienste über Vervollständigung und Completion Resolve, Hover, Definition, Deklaration, Typdefinition, Implementierung und Typhierarchie, Dokumentsymbole, Auswahl- und Faltungsbereiche sowie Dokumentlinks, vollständige und Delta-Semantik-Tokens, Signaturhilfe, Referenzen und Hervorhebungen, `prepareRename` und `rename`, Dokument-, Bereichs- und On-Type-Formatierung, die Code-Aktionen `source.formatDocument`, `source.organizeImports` und `refactor.rewrite` sowie Workspace-Symbole mit Resolve bereit. `source.organizeImports` wird zurückgegeben, wenn exakt doppelte Importe sicher entfernt werden können. `refactor.rewrite` bietet generierte Methodenimplementierungen an einer leeren Cursorposition innerhalb einer Klasse oder Struktur an. Bereichsformatierung erweitert die angeforderte Auswahl auf vollständige physische Zeilen und liefert den tatsächlichen Ersetzungsbereich zurück; die Auswahl muss nicht das gesamte Dokument umfassen.

Namensraumsegmente werden semantisch aufgelöst, nicht anhand der Groß-/Kleinschreibung von Bezeichnern. Dies umfasst verschachtelte Benutzernamensräume und den `std::`-Namensraumbaum. Host-Katalogeinträge und Soft-Builtins können an semantischen Ergebnissen teilnehmen; reine Host-Positionen verwenden die virtuelle URI `veroscript:host-bindings`.

Die Vervollständigung behält `FCompletionItem::MatchQuality` als primären textuellen Rang und verwendet `SortPriority` nur zur Entscheidung von Gleichständen. Adapter müssen die Ergebnisreihenfolge bewahren; das LSP-Feld `sortText` bildet dieselbe Reihenfolge ab und weist `preselect` nur einem eindeutig besseren exakten, groß-/kleinschreibungsunabhängig exakten oder Präfix-Treffer zu. Primitive Wörter bleiben `Keyword` in Vervollständigung, Hover und semantischen Tokens; Container-Wörter sind `TypeAlias`/`type`. Beide sind eingebaute Typen mit lokalisierten Anzeigedetails, ohne Quelldefinition und niemals Ziele einer Umbenennung. Verwenden Sie die Katalogschlüssel `tooling.builtin_type.detail` und `tooling.builtin_type.documentation` für diese Anzeigetexte; übersetzen Sie keine Protokollfelder oder Typkennungen.

Aufrufbare Überladungen mit demselben sichtbaren Namen werden zu einem Vervollständigungseintrag gruppiert, mit einer quellsichtbaren Signatur pro Detailzeile. Im Aufrufkontext verwendet die Gruppe einen leeren Argument-Snippet-Tabstopp, statt Parameter einer einzelnen Überladung auszuwählen. An einer leeren oder Bezeichnerpräfix-Position im Rumpf einer Klasse oder Struktur bietet die Vervollständigung zudem zugängliche, nicht-finale geerbte virtuelle Mitglieder an, die noch nicht implementiert sind, sowie geeignete Schnittstellenmethoden, einschließlich rein virtueller Anforderungen und überschreibbarer virtueller Standardimplementierungen. Generische Signaturen werden für den abgeleiteten Typ spezialisiert; der generierte Methodenrumpf enthält einen bearbeitbaren `throw 0;`-Stub. Reine Schnittstellenimplementierungen lassen `override` weg. An einer leeren Cursorposition stehen diese Kandidaten auch als `refactor.rewrite`-Code-Aktionen bereit.

Generierte Vervollständigungseinträge setzen `FCompletionItem::bOverrideMember`; `bImplementsInterfaceMember` unterscheidet Schnittstellenimplementierungen von geerbten Überschreibungen. `Documentation` verwendet die aktive Tooling-Locale, und `bInsertTextSnippet` markiert das generierte Snippet in `InsertText`.

Bei einem Mitglied eines qualifizierten Namensraums behalten `FCompletionItem::Label` und `InsertText` den Blattnamen und jedes vom Tooling erzeugte Snippet; `LabelDescription` enthält den qualifizierten Namensraum. Fügen Sie bei der Serialisierung nach LSP Snippet-Text nur dann hinzu, wenn der Client `textDocument.completion.completionItem.snippetSupport` ankündigt; senden Sie andernfalls den Blattnamen als Klartext. Serialisieren Sie den Namensraum als standardmäßiges LSP `labelDetails.description`. Das optionale `$valencePresentation` ergänzt Valences gerendertes Label/Deklaration sowie UTF-16-Semantikspannen, die andere LSP-Clients ignorieren können. Es darf Filterung, Sortierung oder Einfügung nicht verändern.

Der LSP-Adapter für semantische Tokens führt aufgelöste semantische Spannen mit einer Lexer-Basis zusammen. Der Fallback deckt Sprach-/Typwörter, Direktiven, Makros sowie Literale/Kommentare auf jeder gültigen physischen Zeile ab, bleibt während der Parse-Wiederherstellung nutzbar und entfernt Überlappungen vor der Kodierung des LSP-Streams.

## Diagnosen und Lokalisierung

Diagnosen werden nach der von der Analyse gemeldeten Quelldatei gruppiert. Importierte Dateien erhalten daher ihre eigene `textDocument/publishDiagnostics`-Benachrichtigung. Das analysierte Dokument wird auch im fehlerfreien Zustand veröffentlicht, und Dateien, die in der vorherigen Analyse Diagnosen hatten, in der aktuellen aber nicht mehr, werden explizit mit einer leeren Liste geleert.

`initialize.locale` ist eine BCP-47-Präferenz für Diagnose- und Tooling-Anzeigetexte. Nicht unterstützte Präferenzen behalten den über die Prozessumgebung gewählten Katalog bei; fehlende Dateien oder Schlüssel fallen auf `en-US` zurück. Stabile Diagnosekennungen und Nachrichtenargumente bleiben maschinenlesbare Daten. Protokollfelder, URIs, Pfade, Bezeichner, Typnamen und Quelltext werden niemals übersetzt.

## Debugging

`VeroScriptDebugSession` bildet Core-Laden, Ausführung, Stopp-Callbacks, Stackframes, Scopes, Variablen und Auswertung auf Tooling-Daten ab. `VeroScriptDapAdapter` bildet diese Ergebnisse auf DAP-Nachrichten ab, während `VeroScriptDapStdio` und `VeroScriptDapTcp` unabhängige Transporte bereitstellen. Sie dürfen weder VM-Auswertung noch Haltepunktsemantik oder Objektlebensdauer neu implementieren.

`VeroScriptDebugSession::SetOutputHandler` empfängt geleerte Ausgaben während eines aktiven `Run()`. Der Callback erhält den Textabschnitt und ein Boolean, das Standardfehlerausgabe von Standardausgabe unterscheidet. `FDebugRunResult` erfasst die vollständigen Streams in `Output` und `ErrorOutput`, und der DAP-Adapter sendet entsprechende `stdout`- und `stderr`-Output-Ereignisse, bevor der Lauf endet.

DAP-Protokollbezeichner, Pfade und Ausdruckstexte bleiben von der Lokalisierung unberührt. Für die benutzerseitige LSP-Einrichtung und -Konfiguration siehe die [Language Server-Referenz](../../User/de-DE/lsp.md).

## Debug-Session-Vertrag

Der Core besitzt keinen impliziten Interpreter. Native Hosts wählen ein Backend über `SetVmBackendFactory` / `SetVmBackendPath` oder die einander ausschließenden Felder `FDebugLoadOptions::VmBackendFactory` / `VmBackendPath`. `FDapLaunchArgs` und `FDapStdioRunOptions` tragen dieselbe hostseitige Auswahl; dies sind keine DAP-JSON-Argumente. Die eigenständigen LSP- und DAP-Produkte wählen bereits die offizielle VM aus. Die Debug-Session behält eine Ausführungsdomäne bei: Nach Beginn der Ausführung ist ihre Backend-Auswahl fixiert, auch über `Clear` und erneutes Laden hinweg. Das Wiederholen derselben Factory, desselben Verzeichnisses oder eines äquivalenten Bibliothekspfads in den Ladeoptionen ist eine No-Op. Eine abgelehnte Backend-Auswahl während des Ladens löscht das alte Programm und den Debugger-Zustand, sodass ein späteres `Run` keinen veralteten Code ausführen kann.

Bei Debug-Ladevorgängen erbt eine nicht angegebene `ScriptCompileExtensions`-VM-Auswahl die Factory der Debug-Domäne. Workspace-Abfragen bewahren eine explizite Compiler-VM-Auswahl pro Anfrage. Das alleinige Auswählen einer Compiler-VM führt keine Erweiterungen aus und deaktiviert keine Analysecaches für gewöhnlichen Quellcode; tatsächliche Wurzeln/Importe und Verarbeitungsrichtlinien steuern weiterhin Vorbereitung und Cache-Fähigkeit.

`VeroScriptDebugSession` ist protokollunabhängig und kann sicher direkt in einer IDE, einem Testprozess oder einem Adapter gehostet werden. `LoadSource` und `LoadFile` liefern `FDebugLoadResult` und kompilieren mit Overlays, Defines, Importrichtlinien und einem optionalen nicht im Besitz befindlichen Binding-Katalog. `Clear` macht das geladene Modul und seinen Debugger-Zustand ungültig. `SetBreakpoint` liefert eine sessionlokale Kennung und akzeptiert ein Quelldateilabel, eine einsbasierte Zeile und eine optionale Bedingung.

`BindBreakpoint` ist der strengere Adapterpfad: Sie löst eine einsbasierte physische Quellzeile über die Präprozessor-Zuordnung gegen genau eine kompilierte Quelle auf und registriert anschließend ausschließlich die aufgelöste präprozessierte Position über `SetExactBreakpoint`. Für eine inaktive, fehlende, mehrdeutige oder außerhalb des Bereichs liegende Anfrage oder eine nicht ausführbare Anfrage ohne geeigneten Ort liefert sie keine Registrierung zusammen mit lokalisiertem Anzeigetext. Eine Anfrage innerhalb einer Funktion darf auf deren nächste ausführbare physische Zeile vorrücken; die Modulinitialisierung erfordert eine exakte Zeile.

`SetRunMode` wählt Continue-, Step-In-, Step-Over- oder Step-Out-Verhalten. `SetExecutionBackend`, `SetMaxCallDepth` und `SetJitPolicy` werden vor dem VM-Lauf angewendet. `GetLastJitStats` meldet den jüngsten Ausführungs-Snapshot. Das Anhängen eines Debuggers erzwingt `Vm` als effektives Backend und macht den JIT-Cache ungültig, sodass das Debugger-Verhalten niemals von einem nativ kompilierten Einstieg abhängt.

Stopp- und Ausgabehandler arbeiten synchron. Der Stopp-Handler erhält `EDebugStopReason`; der Ausgabehandler erhält Text plus ein Fehlerstream-Flag. `GetStackTrace`, `GetLocals`, `GetChildren` und `Evaluate` sind im angehaltenen Zustand zulässig. `SetLocal` und `SetChild` aktualisieren den gewählten angehaltenen Wert und liefern strukturierte Auswertungsfehler, statt protokollspezifische Fehler zu werfen. `FDebugRunResult` bewahrt Diagnosen, Ausgabe, Fehlerausgabe und Exit-Code; das Erfolgsflag muss getrennt vom Exit-Code interpretiert werden.

## Lebenszyklus des DAP-Adapters

`VeroScriptDapAdapter` ist ein prozessinterner Anfrage-/Ereignis-Mapper, kein DAP-Wire-Server. Ein Host ruft `Initialize`, dann `Launch` oder `Attach` auf, installiert Haltepunkte und ruft `ConfigurationDone` auf. `ConfigurationDone` blockiert über `Run` und sendet `Stopped`, gefolgt von Ausgabe- und Abschlussereignissen nach Bedarf. Die Hauptthread-ID ist die stabile Einzelthread-ID des Adapters.

`setBreakpoints` behält stabile DAP-IDs, auch wenn eine Quelle ihre Einträge ersetzt. Vor dem Laden sind die Einträge ausstehend und nicht verifiziert. Das Laden bindet sie über `BindBreakpoint` neu und sendet für jeden Eintrag ein `Breakpoint`-Ereignis; Wire-Adapter serialisieren es als standardmäßiges `breakpoint`-Ereignis mit `reason: "changed"`. Die zurückgegebene DAP-Zeile ist die tatsächlich gebundene physische Zeile, nicht notwendigerweise die angeforderte Zeile.

`Continue`, `Next`, `StepIn`, `StepOut`, `StackTrace`, `Scopes`, `Variables`, `Evaluate` und `SetVariable` sind zulässig, solange der Adapter einen angehaltenen Kontext meldet. Im Load-and-Run-Pfad ist der synchrone Stopped-Ereignis-Callback der richtige Ort für diese Aufrufe; eine Live-Domäne bearbeitet diese Anfragen auf ihrem Protokoll-Thread, während die vom Host gesteuerte Ausführung pausiert bleibt. Die prozessinterne `Attach`-Methode (Wire `attachMode: "program"` oder ausgelassen) lädt eine Quelle oder Datei mit derselben Semantik wie `Launch`; sie hängt sich nicht an eine bereits laufende VM an. `Disconnect` setzt einen aktiven Lauf fort und räumt nach dessen Rückkehr auf.

Für eine vom Host vorbereitete persistente Laufzeit übergeben Sie eine `IVeroScriptLiveDebugDomain` an die vierargumentige Überladung von `VeroScriptDapStdio::Run` (oder die zweiargumentige Überladung von `VeroScriptDapTcp::Run`) und senden DAP `attach` mit `attachMode: "domain"` und `domainId`. Der Body der `initialize`-Antwort setzt `veroscriptSupportsDomainAttach` nur dann auf `true`, wenn dem Server eine Domänenbrücke übergeben wurde; andernfalls ist der Wert `false`. Clients müssen verlangen, dass dieses Feld exakt `true` ist, bevor sie eine Domain-Attach-Anfrage senden. Ein fehlendes oder falsches Feld bedeutet, dass Domain-Attach nicht verfügbar ist; fallen Sie nicht auf Program-Attach oder Launch zurück, da ältere Hosts `attachMode` ignorieren und ein Programm laden könnten. Sofern vorhanden, muss `attachMode` in einer `attach`-Anfrage die Zeichenkette `domain` oder `program` sein; `domainId` muss eine Zeichenkette sein und ist nur im Domain-Modus gültig. Ungültige Felder lassen die Anfrage fehlschlagen, ohne auf Programmladen zurückzufallen. Die Attach-Antwort enthält Host-/Domänenidentität, Quell- und Binding-Revisionen, Quellversionen sowie domänenspezifische Zielfähigkeiten. Die DAP-`initialize`-Fähigkeiten beschreiben den Adapter über seine Launch- und Attach-Modi hinweg; verwenden Sie die Attach-Antwort für die unterstützten Operationen dieser Domäne. `configurationDone` aktiviert Haltepunkte, ohne ein Programm zu starten; die Verbindung bleibt über aufeinanderfolgende Host-Aufrufe hinweg offen. Die Domänenimplementierung verantwortet die Debugger-Einrichtung vor der Ausführung, Safe-Point-Dispatch, Invalidierung pausierter Frames und die Fortsetzungsrichtlinie beim Trennen. Der Adapter hängt sich nicht an eine VM an, die bereits JIT-Code ausführt. Ein Standard-Disconnect lässt den Host am Leben. Der Host muss das Domänenobjekt behalten, bis die DAP-Session endet. Dieses Protokoll stellt genau einen aktiven Debug-Kontext als DAP-Thread 1 bereit; Hosts mit nebenläufigen Aufrufen müssen ihre debuggten Kontexte für diese Domäne serialisieren.

Prozessinterne Hosts dürfen einen Live-`IHostBindingCatalog` über Launch-Argumente übergeben. Ein Out-of-Process-Adapter muss serialisierte Katalogdaten verwenden und darf den prozessinternen Zeiger nicht behalten. DAP-Namen, Pfade, Ausdrücke, Quellkoordinaten und Ereignis-Nutzdatenfelder sind Maschinendaten und bleiben von der Lokalisierung unberührt.

## Debug-Ausgabe- und Abschlusssemantik

`VeroScriptDebugSession::Run` bewahrt die Unterscheidung zwischen beobachtbarer Ausgabe und Prozessabschluss:

- `FOutputHandler` erhält `stdout` zeilengepuffert. Eine vollständige Zeile, `std::console::flush` oder der begrenzte ausstehende Puffer der Implementierung leert das aktuelle Fragment; `stderr` wird sofort weitergeleitet.
- `FDebugRunResult::Output` und `FDebugRunResult::ErrorOutput` behalten die vollständigen erfassten Streams auch ohne installierten Ausgabehandler. Ausnahmen im Handler werden vom debuggten Programm isoliert.
- `bSuccess` beschreibt den Ausführungserfolg, nicht das Prozessergebnis. Ein erfolgreiches `int main` kann daher einen `ExitCode` ungleich null haben; eine fehlgeschlagene Ausführung liefert Diagnosen und einen Fehler-Exit-Code.
- Das Anhängen eines Debuggers erzwingt `VM` als effektives Ausführungs-Backend und macht den JIT-Cache ungültig. `SetExecutionBackend` bleibt die gespeicherte Vorab-Präferenz und überschreibt diese Debugger-Invariante nicht.
- Das Laden von Quellen zeichnet Präprozessor-Zeilenzuordnungen auf. Haltepunkte und Stackpositionen werden auf physische Quellpositionen zurückabgebildet, während bedingte Haltepunkte und Debug-Auswertungen die aktiven Defines und vordefinierten Makros verwenden.

## DAP-Transport- und Launch-Vertrag

`VeroScriptDapStdio::Run` nutzt DAP-`Content-Length`-Framing über vom Aufrufer bereitgestellte Eingabe- und Ausgabestreams. `FDapStdioRunOptions` liefert Standardwerte für Live-Bindings oder Binding-Kataloge, Skriptargumente, Standardbibliotheks-Wurzeln, Umgebung, Arbeitsverzeichnis und initiale Eingabe. Live-Bindings werden für die Dauer von `Run` ausgeliehen und haben Vorrang vor Katalogpfaden; Katalogdaten unterstützen Kompilierung und Analyse, während native Aufrufe die Live-Registry erfordern.

`Launch` und `Attach` im Programmmodus akzeptieren `program` oder Inline-`source`, `fileLabel`, `workspace`, `cwd` oder `workingDirectory`, `stopOnEntry`, `args`, `input`, `env` oder `environment`, `stdlibSearchPaths` oder `stdlibPath`, Import- und implizite Importpfade, Defines und vordefinierte Makros, Binding-Katalogpfade, Richtlinien für zirkuläre Importe und Projektzugriff, `backend` und `maxCallDepth`. `args` wird ohne den Skriptpfad an `main(string[] args)` übergeben. Der Adapter verwendet `input` als initiale Skript-Standardeingabe; die DAP-Protokolleingabe wird nicht an das Skript weitergeleitet. Umgebungsänderungen sind auf den Lauf beschränkt und werden danach wiederhergestellt.

Der Adapter lehnt fehlerhaftes JSON, nicht unterstützte Backends, ungültige Aufruftiefenwerte und zu große Sammlungen vor Ausführungsbeginn ab. Die Grenzen liegen bei 4096 Skriptargumenten, 2048 Import-, impliziten Import- oder Standardbibliothekspfaden sowie 1024 Umgebungseinträgen. `Initialize` liefert Protokollmetadaten und Fähigkeitsflags, während Protokollmethodennamen und maschinenlesbare Felder exakte Bezeichner bleiben. `jitCapability` bezeichnet den Core-JIT-Dienstvertrag (derzeit `backend-services`), nicht das ausgewählte Backend oder dessen Native-Code-Fähigkeiten; Ausführungs-Hosts beziehen diese über `IJitBackendFactory::GetDescription()`.

Ausführungs-Hosts können eine Backend-Factory direkt auswählen oder `SetJitBackendPath` mit einem expliziten UTF-8-Bibliotheks- oder Verzeichnispfad aufrufen. Der Core-Loader prüft die Modul-ABI-Kompatibilität und hält die Bibliothek am Leben, solange ihre Factories und Artefakte gehalten werden. Er sucht Backends nicht über `PATH` oder Umgebungsstandards. Tooling lädt kein JIT-Modul: DAP `backend` speichert nur eine Ausführungspräferenz, und die Debug-Ausführung verbleibt auf der VM. Beim Domain-Attach verantwortet der Host die Backend-Auswahl und muss die Debug-Brücke vor der Ausführung vorbereiten.

Für einen stoppbaren Endpunkt setzen Sie `FDapTcpRunOptions::Control` auf ein gemeinsames `FDapTcpRunControl` und rufen `RequestStop()` vom Host aus auf. Dies weckt Socket-Wartezustände und trennt eine Live-Domäne gemäß ihrer normalen Fortsetzungsrichtlinie. Führen Sie ein Join auf den `Run`-Thread aus, bevor Sie die Domäne freigeben oder das Modul entladen. Verwenden Sie nach einer Stopp-Anforderung ein frisches Control-Objekt.

`VeroScriptDapTcp::Run` bietet dasselbe Framing über IPv4 und akzeptiert Clients sequenziell. Seine Bind-Adresse ist standardmäßig `127.0.0.1`; eine leere Adresse oder `0.0.0.0` lauscht auf allen Schnittstellen. `Port == 0` wählt einen ephemeren Port und ruft `OnListening` mit dem gebundenen Port auf. `MaxSessions == 1` bedient einen Client, `0` ist unbegrenzt, und negative Werte verhalten sich wie eins. Ein sauberes nicht terminierendes Attach-Disconnect schließt nur den Client; eine Terminate-Anfrage beendet die Serverschleife. TCP bildet Host-Terminierung auf eine erfolgreiche Server-Rückkehr ab und behält andere Fehler als Rückgabewerte ungleich null bei.

## DAP-Locale- und Attach-Terminierungssemantik

DAP-Stdio behandelt `initialize.arguments.locale` als BCP-47-Präferenz. Ein nicht unterstütztes Tag lässt den über die Umgebung gewählten Katalog unverändert. Die Auswahl wird vor der `initialize`-Antwort angewendet und deckt daher lokalisierte Diagnosen der nachfolgenden Session ab.

`Launch` und `Attach` im Programmmodus akzeptieren dieselben Quellladeoptionen, einschließlich `program` oder `source`, `fileLabel`, Importpfaden, Defines, vordefinierten Makros, Quell-Overlays, impliziten Importpfaden, Richtlinie für zirkuläre Importe, projektweitem Zugriff, `backend` und `maxCallDepth`. `Attach` ist eine Protokoll-Anfrageform für eine Host-Session; es führt kein Anhängen an eine laufende VM während der Ausführung durch.

Nach einem erfolgreichen `Attach` setzt `disconnect` `terminateDebuggee` standardmäßig auf `false`, während eine mit `Launch` gestartete Session es standardmäßig auf `true` setzt. Hosts können einen expliziten `terminateDebuggee`-Wert senden. `false` gibt die aktuelle Debug-Session frei, ohne den angehängten Host zum Beenden aufzufordern; `true` fordert die Host-Terminierung an. Beim Domain-Attach werden `terminate` sowie ein Disconnect mit Terminierungsanforderung nur akzeptiert, wenn die Attach-Antwort `veroscriptCanTerminate: true` ankündigt; andernfalls schlägt die Anfrage fehl und die Debug-Verbindung bleibt aktiv. Ein akzeptierter Abbruch folgt der Richtlinie des Hosts. Diese Unterscheidung ist wichtig für TCP-Hosts, die gemäß ihrer `MaxSessions`-Richtlinie weiterhin Clients bedienen.

## Eine bestehende Session debuggen

`IVeroScriptLiveDebugDomain` wird vom Host bereitgestellt und am Leben gehalten. `Info()` liefert einen synchronisierten Snapshot. Anfragen vom Protokoll-Thread reihen VM-Arbeit an sicheren Ausführungspunkten (Safe Points) ein; eine Verbindung stellt genau einen aktiven Kontext (Thread 1) bereit, serialisieren Sie daher debuggte Aufrufe. `Connect()` darf keine Callbacks auslösen und keinen Code starten oder neu laden; ein fehlgeschlagenes `Connect` behält keinen Callback. `Activate()` schließt die Konfiguration ab. `SetBreakpoints` ersetzt eine Quelle atomar und liefert pro Anfrage ein Ergebnis in Reihenfolge mit den übergebenen IDs zurück; es sendet keine doppelten Ereignisse für diese Aktualisierung. `Disconnect()` entfernt Session-Haltepunkte, leert Callbacks und gibt einen angehaltenen Aufruf gemäß Host-Richtlinie frei. Abbruch bleibt eine separate Host-Operation.

Vor dem Trennen einer Live-Domäne wartet der Adapter darauf, dass abgesetzte Pause-/Cancel-Aufrufe zurückkehren. Neue Steuerungsaufrufe schlagen fehl, während sich die Verbindung schließt; alte Steuerungsaufrufe zielen niemals auf die nächste Verbindung, selbst wenn diese dasselbe Domänenobjekt wiederverwendet. Der Steuerungs-Dispatch darf nicht auf Disconnect oder auf Arbeit warten, die für den Thread eingereiht ist, der diese Aufrufe abarbeitet. Host-Disconnect und Callback-Draining laufen außerhalb des Adapter-Steuerungs-Mutex. Der Host serialisiert weiterhin Attach, Resume, Disconnect und den Zugriff auf den angehaltenen Zustand.

Alle Brücken-Callbacks sowie Inspektion, Auswertung, Änderung und Fortsetzung einer angehaltenen VM gehören zum steuernden Thread der Session. Ein Stopp-Callback muss Anfragen dort verarbeiten, solange die Ausführung pausiert ist. Nur `RequestPause()` und das gemeinsame `FExecutionControl::RequestCancel()` sind threadübergreifende Steuerungen. Ausgeliehene Programm-, Binding-, Quell-Overlay- und Einstiegsnamen-Ansichten laufen ab, wenn der Callback zurückkehrt. Kopieren Sie benötigte Metadaten; Quell-Overlays stellen die aktuelle Konfiguration dar, keinen eingefrorenen Quell-Snapshot. Veröffentlichen Sie Quell- und Binding-Revisionen getrennt.

Siehe [Eine bestehende Session debuggen](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/session-debugging.md#debug-disconnect-lifetime).

<a id="prepared-host-protocol"></a>

## Ein vom Host vorbereitetes Programm debuggen

Ein Endpunkt kann sich für einen eingeschränkten `FDapStdioRunOptions::Host.Mode` entscheiden. `LiveOnly` erlaubt explizites `attachMode: "domain"`. `PreparedLaunch` akzeptiert `launchMode: "prepared"`, und `PreparedProgramAttach` akzeptiert `attachMode: "program"`. Bei beiden vorbereiteten Anfragen prüft der Client die entsprechende `initialize`-Fähigkeit (`veroscriptSupportsPreparedLaunch` oder `veroscriptSupportsPreparedProgramAttach`) und liefert `ownerId` und `programId` des Hosts. Der Host pinnt die IDs in seinen Optionen und im `Info()`-Snapshot der Domäne. Sie identifizieren das ausgewählte Programm innerhalb des autorisierten Endpunkts. `PreparedLaunch` aktiviert den vorbereiteten Einstieg des Hosts. `PreparedProgramAttach` aktiviert das Debugging für das bereits ausgewählte Programm.

Die Brücke besitzt Programm, Einstieg und Argumente. Der eingeschränkte Endpunkt lehnt clientseitigen Quelltext, Pfade und Ausführungskonfiguration ab. `Disconnect` gibt standardmäßig den Debugger frei und hält Host-Endpunkt und Programm am Leben.

Hosts, die Session-Coroutines steuern, können `EDapEventKind::Coroutine` über den Ereignishandler der Live-Domäne senden. Halten Sie die opake Zeichenkette `id` für jede Coroutine stabil. Die Stdio- und TCP-Adapter leiten es als `veroscriptCoroutine` mit `threadId` und `state` (`started`, `resumed`, `yielded`, `waiting`, `cancelled`, `completed` oder `failed`) weiter. Liefert der Host einen Quellpfad und Koordinaten, wendet der Adapter den Zeilen- und Spaltenursprung des Clients auf die einsbasierten UTF-16-Koordinaten an.

Verwenden Sie den Ausführungs-Hook der Session, um Aktivierung und Fortsetzung zu beobachten, und nutzen Sie das Ergebnis der Coroutine-Operation des Hosts, um festzustellen, ob sie geparkt oder beendet wurde. `EndExecution()` schließt einen einzelnen Ausführungsabschnitt ab. Eine geparkte Coroutine hat keine DAP-Stopped-Frames, und ein abschließendes Coroutine-Ereignis lässt die Live-Domäne angehängt.

## Implementierungszuständigkeit

Siehe [C++-Einbettung und Session — Implementierungszuständigkeit](../../../../../Extensions/Language/Cpp/Resources/Docs/Developer/de-DE/session.md#session-debug-implementation).

## Speicherinspektion

Die Speicherinspektion wird über `FMemoryInspection` durch Debugger-Variablen transportiert. Eine zulässige Speicheradresse wird zur dezimalen Zeichenkette `memoryReference`; `veroMemory` liefert die dezimalen Zeichenketten `objectId`, `objectAddress`, `dataAddress` und `byteLength`, sofern vorhanden. Bewahren Sie `uint64`-Genauigkeit und Auslassung bei Nichtverfügbarkeit. Metadaten-Kindknoten sind schreibgeschützt und besitzen kein beschreibbares Ziel und keine erfundene Speicheradresse. `variablesReference` bleibt ein opakes DAP-Handle, unabhängig von der Objektidentität. Kündigen Sie keine beliebigen Speicher-Lese-/Schreibfähigkeiten an.

## Kompilierungsverarbeitung und Quellmetadaten

Native Hosts übergeben `FCompileProcessingOptions` über `CompileProcessing` in Abfrageoptionen, `FWorkspaceOptions`, `FLspStdioRunOptions`, `FDapStdioRunOptions` oder `FDapLaunchArgs`. Tooling installiert allgemeine Prozessoren vor dem Modulladen und teilt die Core-Vorbereitung mit `AnnotationProcessing`. Verwenden Sie dieselbe Konfiguration für Analyse, Vervollständigung, Navigation, Indexierung und Debug-Laden. Registries müssen eingefroren sein; jede Kompilierung erzeugt unabhängige Prozessorinstanzen. Native Prozessoren und Callbacks können nicht in LSP-/DAP-JSON-Konfiguration übergeben werden; stellen Sie sie beim Start des Dienstes bereit.

Der allgemeine Abhängigkeitsleser hat Vorrang vor dem älteren Annotationsleser. Caches prüfen tatsächlich von Prozessoren gelesene Abhängigkeiten erneut und verwenden Ergebnisse von nicht cachebaren Prozessoren nicht wieder. Rufen Sie nach Konfigurationsänderungen `SetOptions` auf. Core-eigene Ursprungsintervalle bilden `ActiveSource`-Bearbeitungen für Navigation, semantische Tokens, Diagnosen und Debugging auf ursprüngliche Modulkoordinaten zurück. Generierte Deklarationen behalten separate schreibgeschützte Quellidentitäten. Hover und Vervollständigung nutzen die Core-Deklarationsdokumentation und respektieren deren Kommentar-Aufbewahrungsrichtlinie. Reflexionstypen und -mitglieder für Quellmetadaten kündigen Signaturen an, die dem Core entsprechen.

## Skript-Kompilierungserweiterungen

`ScriptCompileExtensions` auf denselben Abfrage-, Workspace- und LSP-/DAP-Startoptionen trägt die Erweiterungswurzeln, Konfiguration und Ausführungsrichtlinie des Core. Quellseitiges `import compiler "extension.vs";` folgt den Präambelregeln des Core. Vervollständigung, Pfadnavigation und Dokumentlinks erkennen diese Direktive; die Navigation löst das Ziel auf, ohne dessen Prozessoren auszuführen.

Für die Bearbeitung des Implementierungsquellcodes einer Erweiterung übergeben Sie `GetScriptCompileServiceCatalog()` über `Bindings` der Abfrage oder exportieren diesen Katalog in eine LSP-`bindingCatalogPaths`-Datei. Dieser Katalog stellt `std::compiler`-Typen und -Signaturen mit reinen Compile-Platzhalter-Callbacks bereit. Er bietet keinen Ausführungsdienst für gewöhnlichen Laufzeitcode.

Semantische Snapshots prüfen Existenz und Inhalt von Ressourcen, die von Skript-Callbacks gelesen wurden, einschließlich ursprünglich fehlender Ressourcen. Overlay-Revisionen und Änderungen am Erweiterungscode machen Ergebnisse ebenfalls ungültig. Bei einem benutzerdefinierten Ressourcenleser werden skriptsemantische Ergebnisse frisch analysiert, da der kombinierte Code-/Ressourcenleser der abgeschlossenen Erweiterungsaufgabe nicht als wiederverwendbarer Callback behalten werden kann. Vollständige und Delta-Antworten vergleichen weiterhin den veröffentlichten Token-Stream. Hosts sollten bei Änderungen der Erweiterungskonfiguration `SetOptions` aufrufen.

## Protokollbearbeitungen und Quellkoordinaten

Bereichs- und On-Type-Formatierung bewahren Fragmente mehrzeiliger Kommentare und roher Zeichenketten. Formatieren Sie das vollständige Literal oder Dokument, um umgebenden Code anzupassen; das Formatieren eines Fragments darf dessen Inhalt niemals als ausführbaren Code neu interpretieren.

Der LSP überwacht konfigurierte Binding-Kataloge neben Skripten, wenn der Client dynamische Dateiüberwachung unterstützt. Ein Katalogereignis erzwingt ein Neuladen, selbst wenn Zeitstempel und Größe unverändert sind. Ohne Ereignis werden Änderungen an beiden Stempeln vor Abfragen erkannt. Ungültige oder nicht verfügbare Kataloge behalten den letzten erfolgreichen Snapshot bei und melden dessen Status. Konfigurationsänderungen ersetzen die registrierten Katalog-Watcher.

LSP- und DAP-Katalogpfade werden nach den Modulidentitätsregeln der Plattform normalisiert und dedupliziert; unter Windows identifizieren Groß-/Kleinschreibungs-Aliase dieselbe Datei. DAP validiert einen Ersatzkatalog und die Launch-Konfiguration, bevor die Bindings des geladenen Programms ersetzt werden. Eine während der Validierung abgelehnte Anfrage lässt das Programm und seine nativen Funktionsindizes unverändert.

Ein abgebrochenes oder mit Ausnahme beendetes Debug-Neuladen löscht vorherigen Bytecode, Bindings, Quell-Snapshots und Haltepunkte, bevor die Ausnahme weitergeleitet wird. Ein nachfolgendes erfolgreiches Laden kann die Debug-Session wiederverwenden. DAP wandelt diese Ladeausnahmen in fehlgeschlagene Anfrageantworten um und hält die Verbindung für ein weiteres Laden verfügbar.

DAP stellt Thread 1 bereit und lehnt Anfragen für andere Threads ab. `stackTrace` beachtet `startFrame` und `levels`, einschließlich null für alle verbleibenden Frames, während `totalFrames` den vollständigen Stack beschreibt. Paging bewahrt Frame-Identitäten im angehaltenen Zustand.

`FDebugStackFrame.Column` verwendet physische UTF-8-Byte-Spalten. `FDapStackFrame.Column` verwendet einsbasierte UTF-16-Spalten; der Stdio-Adapter wendet die null- oder einsbasierte Präferenz des Clients an. Geladene Debug-Sessions erfassen Spaltenkorrekturen vor dem Kürzen von Quellmetadaten, einschließlich importierter und generierter Quellen. Eine spätere Festplattenänderung verändert diese Koordinaten nicht. Live-Domänen müssen in ihren DAP-Stackframes UTF-16-Spalten zurückgeben.

## Aufgelöste Modulumgebungen

Analyse-, Abfrage-, Workspace- und Debug-Optionen akzeptieren `ModuleEnvironment`, dasselbe unveränderliche `FModuleEnvironment`, das bei der Core-Kompilierung verwendet wird. `FLspStdioRunOptions` und `FDapStdioRunOptions` stellen es einbettenden Hosts bereit. Veröffentlichen Sie eine vollständige Umgebung und halten Sie ihre Bindings kompatibel zu jedem expliziten Live-Katalog; widersprüchliche Kataloge erzeugen Diagnosen. Eine neue Workspace-Umgebung macht ihre Indizes ungültig. Von Prozessoren beobachtete Ressourcenabhängigkeiten werden auch ohne Dokumentbearbeitung erneut geprüft.

Der Core-Resolver liefert abgebildete Importe, Overlays, Quelleigentum, Abhängigkeitssichtbarkeit, Verarbeitungskonfiguration und Ressourcen. Importvervollständigung und Navigation nutzen diesen Resolver. Host-Kandidaten beachten Binding-Herkünfte und die durch sichtbare öffentliche Signaturen offengelegten nativen Typen. Der abschließende Vervollständigungs-Fallback zählt den Host-Katalog nicht auf, wenn das Parsing seinen Geltungsbereich nicht wiederherstellen kann. Standard-Abfragemetadaten stammen aus dem Core-Standardbibliothekskatalog einschließlich `std::i18n`; reine Getter-Native-Properties behalten ihre semantische Klassifikation als `property` und `readonly`.

Wird eine Umgebung übergeben, kündigt der LSP `capabilities.experimental.veroscriptModuleEnvironment` mit Kompilierungs-/Ausführungs-Fingerprints und `moduleSourceMethod: "veroscript/moduleSource"` an. Eine Anfrage mit `{ "uri": "veroscript-module:/..." }` liefert `uri`, `languageId`, `text`, `readOnly` und den Kompilierungs-Fingerprint des zugänglichen Snapshots oder `null` für ein nicht verfügbares oder nicht autorisiertes Modul. Quellantworten bleiben innerhalb des Protokoll-Frame-Budgets. Clients, die diese In-Memory-Module unterstützen, müssen einen Dokumentinhalts-Provider für das URI-Schema bereitstellen und die angekündigte Methode aufrufen; gewöhnliche Dateinavigation verwendet weiterhin Datei-URIs.

Legale Re-Export-Navigation macht zudem ihr zurückgegebenes transitives Ziel lesbar, ohne jedes transitive Modul offenzulegen. `veroscript-module:`-Dokumente sind schreibgeschützt; Rename liefert keine Bearbeitungen zurück, die sie ändern würden.

Debug-Sessions behalten die Umgebung zur Ausführung bei und validieren ihre externen Abhängigkeiten. `TryGetSource` und DAP `sourceReference` liefern eingefrorenen Inline-Hauptpuffer-, Speichermodul- oder generierten Quelltext. Ein Inline-Hauptpuffer wird selbst bei einem physischen Dateilabel erfasst, sodass eine fehlende oder veraltete Festplattendatei den kompilierten Text nicht ersetzt. Ein Quell-Overlay liefert die tatsächlich kompilierte Version, während unveränderter Modultext aus der unveränderlichen Umgebung ausgeliehen wird. Neuladen oder Leeren macht alte Quellreferenzen ungültig. Bestehende Live-Domänen-Hosts liefern Quellen weiterhin über ihren Domänen-Quell-Callback.

Quell-Overlays folgen der Last-Wins-Regel des Loaders für eine Pfadidentität. Editorpuffer überschreiben Umgebungs-Quell-Snapshots konsistent in Referenzen, Umbenennung, Dokumentation und Diagnose-Quellzuordnung; wiederholte Overlay-Pfade werden nicht als unterschiedliche Dokumente indexiert.

Mitgliedszugriffsprüfungen behalten qualifizierte Typidentitäten bei: Übereinstimmende Blattnamen in verschiedenen Namensräumen gewähren keinen `private`-, `protected`- oder `friend`-Zugriff. Eine kurze Schreibweise muss dieselbe eindeutige Deklaration bezeichnen, und eine globale Deklaration hat Vorrang vor gleichnamigen Deklarationen in Namensräumen. Explizite globale Empfängerschreibweisen wie `::Same` lösen ebenfalls auf diese globale Deklaration auf.

Importe organisieren entfernt nur vollständige doppelte globale Importdeklarationen innerhalb eines ununterbrochenen Blocks, bestätigt durch Modul-Präprozessierung mit der aktuellen Workspace-Konfiguration und den aktuellen Puffern. Zeilen, die durch Quell-, Host- oder importierte öffentliche Makros umgeschrieben wurden, sowie inaktive Zweige bleiben erhalten. Zeilen, die nicht bestätigt werden können — beispielsweise nach einer unaufgelösten Abhängigkeit —, bleiben erhalten. Direktiven, Kommentare, andere Deklarationen und Geltungsbereichsgrenzen beenden einen Block. Literal-Inhalte und zusätzliche Anweisungen bleiben erhalten; fortgesetzte physische Zeilen oder lexikalische Fehler veranlassen den Organizer, Bearbeitungen abzulehnen. Die Aktion löscht ausschließlich doppelte Zeilen und bewahrt die ursprünglichen Zeilenenden.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/workspace-and-debug.md) · [de-DE](workspace-and-debug.md) · [es-ES](../es-ES/workspace-and-debug.md) · [fr-FR](../fr-FR/workspace-and-debug.md) · [it-IT](../it-IT/workspace-and-debug.md) · [ja-JP](../ja-JP/workspace-and-debug.md) · [ko-KR](../ko-KR/workspace-and-debug.md) · [pt-BR](../pt-BR/workspace-and-debug.md) · [ru-RU](../ru-RU/workspace-and-debug.md) · [zh-CN](../zh-CN/workspace-and-debug.md) · [zh-TW](../zh-TW/workspace-and-debug.md)
