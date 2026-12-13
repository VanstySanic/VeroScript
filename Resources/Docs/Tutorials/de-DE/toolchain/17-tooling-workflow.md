# Tooling-Workflow: Editor und Debugger verbinden

Dieses Tutorial verbindet ein Projekt mit dem VeroScript-Sprachserver und dem Debug-Adapter. Sie prüfen zuerst die CLI, geben dann dem Sprachserver dieselben Projekteinstellungen, testen Editor-Funktionen und starten schließlich eine DAP-Sitzung.

## Schritt 1: Eine funktionierende CLI-Basis herstellen

Verwenden Sie CLI und VM aus einem Runtime-Release sowie den passenden Sprachserver und einen Client, der LSP und DAP unterstützt. Speichern Sie die beiden folgenden Dateien im selben beschreibbaren Übungsverzeichnis. Führen Sie die Terminalbefehle in diesem Verzeichnis aus und öffnen Sie es als Editor-Arbeitsbereich.

### hello.vs

```VeroScript
import "lesson-utils.vs";

namespace Lesson
{
	int twice(int value)
	{
		return value * 2;
	}
}

int main(string[] args)
{
	std::chrono::now();
	int value = Lesson::twice(lessonSeed());
	print("value={}, argc={}", value, len(args));
	return 0;
}
```

### lesson-utils.vs

```VeroScript
export int lessonSeed()
{
	return 21;
}
```

```powershell
veroscript --version
veroscript --check hello.vs
veroscript --vm-backend=vs-bytecode --backend=vm hello.vs red blue
```

Die Prüfung gelingt, ohne das Skript auszuführen. Der Lauf gibt `value=42, argc=2` aus und endet mit Exit-Code Null.

Schlägt die Prüfung fehl, korrigieren Sie Projekt oder Installation, bevor Sie den Editor konfigurieren. Der Sprachserver verwendet dieselbe compilerseitige Analyse; ein abweichendes Ergebnis deutet meist auf unterschiedliche Pfade, Makros oder Kataloge hin.

## Schritt 2: Den Sprachserver starten

Konfigurieren Sie den Editor so, dass er das versionsgleiche `veroscript-lsp` über Standardeingabe und -ausgabe startet. Der Editor sendet `initialize`, wartet auf die Antwort und sendet dann `initialized`. Verwenden Sie das Projektstammverzeichnis als Arbeitsbereichs-Stammverzeichnis.

Fügen Sie die folgenden Felder zu den `params` der `initialize`-Anfrage neben den Arbeitsbereichs- und Client-Fähigkeiten hinzu. Starten Sie den Server im Übungsverzeichnis, sodass `.` dieses Verzeichnis benennt. Startet der Editor ihn anderswo, verwenden Sie den absoluten Verzeichnispfad, etwa `C:/work/project` unter Windows. Setzen Sie in einem anderen Projekt `stdlibPath` nur dann, wenn der Server auf ein separates Standardbibliotheksverzeichnis verweisen soll.

```json
{
	"locale": "de-DE",
	"initializationOptions": {
		"veroscript": {
			"importPaths": [
				"."
			]
		}
	}
}
```

Unterstützt der Client dynamische Registrierung überwachter Dateien, fordert der Server nach `initialized` Überwachungen für `**/*.vs` und `**/*.vslib` an. Konfigurieren Sie diese Muster andernfalls im Client oder senden Sie `workspace/didChangeWatchedFiles`-Benachrichtigungen explizit.

Öffnen Sie ein `.vs`-Dokument und lassen Sie den Editor `didOpen` senden. Der Server hält den geöffneten Puffer im Speicher, sodass importierte Dateien bereits vor dem Speichern analysiert werden können. Verwenden Sie inkrementelle `didChange`-Benachrichtigungen; veraltete Dokumentversionen werden ignoriert.

## Schritt 3: Editor-Unterstützung ausprobieren

Öffnen Sie die in Schritt 1 gespeicherte Datei `hello.vs`.

1. Führen Sie vorübergehend einen Syntax- oder Typfehler ein, bestätigen Sie, dass Diagnosen veröffentlicht werden, und machen Sie den Fehler rückgängig.
2. Ersetzen Sie `std::chrono::now();` durch `std`, setzen Sie den Cursor dahinter, rufen Sie die Vervollständigung auf und übernehmen Sie den Namensraum; es wird `std::` eingefügt. Tippen Sie `ch` und übernehmen Sie `chrono`; es wird `chrono::` eingefügt, sodass Sie die Member prüfen können. Vervollständigen Sie die Zeile wieder zu `std::chrono::now();`, damit das Beispiel gültig bleibt. Die Namensraum-Vervollständigung fügt `::` nur hinzu, wenn hinter dem Ersetzungsbereich nicht bereits `::` folgt.
3. Ersetzen Sie `Lesson::twice(lessonSeed())` vorübergehend durch `Lesson::tw` und fordern Sie eine Vervollständigung an. Wenn der Client `textDocument.completion.completionItem.snippetSupport` meldet, prüfen Sie den Parameter-Platzhalter für `twice`. Stellen Sie den ursprünglichen Aufruf wieder her, bevor Sie fortfahren.
4. Bewegen Sie den Mauszeiger über ein Namensraumsegment, eine Funktion oder einen Typ und prüfen Sie die aufgelösten Details im Hover.
5. Springen Sie vom Aufruf von `lessonSeed` in `hello.vs` zur Definition und prüfen Sie, dass `lesson-utils.vs` geöffnet wird. Finden Sie `Lesson` und `main` in den Dokumentsymbolen, suchen Sie dann mit `workspace/symbol` nach `Lesson::twice` und lösen Sie ein Ergebnis mit `workspaceSymbol/resolve` auf.
6. Lösen Sie einen Vervollständigungseintrag auf, um seine Markdown-Dokumentation einzusehen, sofern verfügbar. Öffnen Sie den Link in der Zeile `import "lesson-utils.vs";`.
7. Fordern Sie semantische Tokens an und anschließend ein Semantik-Token-Delta mit der vorherigen Ergebnis-ID.
8. Bereiten Sie ein Umbenennen für `Lesson` vor, benennen Sie es in `Practice` um und prüfen Sie, dass Deklaration und qualifizierter Aufruf gemeinsam geändert werden.
9. Formatieren Sie das Dokument, formatieren Sie dann einen ausgewählten Bereich und prüfen Sie, dass die Bearbeitung dessen vollständige Zeilen abdeckt. Testen Sie `source.formatDocument`. Um `source.organizeImports` zu testen, duplizieren Sie die Importzeile einmal und prüfen Sie, dass die Aktion das Duplikat entfernt. Speichern Sie beide Dateien, bevor Sie erneut `veroscript --check hello.vs` ausführen.

Generische und aufrufbare Vervollständigungen können gegebenenfalls LSP-Snippets verwenden. Der Server sendet Snippets nur, wenn der Client `textDocument.completion.completionItem.snippetSupport` meldet; andere Einfügungen verwenden reinen Text. Namensräume der Standardbibliothek sind nützliche Vervollständigungs- und Navigationsziele, lassen sich aber nicht umbenennen. Code-Aktionen umfassen vollständige Formatierung und konservative Entfernung exakter doppelter Importe; keine der beiden Aktionen schreibt unbeteiligten Quellcode um.

## Schritt 4: Host-Metadaten hinzufügen, wenn das Projekt Bindungen verwendet

Folgen Sie diesem Schritt, wenn Sie an einem Projekt mit Host-Bindungen arbeiten. Die beiden Übungsdateien können direkt mit Schritt 5 fortfahren.

Exportieren oder beschaffen Sie die vom Host verwendeten Bindungskataloge und fügen Sie sie in derselben Reihenfolge wie im Projekt zu `initializationOptions.veroscript.bindingCatalogPaths` hinzu. Der Server führt die Kataloge zusammen und stellt deren Funktionen, Typen, Member, Annotationen, generische Templates und Dokumentation für Vervollständigung, Hover, Symbole und Analyse bereit.

Bearbeiten Sie einen Katalog bei laufendem Server. Bei der nächsten Anfrage wird er neu geladen und geöffnete Dokumente werden neu analysiert. Denken Sie daran, dass ein Katalog nur die Host-Schnittstelle beschreibt; der Host muss die Laufzeitimplementierung weiterhin registrieren.

## Schritt 5: Diagnosesprache wechseln

Setzen Sie das gewünschte BCP-47-Tag vor dem Öffnen von Dokumenten in `initialize.locale`:

```json
{
	"locale": "de-DE"
}
```

Starten Sie den Sprachserver mit der neuen `locale` neu. Führen Sie denselben temporären Fehler aus Schritt 3 ein und vergleichen Sie Diagnosecode und übersetzte Nachricht. Der Code bleibt gleich, und fehlende Übersetzungen fallen auf `en-US` zurück. Beheben Sie den Fehler und speichern Sie die Datei vor dem Debugging.

## Schritt 6: Den Debugger starten

Wählen Sie im DAP-Client einen Transport. Verwenden Sie Standardeingabe und -ausgabe, wenn der Client den Adapter mit diesem Befehl aus dem Übungsverzeichnis startet:

```powershell
veroscript --debug hello.vs
```

Für einen separat gestarteten Client starten Sie den TCP-Adapter im Übungsverzeichnis und verbinden den Client anschließend mit `127.0.0.1:4711`:

```powershell
veroscript --debug --dap-port=4711 hello.vs
```

Um Skriptargumente beim Standardeingabe/-ausgabe-Transport vorzugeben, verwenden Sie anstelle des ersten Befehls folgenden Befehl:

```powershell
veroscript --debug hello.vs red blue
```

Starten Sie im Client `hello.vs` mit dem Übungsverzeichnis als `cwd`. Setzen Sie einen Haltepunkt auf die `print`-Zeile und verwenden Sie `["red", "blue"]` als Start-`args`, oder lassen Sie `args` weg, wenn Sie sie bereits per CLI vorgegeben haben. Wenn die Ausführung am Haltepunkt anhält, setzen Sie fort und erwarten `value=42, argc=2` in der Debug-Ausgabe. Anfragesequenz und Optionen sind in der [Debugging-Referenz](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md) beschrieben.

Verwenden Sie für eine DAP-`launch`- oder `attach`-Anfrage `program` oder Inline-`source` und übergeben Sie `args` für `main(string[] args)`. Verwenden Sie `input` für die Standardeingabe des Skripts, `env` für Umgebungsüberschreibungen, `cwd` für das Arbeitsverzeichnis und `stdlibSearchPaths` für Standardbibliotheks-Stammverzeichnisse. Die Skripteingabe ist vom DAP-Protokollstrom getrennt. Relative Pfade verwenden `cwd` oder `workspace`, wenn kein Arbeitsverzeichnis angegeben ist.

Debugging, beibehaltene Initialisierungsbereiche und begrenzte Bereinigung nutzen den VM-Pfad, damit Haltepunkte, schrittweises Ausführen und Variablen stabil bleiben. Messen Sie Leistung mit einem normalen Lauf ohne Debugging.

Die DAP-`initialize`-Argumente akzeptieren ein BCP-47-`locale` für Diagnose- und Fehlermeldungen. Clients sollten anhand der DAP-Erfolgs- und Fehlerfelder verzweigen, nicht anhand übersetzter Nachrichtentexte.

Quellzeilen-Haltepunkte verwenden `setBreakpoints`. Ausnahme- und Funktionshaltepunkte werden nicht unterstützt; entsprechende Anfragen schlagen explizit fehl, sodass ein Client diese Haltepunktklassen nicht als aktiv anzeigen sollte.

Nach `configurationDone` bestätigt ein Protokoll-Host die Anfrage und führt die VM auf einem Ausführungs-Worker aus. Verwenden Sie `pause`, um ein kooperatives Anhalten einer laufenden VM anzufordern; das resultierende `stopped`-Ereignis hat den Grund `pause`. Verwenden Sie `continue`, `next`, `stepIn` oder `stepOut` zum Fortsetzen und `terminate` für einen Abbruch. Das Protokoll bleibt während der VM-Ausführung reaktionsfähig. `disconnect` beendet standardmäßig ein gestartetes Debugziel, aber kein angehängtes; in einem TCP-Host mit mehreren Sitzungen hält `terminateDebuggee=false` den Listener verfügbar.

Während der Ausführung erzeugen `std::console::write` und `std::console::error` Ausgaben ohne Zeilenumbruch. Rufen Sie `std::console::flush()` auf, um ein Fortschrittsfragment sofort sichtbar zu machen. Der Adapter leitet Standard- und Fehlerausgabe vor dem Prozessende als getrennte DAP-Ausgabeereignisse weiter.

Beenden Sie eine LSP-Sitzung mit `shutdown` gefolgt von `exit`; beenden Sie die DAP-Sitzung über den Client, damit der Adapter den Debug-Prozess freigeben kann.

## Übungen

1. Fügen Sie einen Importpfad hinzu und stellen Sie sicher, dass ein Modul in CLI und LSP identisch aufgelöst wird.
2. Senden Sie eine ältere `didChange`-Version nach einer neueren und bestätigen Sie, dass der neuere Puffer aktiv bleibt.
3. Fügen Sie einen Bindungskatalog hinzu und prüfen Sie, dass eine dokumentierte Host-Funktion in Vervollständigung und Hover erscheint.
4. Ändern Sie `initialize.locale` auf eine andere paketierte Sprache und bestätigen Sie, dass Diagnosecodes und Skriptergebnisse unverändert bleiben.
5. Senden Sie `workspace/didChangeWatchedFiles` nach dem Ändern eines auf Datenträger importierten Moduls und bestätigen Sie, dass die Diagnosen offener Dokumente aktualisiert werden.

Für den Protokollvertrag lesen Sie die [Sprachserver-Referenz](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/lsp.md).
Für die öffentliche Abfrageschicht lesen Sie die [Tooling-Modulreferenz](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/index.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/17-tooling-workflow.md) · [de-DE](17-tooling-workflow.md) · [es-ES](../../es-ES/toolchain/17-tooling-workflow.md) · [fr-FR](../../fr-FR/toolchain/17-tooling-workflow.md) · [it-IT](../../it-IT/toolchain/17-tooling-workflow.md) · [ja-JP](../../ja-JP/toolchain/17-tooling-workflow.md) · [ko-KR](../../ko-KR/toolchain/17-tooling-workflow.md) · [pt-BR](../../pt-BR/toolchain/17-tooling-workflow.md) · [ru-RU](../../ru-RU/toolchain/17-tooling-workflow.md) · [zh-CN](../../zh-CN/toolchain/17-tooling-workflow.md) · [zh-TW](../../zh-TW/toolchain/17-tooling-workflow.md)
