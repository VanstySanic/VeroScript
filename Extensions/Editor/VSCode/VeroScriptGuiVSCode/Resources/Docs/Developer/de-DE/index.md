# Entwicklung von VeroScript GUI für VS Code

## Architektur

Die native GUI-Abnahme muss eine zusammenpassende Kohorte aus Core, Tooling, VM und Providern verwenden; identische Produktversionen belegen keine ABI-Kompatibilität. Halten Sie die Validierung von Editor-Metadaten getrennt von tatsächlicher Prüfung, Anwendungscontainer-Kompilierung und begrenzter Vorschauausführung.

Die Artefakt-Regression prüft die generierte `.vsapp` mittels providerbewusstem `gui-check`, eigenständigem regulärem `--check` sowie regulärem `--check` mit der gewählten Quellprojektumgebung und den Kompilierungsargumenten. Dies umfasst einen expliziten Standardbibliothekspfad zusammen mit `--path` zur Abdeckung der nativen Deduplizierung von Standardbibliotheks-Stammverzeichnissen. Die Gesamttestfrist deckt die nativen Aufgaben und Archivvalidierungsbefehle ab; jeder Befehl behält seine eigene begrenzte Frist. Erstellen Sie installierte Testumgebungen neu, sobald sich die native Core-/ABI-Kohorte ändert.

Belassen Sie Runtime/LSP/DAP in der Basiserweiterung. GUI-Code nutzt `Public/api.d.ts` API 1 über Abhängigkeitsaktivierung und löst eine bereichsbezogene Toolchain erst bei expliziter Ausführung auf. Die Quell-URI löst Basis-Laufvariablen auf, während der besitzende Ordner der Aufgabe die Konfiguration bestimmt. Bearbeitung und automatische Aufgabenaufzählung lösen weder native Werkzeuge auf noch starten sie sie; die Auflösung konfigurierter Aufgaben darf die CLI-Version abfragen. Native GUI-Produktionsquellen bleiben unabhängig.

Markup-/Style-Modelle werden nach Dokumentversion zwischengespeichert. Das Parsen ist begrenzt; asynchrone Metadaten-/Pfadergebnisse werden nach Bearbeitungen oder Abbruch verworfen. Benutzerdefinierte Schema-Caches und -Watcher sind an die aufgelöste Konfiguration gebunden. Original-/Mark-Tags bleiben Groß-/Kleinschreibung-sensitiv, mehrdeutige Aliase werden ausgelassen und geerbte Metadaten werden pro Index einmal durchlaufen. Machen Sie Compiler-Hinweise nicht zur semantischen Autorität.

## Build und Abnahme

Verwenden Sie Node.js 22.18+ und Desktop-VS-Code 1.106+. Führen Sie jeden Block aus dem jeweils genannten Modul aus. Installieren Sie die Abhängigkeiten beider Module: Gemeinsame öffentliche Deklarationen verweisen auf die Basis-VS-Code-SDK-Typen. Die Integrationsentwicklung startet beide Erweiterungen; paketierte Tests installieren beide lokalen VSIX-Dateien in einem isolierten Profil. Die Test-CLI darf die unveröffentlichte Abhängigkeit nicht aus dem Marketplace abrufen.

```sh
# VeroScriptVSCode
npm ci
npm run typecheck
npm run package
# VeroScriptGuiVSCode
npm ci
npm run typecheck
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
node Resources/Tools/test.mjs --packaged --skip-build
```

Führen Sie Desktop-Extension-Host-Suiten einzeln nacheinander aus. Gleichzeitige VS-Code-Testfenster können um den Editorfokus konkurrieren, den Vervollständigungsübernahme, Rückgängigmachen und Enter-Fälle benötigen.

Die native GUI-Aufgabenabnahme gewährt 600 Sekunden pro Prüf-, Kompilierungs- oder Vorschauaufgabe und passt ausschließlich die Gesamtfrist dieses Tests an seine Aufgabensequenz an. Wartezeiten für Editor-Provider behalten ihre kürzeren Fristen. Explizite GUI-Befehle können das gesamte Framework kalt kompilieren, sodass eine erfolgreiche Aufgabe über eine Minute dauern kann. Produktionsaufgaben bleiben asynchron und lassen sich über VS Code stoppen; ein Exit-Code ungleich Null, fehlende Ausgabe oder ein überschrittenes Testbudget lassen die Abnahme weiterhin fehlschlagen.

Unit-Tests decken strukturelle Wiederherstellung, UTF-16-Offsets, CSS-Grenzen, native Metadaten, Mehrdeutigkeit/Zyklen, CLI-Reihenfolge und TextMate-Scopes ab. Extension-Host-Tests decken Abhängigkeitsaktivierung, Sprachen, Vervollständigungen, Hover, Links, Hervorhebungen, Diagnosen und ruhende native Dienste ab. Setzen Sie `VEROSCRIPT_TEST_RUNTIME` auf die passende GUI-fähige Runtime und anschließend `VEROSCRIPT_GUI_TEST_NATIVE=1`, um echte Prüf-/Kompilierungsabnahme zu erzwingen; fügen Sie `VEROSCRIPT_GUI_TEST_PREVIEW=1` nur in einer Desktop-Umgebung mit kompatiblen nativen Providern hinzu, um eine Zwei-Frame-Markup-Vorschau zu erzwingen. Verifizieren Sie Windows, Linux und macOS getrennt, einschließlich Pfaden mit Leerzeichen/Nicht-ASCII-Zeichen, ordnerlosen und Multi-Root-Workspaces, Remote-Extension-Hosts sowie einem echten Vorschaufenster. Übersprungene optionale Tests stellen keine native Abnahme dar.

`VEROSCRIPT_TEST_DIRECTORY` wählt optional ein absolutes übergeordnetes Verzeichnis für isolierte Test-Workspaces und Profile aus, wie in der Basiserweiterung. Legen Sie es für die native Paketumgebungs-Abnahme innerhalb des durch `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` ausgewählten Projekts ab, damit generierte GUI-Quellen zu dieser Umgebung gehören. Ein unabhängiger temporärer Workspace kann durch native Quelleigentumsprüfungen abgelehnt werden; weiten Sie den Compiler-Zugriff nicht aus, um diese Fixture-Abweichung zu umgehen.

Zeichnen Sie für jeden nativen Abnahmelauf den getesteten Runtime-Quell-/Release-Schnappschuss auf; alte Berichte sind kein Nachweis für neuen nativen Code. Zeitüberschreitungen der nativen CLI lassen die Abnahme fehlschlagen. Starten Sie bei Bearbeitungen keine automatische Vorschau.

## Editor-Metadaten

Speichern Sie Folgendes als `demo.veroscript-gui.json` und führen Sie es in `veroscriptGui.schemaFiles` auf. Es liefert ausschließlich Editorhinweise. Host und Compiler müssen den tatsächlichen Typ und die Prozessoren unabhängig registrieren. Spätere Schemata ersetzen Typen mit demselben kanonischen Namen; sie müssen die vollständigen eigenen Metadaten dieses Typs angeben. Basistypen sind kanonische Namen. `routedEvents` fügt optional gemeinsame Ereignishinweise hinzu.

```json
{
	"schemaVersion": 1,
	"types": [{
		"name": "Demo::Card",
		"mark": "card",
		"bases": ["VS::Gui::Widget"],
		"properties": [{ "name": "Title", "mark": "title", "type": "string", "bindable": true }],
		"events": [{ "name": "Selected", "mark": "selected", "type": "std::multicast_delegate<void()>" }]
	}]
}
```

Gebündelte Metadaten folgen lokalen exportierten Importen ab dem nativen Einstieg `VeroScriptGui.vs`; alle Eingaben sind in `builtin.json` aufgeführt. Annotierte Widgets ohne `Mark`-Alias bleiben erhalten, damit die Vererbung zusammengesetzter Steuerelemente vollständig bleibt. `npm run schema:update` aktualisiert den Schnappschuss; prüfen Sie native Literale sowie Style-/Bindbarkeits-Flags. Reguläre Builds erfordern einen passenden Schnappschuss und lehnen doppelte Typen oder fehlende Basistypen ab. Unit- und Extension-Host-Regressionen decken zusammengesetzte Tags, geerbte Eigenschaften/Ereignisse, Platzierungswerte, CSS-Hinweise und Auswahlfarben ab. Metadatenvalidierung validiert keine native Ausführung. Qualifizierte `VS::Gui::Internal`-Vorfahren bleiben nach nativem Namensraum-Refactoring für geerbte Editorhinweise erhalten.

Die Metadatenextraktion akzeptiert Sprach-Leerraum zwischen `@` und Annotationsnamen, einschließlich `@GuiWidget` und `@ GuiWidget`, mit denselben Eigenschafts-/Ereignis- und Vererbungsergebnissen. Führen Sie nach Formatierungsänderungen im Quellcode `npm run schema:check` erneut aus. Verwenden Sie `npm run schema:update`, wenn sich die extrahierten Metadaten ändern; `builtin.json` verzeichnet Quellpfade und Metadaten, keine Quellinhalt-Hashes.

## Distribution

Pflegen Sie die Meldungen und Manifestübersetzungen der GUI-Erweiterung gemäß dem [gemeinsamen Lokalisierungsleitfaden](../../../../../../../../Resources/Docs/Developer/de-DE/editors.md#vscode-localization). Behalten Sie die bestehenden Meldungs-IDs und Formatargumente bei.

Verpacken Sie eine funktionale Stage mit Bundle, Manifesten, lokalisierten Ressourcen, Grammatiken, Schemata, Symbolen und MIT-Hinweisen; keine nativen Binärdateien, Build-Werkzeuge, Tests oder Entwicklerdokumentation. GUI-Laufzeit-JavaScript hat derzeit keine Drittanbieter-Abhängigkeit; das Hinzufügen einer solchen erfordert Aktualisierungen der Hinweise. Die Projekt-LICENSE muss mit dem Repository übereinstimmen. Halten Sie alle registrierten UI- und Dokumentationssprachen synchron. Eigenständige GUI-VSIX-Paketierung bleibt verfügbar; der aggregierte IDE-Paketierer registriert GuiVSCode eigenständig, baut seine Basisabhängigkeit und führt die paketierte Abnahme mit beiden lokalen VSIX-Dateien aus.

Die statische Regressionsprüfung deckt EOF-/Header-Grenzen, numerische Wertebereiche, Zuweisungen mit Leerzeichen, Unterdrückung doppelter schließender Anführungszeichen, XML-Kommentare in eingebetteten Rümpfen und leere Gliederungen ab. Native CSS-URLs werden während des zwischengespeicherten Style-Parsens einmalig konsumiert, einschließlich Großbuchstaben-Namen und Maskierungen; Link-Anfragen verwenden diese Bereiche wieder, anstatt jeden opaken Abschnitt neu zu scannen. Das Vorbereiten einer konfigurierten Aufgabe darf die CLI-Version abfragen; Bearbeitung und automatische Aufgabenerkennung starten keine GUI-Befehle. Die native Abnahme ruft konfigurierte Aufgaben über den registrierten Provider von VS Code ab, sodass paketierte Tests die installierte Erweiterung prüfen. Setzen Sie optional `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` auf eine absolute vorbereitete Paketumgebung, wenn die Provider diese benötigen. Die Regressionsabdeckung umfasst außerdem Attributvervollständigung für benutzerdefinierte Tags, die nach JavaScript-Prototyp-Membern benannt sind. Das isolierte Testprofil deaktiviert Wortvorschläge, damit sie Plugin-Ergebnisse nicht überdecken können, und nutzt einen unterstützten Befehl zum Schließen von Editoren. Die native Abnahme erfordert eine passende Runtime sowie erfolgreiche Prüfung, Kompilierung und Vorschau.

Siehe [Wartung der Editor-Integration](../../../../../../../../Resources/Docs/Developer/de-DE/editors.md#acceptance-evidence).

Verwenden Sie den in `package.json` deklarierten Publisher; die GUI-Abhängigkeit muss mit der Identität der Basiserweiterung übereinstimmen. Liefern Sie die Root-README als Detailseite der Erweiterung ohne Links zu ausgeschlossenen Repository-Dateien aus. Nur `extension/readme.md` ist vom Dokumentationsfilter für funktionale Pakete ausgenommen. Die Veröffentlichung im Marketplace erfordert Zugriff auf diesen registrierten Publisher sowie abgeschlossene Abnahmekriterien; eine Manifeständerung registriert den Publisher nicht.

[de-DE](../../User/de-DE/index.md) · [Dokumentation](../../README.md)
