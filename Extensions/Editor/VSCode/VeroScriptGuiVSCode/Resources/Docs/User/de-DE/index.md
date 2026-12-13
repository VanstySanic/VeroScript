# VeroScript GUI in VS Code

Installieren Sie sowohl **VeroScript** als auch **VeroScript GUI**, zuerst die Basiserweiterung. Passende lokale Builds müssen Basis-Tools-API 1 bereitstellen. Diese Begleiterweiterung verantwortet `.vswml` und `.vswcss`; `.vs`, LSP, DAP, Runtime-Auswahl und Compiler-Einstellungen verbleiben bei VeroScript. Sie folgt dem VS-Code-Farbschema.

GUI-Aufgaben verwenden die von der passenden Basiserweiterung validierte Runtime. Kann die Runtime nicht verwendet werden, wählen Sie über **Select Runtime** in der Fehlermeldung eine passende Installation aus.

Installieren und aktivieren Sie für `.vs`-Dateien, die GUI-APIs nutzen, ein passendes Paket `vs-gui` im Projekt. Der Runtime-Sprachserver der Basiserweiterung erkennt es im Workspace. Für eine separat ausgewählte Sprachanalyseumgebung verwenden Sie `veroscript.lsp.environmentPath` in der Basiserweiterung.

Wenn bereits ein kompatibler projektbewusster Runtime-Sprachserver aktiv ist, werden geöffnete `.vswml`-Puffer für die Analyse importierender `.vs`-Dateien geteilt. VeroScript GUI bietet weiterhin Markup-Bearbeitung und strukturelle Hinweise. Native GUI-Fehler erscheinen an ihren Markup-Positionen. Passende lokale strukturelle Hinweise werden ausgeblendet, solange die native Diagnose vorliegt.

Die Bearbeitung bietet Widget-, Eigenschafts-, `bind:`- und `on:`-Hinweise, Enum-Werte, Ressourcenpfade, Hover, Gliederung, Faltung, Tag-Hervorhebungen sowie sechs- und achtstellige Farbbearbeitung. Originalnamen und Mark-Aliase beachten Groß-/Kleinschreibung. `bind:`/`on:` erfordern kein `xmlns`. VSWCSS ist die native Teilmenge, kein allgemeines Browser-CSS. Strukturelle Meldungen sind informativ; über die Korrektheit entscheidet der native Compiler. Inline-Skript wird farblich hervorgehoben, ohne separaten GUI-LSP oder semantische Analyse eingebetteter Ausdrücke.

Integrierte Hinweise decken alle 53 integrierten GUI-Steuerelemente ab – einschließlich `ListView`/`ListItem`, `TreeView`/`TreeItem`, `TableView`/`TableColumn`/`TableRow`/`TableGroupHeader`, `ComboBox`, `TabView`/`TabItem`, `Menu`/`MenuItem`, `Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` und `DockWorkspace` – samt geerbter Eigenschaften und Ereignisse. `SelectionColor` / `selection-color` unterstützt Markup-Farbbearbeitung; `Popup Placement` bietet `below`, `right` und `center`. Die Ausführung erfordert passende neu gebaute GUI-Provider und Skriptbibliotheken; halten Sie native Provider und Konsumenten aus passenden Builds zusammen. [GUI-Framework](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/de-DE/Reference/Framework.md).

Verwenden Sie **VeroScript GUI: Check GUI**, **Compile GUI Application**, **Preview GUI**, **Select GUI Entry** und **Show GUI Output**. Die Vorschau startet die native Anwendung, keine WebView; die passende Runtime unterstützt `gui-preview --inspect` für schreibgeschützte Inspektor-Schnappschüsse sowie Hot-Reload externer `.vswcss`-Dateien ohne Skript-Neukompilierung. Konfigurieren Sie eine passende GUI-/Skript-fähige Runtime über `veroscript.runtimePath` und installieren Sie die von Ihrer Anwendung benötigten nativen Provider. Das Bearbeiten selbst startet keinen nativen Prozess.

Explizite GUI-Befehle können bei einem Kaltlauf das gesamte Framework kompilieren und über eine Minute dauern. Die Aufgabe läuft asynchron; nutzen Sie die Aufgabensteuerung von VS Code, um sie bei Bedarf anzuhalten.

## Workspace-Einstellungen

`veroscriptGui.entry` wählt `.vs`/`.vswml` oder eine kompilierte `.vsapp` für Prüfung/Vorschau. Ein leerer Wert nutzt die ausgewählte Datei; eine Style-Datei nutzt ihre gleichnamige `.vswml`-Nachbardatei. Verwenden Sie für gemeinsam genutzte Styles einen expliziten Einstieg. `assets` bettet Dateien bei der Kompilierung ein, `packageName` benennt das Ergebnis, und `schemaFiles` liefert zusätzliche Editorhinweise. Diese Arrays ersetzen ihre Standardwerte.

`backends` akzeptiert `platform`, `graphics`, `gui`, `image`, `font` und `text-layout`. Weggelassene oder leere Erweiterungswerte erben die native Umgebung; eine explizite Backend-ID wählt dieses Backend, `auto` fordert native Kandidatenauswahl an, und `none` deaktiviert den Dienst. Das Deaktivieren eines erforderlichen Vorschaudienstes meldet einen nativen Fehler. `environmentPath` lädt explizit eine CLI-Paketumgebung mit `--path` nach den Backend-Auswahlen. Es konfiguriert weder den Basis-LSP noch den Debugger. Laufargumente, Umgebung, Arbeitsverzeichnis und Compiler-Flags erben die Basiseinstellungen. Prüfen/Kompilieren nutzen VM ohne JIT-Modul; die Vorschau erbt das Lauf-Backend. `previewFrames` ist `0` für kein angegebenes Limit oder eine positive sichere Ganzzahl ausschließlich für `.vswml`. `.vs` verwaltet seine eigene Schleife.

Die standardmäßige native `Context`-Factory fällt nur dann auf `rmlui` zurück, wenn Konstruktorargument, Aufruf sowie Anwendungs-/Umgebungsstandards keine Auswahl angeben; explizites `auto` und `none` bleiben erhalten. Eine leere Erweiterungseinstellung lässt die Überschreibung weg, während ein explizit leerer Backend-Wert in der nativen Umgebung den Dienst deaktiviert. VM-/JIT-Ausführungsoptionen verbleiben bei der Basiserweiterung und sind keine GUI-Dienstrollen.

Pfade und Prozesse gehören zum Workspace-Extension-Host, einschließlich Remote-Sessions. Relative GUI-Einstellungen und -Aufgaben werden gegen den besitzenden Workspace-Ordner oder ohne Ordner gegen das Verzeichnis der ausgewählten Datei aufgelöst. Unterstützte Variablen: `${workspaceFolder}`, `${file}`, `${fileDirname}`, `${env:NAME}`. Dateivariablen erfordern eine Quelldatei; Workspace-Variablen erfordern einen Ordner. Native Dokumentressourcen werden stattdessen neben ihrer deklarierenden Datei aufgelöst. Opake Ressourcen-IDs bleiben opak.

## Aufgaben und Metadaten

Aufgaben verwenden `type: "veroscript-gui"`, `action: "check" | "compile" | "preview"` und `input`. `compile` benötigt zusätzlich `output` mit der Endung `.vsapp`. Optionale Felder sind `assets`, `name`, `frames`, `args`, `backends`, `environmentPath`; Arrays ersetzen geerbte Werte. `args` gilt für die Vorschau. Befehle fragen vorab nach dem Speichern geänderter beteiligter Quellen; konfigurierte Aufgaben folgen der Aufgaben-Speicherrichtlinie von VS Code. Speichern Sie Abhängigkeiten außerhalb konfigurierter Quellbereiche separat. Native Fehler verlinken Datei/Zeile; UTF-8-Byte-Spalten werden nicht als UTF-16-Positionen angezeigt.

Benutzerdefinierte `*.veroscript-gui.json`-Dateien erhalten JSON-Schema-Validierung. Fügen Sie ihre Pfade zu `schemaFiles` hinzu. Verwenden Sie `schemaVersion: 1`, `types` mit `name`, optional `mark`, `bases`, `properties`, `events`; Member benötigen `name` und `type`, mit optionalem `mark`, `bindable`, `style`, `values`, `description`. Diese Metadaten können keine Laufzeitbindungen oder Prozessoren registrieren. Mehrdeutige Tag-Aliase werden unterdrückt.

```json
{
	"schemaVersion": 1,
	"types": [
		{
			"name": "Demo::Card",
			"mark": "card",
			"bases": ["VS::Gui::Widget"],
			"properties": [
				{ "name": "Title", "mark": "title", "type": "string", "bindable": true }
			]
		}
	]
}
```

Konfigurieren Sie für GUI-bewusste `.vs`-Vervollständigung und -Debugging einen kompatiblen Host und Bindungskatalog über die Basiserweiterung. Es gibt keinen automatischen GUI-Prozessorstart, keinen GUI-Debugger und keinen visuellen Designer. Dateien über 2 Mi UTF-16-Codeeinheiten stoppen die lokale Strukturanalyse.

Die Vervollständigung funktioniert in unvollständigen Köpfen und CSS-Deklarationen am Dateiende (EOF), bewahrt Leerraum vor `=`/`:` und ersetzt numerische Maßangaben, ohne doppelte Ziffern anzuhängen. Geschlossene Köpfe bieten keine Attribute an, und Klassen-/ID-Selektornamen bieten keine Widget-Typen an. CSS-URL-Links folgen nativen Groß-/Kleinschreibungs- und Maskierungsregeln. XML-Kommentare innerhalb von Skript-/Style-Rümpfen behalten ihren strukturellen Geltungsbereich.

GUI-Kompilierung erfordert native Application-Unterstützung und erzeugt den standardmäßigen `.vsapp`-Anwendungscontainer. Dasselbe Artefakt funktioniert mit GUI-Prüfung/-Vorschau sowie regulärem CLI-Inspect/Check/Run, wenn der Host GUI-Unterstützung und die erforderlichen Provider bereitstellt. Kompilieren Sie frühere rohe GUI-`.vsapp`-Artefakte neu. Backend-Auswahlen bleiben explizit; die Erweiterung wählt RmlUi nicht automatisch aus.

Reguläres CLI-`--check` kann die generierte `.vsapp` als eigenständigen Container validieren oder mit `--path` eine passende Paketumgebung auswählen. GUI-Check nutzt `environmentPath` zur Auswahl dieser Umgebung. Verwenden Sie die korrigierte Runtime und eine passende installierte Umgebung; erstellen Sie nach einem Core-/ABI-Update Umgebungen neu, die auf einen früheren Build zielten.

Verwenden Sie eine vollständige passende Runtime mit ihrem mitgelieferten `Vm/`-Modul und aktivieren Sie `vs-gui` sowie alle erforderlichen kompatiblen Backend-Pakete im Projekt. GUI-Prüfung und -Kompilierung können skriptbasierte Kompilierungsprozessoren ausführen und benötigen die Runtime-VM sowie die ausgewählten GUI-Provider. Die Provider-Auswahl bleibt explizit; der Editor-Metadaten-Schnappschuss beschreibt bearbeitbare Deklarationen statt Laufzeit-Benachrichtigungsimplementierungen.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
