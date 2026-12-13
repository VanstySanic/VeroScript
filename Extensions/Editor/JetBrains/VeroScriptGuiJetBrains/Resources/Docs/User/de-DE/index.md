# VeroScript GUI für JetBrains-IDEs

## Installieren und konfigurieren

Installieren Sie zuerst **VeroScript** und anschließend ein kompatibles **VeroScript GUI**-Plugin. Verwenden Sie **Settings → Plugins → Install Plugin from Disk** und starten Sie die IDE bei Aufforderung neu. Unterstützte IDE-Builds und die Runtime-Einrichtung finden Sie im unten verlinkten Leitfaden zum Basis-Plugin.

Wählen Sie unter **Languages & Frameworks → VeroScript** eine passende VeroScript-Runtime anhand des
[Leitfadens zum Basis-Plugin](../../../../../VeroScriptJetBrains/Resources/Docs/User/de-DE/index.md) aus.
Installieren und aktivieren Sie `vs-gui` im Projekt. Installieren und aktivieren Sie für Ausführung und Vorschau
zudem die kompatiblen Backend-Pakete, die die Anwendung benötigt. Die IDE-Plugins
installieren diese Pakete nicht. Lokale Markup- und Style-Hervorhebung sowie integrierte
Vorschläge funktionieren auch ohne Runtime.

## Markup und Styles bearbeiten

Integrierte Vorschläge decken alle 53 integrierten GUI-Steuerelemente ab – einschließlich `ListView`,
`TreeView`, `TableView`, `TableGroupHeader`, `ComboBox`, `TabView`, `Menu`,
`Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`,
`RichText`, `ToolBar`, `StatusBar`, `DockPanel` und `DockWorkspace` – samt
geerbter Auswahl-/Popup-Eigenschaften, benutzerdefinierter Ereignisse und Style-Eigenschaften.
Konfigurieren Sie Elementdaten und Virtualisierung über die GUI-Skript-API. Verwenden Sie eine
kompatible Version von `vs-gui`, die diese Steuerelemente bereitstellt.

`.vswml` verwendet native GUI-Syntax; `.vswcss` ist die GUI-Stylesprache. Dabei handelt es sich
weder um HTML noch um uneingeschränktes CSS. `bind:` und `on:` benötigen keine `xmlns`-Deklaration.
Die Vervollständigung bietet integrierte Steuerelemente, geerbte Eigenschaften, Getter-Bindungen,
Ereignisse, Style-Eigenschaften und unterstützte Pseudozustände. Sie beachtet Groß-/Kleinschreibung sowie
Riders Einstellungen für die Erstauswahl. Direktiven-`src`-Werte unterstützen weiche
Dateisystemnavigation und Pfadvervollständigung. Relative Pfade beziehen sich auf die deklarierende Datei;
Pfade, die das laufende Betriebssystem als absolut erkennt, nutzen dessen Dateisystemwurzel.
Trennzeichen folgen dem jeweiligen Betriebssystem; literale Dateinamenzeichen wie `?` bleiben erhalten.
Opake Host-Ressourcenidentitäten sowie Pfade mit vom SDK gekürzten umgebenden Leerzeichen oder Entity-Maskierungen (`&...;`)
werden nicht als lokale Pfade behandelt. Referenzen auf einfache Pfade nehmen an Rider-Umbenennungen
von Dateien/Ordnern teil; eingefügte Namen werden für Markup maskiert.

Übernehmen Sie ein Attribut mit `=` oder eine Style-Eigenschaft mit `:`, um deren Wert einzugeben,
ohne vorhandene Zeichensetzung zu verdoppeln. Vorhandene Werte bleiben erhalten. Tab
ersetzt den vollständigen Namen einschließlich Namen mit Bindestrich sowie `bind:`/`on:`-Präfixen.

Inline-`<script>`- und `<style>`-Rümpfe bieten lexikalische Hervorhebung einschließlich
CDATA. Für reguläre semantische VS-Bearbeitung legen Sie Code in eine externe `.vs`-Datei aus und
referenzieren sie über `<script src="logic.vs" type="App::Logic" />`. Externe
Skripte behalten die LSP-Funktionen des Basis-Plugins. GUI-API-Auflösung und Debugging
hängen von den konfigurierten nativen Werkzeugen und dem Host ab; das Add-on erzeugt keine
ausführbaren Bindungen für LSP/DAP. Inline-Skript-/Bindungssemantik,
benutzerdefinierte Widget-Schemata, Formatierung und automatische Compiler-Diagnosen werden
von diesem Add-on nicht implementiert. Führen Sie **Check GUI** für native Validierung aus.

Wenn die Runtime Projektpakete unterstützt und `vs-gui` installiert und aktiviert ist,
sendet Rider ungespeicherte `.vswml`-Änderungen an den Sprachserver, der die
importierenden `.vs`-Dateien analysiert. Dadurch wird die Skriptanalyse bereits vor dem Speichern aktualisiert.
Lokale Markup-Bearbeitung bleibt auch mit älteren Runtimes verfügbar.

Beispiel `page.vswml`:

```xml
<Stack Width="100%" Height="100%">
	<style src="page.vswcss" />
	<Text Text="Hello, VeroScript GUI!" />
</Stack>
```

Beispiel `page.vswcss`:

```css
:root {
    padding: 16px;
    gap: 12px;
    color: #edf4fc;
    background-color: #101927;
    font-size: 18px;
}
```

Siehe den nativen [Framework-Leitfaden](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/de-DE/Reference/Framework.md)
und [Showcase](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/Showcase/page.vswml).
Unbekannte benutzerdefinierte Steuerelemente werden nicht allein deshalb als ungültig markiert, weil sie im
integrierten Vervollständigungskatalog fehlen.

## Prüfen, Vorschau und Backen

Klicken Sie mit der rechten Maustaste auf eine lokale `.vswml`-, `.vs`- oder `.vsapp`-Einstiegsdatei und öffnen Sie **VeroScript GUI**.
`.vswcss` wird über die zugehörige Markup-Einstiegsdatei geprüft, nicht direkt ausgeführt.

| Aufgabe | Verhalten |
| --- | --- |
| Check GUI | Ruft `gui-check` auf; prüft/kompiliert ohne den Anwendungseinstieg aufzurufen oder ein Vorschaufenster zu öffnen. |
| Preview GUI | Ruft `gui-preview` auf; führt den Einstieg in einem separaten nativen Fenster aus. Über Rider stoppen oder Fenster schließen. |
| Configure GUI Application Baking | Öffnet eine Kompilierungskonfiguration. Prüfen Sie `.vsapp`-Ausgabe und Assets und rufen Sie anschließend über Run `gui-compile` auf. |

Das Prüfen oder Backen von Quellcode kann skriptbasierte Kompilierungsprozessoren ausführen. Verwenden Sie eine vollständige
passende Runtime mit ihrer VM und aktivieren Sie das installierte Paket `vs-gui` im Projekt.
Diese Aufgaben benötigen keinen Ausführungs-JIT-Provider.

Die Ausführungsauswahl kann eine **VeroScript GUI**-Konfiguration erstellen. Kontextbezogene
Konfigurationen werden für `.vswml` angeboten; reguläres `.vs`-Run/Debug verbleibt beim
Basis-Plugin. GUI-Aufgaben bieten derzeit **Run**, keinen GUI-bewussten DAP-Start.
Für eine vom Host vorbereitete Debug-Domäne verwenden Sie den dokumentierten Attach-Ablauf des Basis-Plugins.
Die Vorschau erfolgt explizit, und es gibt keinen im Editor eingebetteten Designer; die passende
Runtime unterstützt schreibgeschützte Inspektor-Schnappschüsse mit `gui-preview --inspect` sowie
Hot-Reload externer `.vswcss`-Dateien ohne Neukompilierung der Skripte.

## Konfigurationsdetails

- Kontextaktionen erben die GUI-Konfigurationsvorlage und leeren Optionen, die
  auf die gewählte Aufgabe bzw. Einstiegsdatei nicht zutreffen. Eine zutreffende benutzerdefinierte Back-Ausgabe bleibt erhalten.
- Runtime-, Sprach- und Projekt-Compiler-Optionen werden geerbt. Laufbezogenes
  Compiler-JSON ändert keine Bearbeitungseinstellungen. Geerbte Pfade behalten ihren
  Projektursprung; relative Laufüberschreibungen beziehen sich auf das Arbeitsverzeichnis.
- Kontexteinträge verwenden `$PROJECT_DIR$`. Lassen Sie das Arbeitsverzeichnis für das
  Projektstammverzeichnis leer. Relative Dateireferenzen innerhalb von ML/CSS beziehen sich auf ihre deklarierende Quelle.
- **Package environment** wählt `--path`. Leere Backend-Felder lassen die
  Überschreibung weg und erben Runtime-/Paketstandards. `auto` delegiert die Provider-Auswahl
  an den nativen Host; `none` deaktiviert den Dienst. Das Deaktivieren eines erforderlichen
  Vorschaudienstes meldet einen Fehler. Ein explizit leerer Backend-Wert in der nativen Umgebung
  bedeutet `none`, anders als ein leeres Feld hier. Installieren und aktivieren Sie
  die erforderlichen kompatiblen Backend-Pakete in der gewählten Projektumgebung.
- Die Standard-`Context`-Factory fällt nur dann auf `rmlui` zurück, wenn Konstruktor,
  Aufruf und Factory-Standardwerte keine GUI-Auswahl angeben. Explizites `auto` und
  `none` bleiben erhalten. Diese sechs Backend-Felder decken GUI-Dienste ab; VM-/JIT-Ausführungsoptionen
  sind getrennt.
- Prüfen und Backen verwenden VM-Ausführung; die Vorschau behält native Ausführungsstandards bei.
- Gespeicherte Einstiegspfade normalisieren nur native Trennzeichen; Backslashes in POSIX-Dateinamen bleiben literal.
- Vorschauargumente folgen auf `--`. Das optionale positive `int64`-Frame-Limit gilt
  nur für `.vswml`; leer oder `0` bedeutet unbegrenzt. Skripte und `.vsapp`-Artefakte
  verwalten ihre Ausführungsschleifen selbst.
- Backen erwartet `.vswml` oder `.vs`, eine Ausgabe mit der Endung `.vsapp`, einen optionalen Namen
  sowie ein Asset-JSON-Array wie `["assets/logo.png"]`. Die Ausgabe darf weder den
  Einstieg noch ein aufgeführtes Asset überschreiben. Die Standardausgabe der Konfiguration liegt
  unter `.tmp/gui/`; ändern Sie sie für ein dauerhaftes Artefakt.
  Ein expliziter Paketname beginnt mit einem ASCII-Buchstaben und hat höchstens 255 Zeichen aus
  `A–Z`, `a–z`, `0–9`, `.`, `_` oder `-`.
- Die Umgebung ist ein JSON-Objekt aus Zeichenfolgenwerten. Die Vererbung der Elternumgebung
  ist konfigurierbar. Native Quellfehler liefern Zeilenlinks, wenn die Datei lokal existiert.
  Nicht unterstützte Runtime-Befehle und Provider-Fehler bleiben in der Konsole sichtbar.

Wenn die Vererbung der Elternumgebung unter Linux oder macOS deaktiviert ist, setzen Sie in der Umgebung der Konfiguration ein absolutes `XDG_CACHE_HOME` oder `HOME`, falls die Runtime ein Paket-Cache-Verzeichnis benötigt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
