# Pflege der Editor-Integration

Dieser Leitfaden verantwortet die gemeinsame Grenze zwischen Editor-Clients und nativen Ausführungs-/Protokoll-Hosts. Client-spezifische Implementierung und Ressourcenformate verbleiben in den Modulleitfäden unten.

Belassen Sie die Verantwortung für Konfiguration, Transport und IDE-Darstellung bei den Editor-Clients; Compiler-Semantik sowie LSP- und DAP-Verträge gehören zu nativem Tooling/Core. Native Bindungskataloge sind Metadaten, niemals ausführbare Bindungen. Domänentests verwenden Protokoll-Fixtures; ihr Bestehen validiert weder tatsächliche VM-Safepoints noch einen Anwendungs- oder UE-Host. Installieren Sie die Session-Brücke vor der Ausführung; der Host serialisiert seinen einzelnen aktiven Debug-Kontext und besitzt die Abbruchhoheit. Core-`jitCapability` ist ein Dienstvertrag; normales Run darf einen expliziten kompatiblen Modulpfad übergeben oder die Auswahl der CLI-Modulumgebung erben (nicht gesetzt bedeutet standardmäßig auto). LSP, Check und lokales VM-Debugging laden kein JIT.

Pflegen Sie alle registrierten UI-/Dokumentationssprachen gemeinsam; bewahren Sie Befehlsoptionen, Nachrichten-IDs und Protokollwerte. Validieren Sie Platzhalter mit dem tatsächlichen Formatierer des Clients. Benutzerhandbücher behandeln den Betrieb; Entwicklerhandbücher behandeln Client-Architektur, Build und Release. Prüfen Sie behauptete SDK-, Runtime- und Plattformkompatibilität gegen die gewählten Versionen und tatsächliche Abnahmenachweise.

## Client-spezifische Implementierung

- [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/de-DE/index.md)
- [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/de-DE/index.md)
- [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/de-DE/index.md)
- [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/de-DE/index.md)

<a id="vscode-localization"></a>

## VS-Code-Lokalisierung

Bewahren Sie `manifest.json` und `messages.json` unter `Resources/Localization/<tag>/` jeder Erweiterung unter Verwendung des Projekt-Sprach-Tags auf. Der Manifest-Katalog übersetzt registrierte Befehle und Einstellungen. Der Nachrichtenkatalog liefert die zur Laufzeit angezeigten Zeichenketten.

Der Build prüft die [Liste der VS-Code-Anzeigesprachen](../../../Tools/Packaging/VSCodeDisplayLocales.json), zuerst nach dem vollständigen Tag in Kleinbuchstaben und dann nach der Primärsprache. Er erzeugt `package.nls*.json` und `dist/l10n/bundle.l10n*.json`. Beispielsweise wird `fr-FR` auf `fr` abgebildet, `zh-CN` auf `zh-cn`, und `en-US` erzeugt die Dateien ohne Suffix. Eine fehlende Host-Sprache oder zwei Tags, die auf dieselbe Host-Sprache abbilden, brechen den Build ab. VSIX-Archive enthalten die generierten Übersetzungen. Die Archivprüfung validiert die englischen Standardkataloge, übereinstimmende Sprachsätze, Nachrichtenschlüssel und Platzhalter. Ist das Repository verfügbar, prüft sie außerdem die registrierten Sprachen und vergleicht die Katalogbytes mit ihren Quellen.

## Gemeinsame native Verträge

- [Tooling / LSP / DAP](../../../../VeroScriptTooling/Resources/Docs/Developer/de-DE/workspace-and-debug.md)
- [C++-Sitzung / DAP](../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/session-debugging.md)

<a id="acceptance-evidence"></a>

Protokollieren Sie für jeden Abnahmelauf Betriebssystem/Architektur, Editor- und Runtime-Versionen, vollständige Quellidentität, Paket-Hashes, tatsächliche Ergebnisse und übersprungene Fälle. Native Ausführung benötigt eine eigene passende Runtime-Abnahme. Historische Ergebnisse gelten nur für ihre protokollierten Artefakte und Umgebungen.

<a id="editor-icon-inputs"></a>

## Gemeinsame Symbol-Eingaben

Die gepflegte Kontur und ihre Ausgabefamilien werden durch `Resources/Tools/Assets/generate-icons.cjs` definiert. Produktgrafiken verwenden `#60A5FA`, Dateisymbole verwenden `#5D75AE`, und Editor-Glyphen behalten ihre Theme-Farben und native Ausrichtung bei. Eine vollständige Neugenerierung aktualisiert Produkt-/Datei-SVG-, PNG-, ICO- und ICNS-Ressourcen sowie Editor-SVGs. `--brand-only` aktualisiert die Produktfamilie. Befolgen Sie das [Verfahren zur Asset-Neugenerierung](../../../Assets/icons/README.md#regeneration) für Node.js, `sharp` und `--sharp-module`. Die Runtime-Paketierung verwendet die gepflegten Dateien.

VS-Code-Anzeige-PNGs werden bei jedem Erweiterungs-Build aus der Produkt-PNG aktualisiert. JetBrains-SVGs mit V-Zeichen stammen aus dem gemeinsamen Generator, und Gradle platziert Plugin-Listensymbole in `META-INF`, während übrige Symbolressourcen unter `Icons` erhalten bleiben. Halten Sie Asset-Pfade, Theme-Suffixe und Manifestverweise über alle UI-Sprachen hinweg stabil. Client-spezifische Texte und Paketierungsdetails gehören in die Modulleitfäden.

VS Code paketiert die Modulstamm-README als Detailseite der Erweiterung, während JetBrains die Beschreibungs- und Anbieterfelder des Plugin-Deskriptors verwendet. Halten Sie die Produktpräsentation prägnant und verlinken Sie auf den lokalisierten Dokumentationswähler. Öffentliche Handbücher und Wartungsverfahren behalten ihre bestehenden Originale und Veröffentlichungsrollen.

<!-- docs-navigation -->

---

[Dokumentationspflege](index.md)

[en-US](../en-US/editors.md) · [de-DE](editors.md) · [es-ES](../es-ES/editors.md) · [fr-FR](../fr-FR/editors.md) · [it-IT](../it-IT/editors.md) · [ja-JP](../ja-JP/editors.md) · [ko-KR](../ko-KR/editors.md) · [pt-BR](../pt-BR/editors.md) · [ru-RU](../ru-RU/editors.md) · [zh-CN](../zh-CN/editors.md) · [zh-TW](../zh-TW/editors.md)
