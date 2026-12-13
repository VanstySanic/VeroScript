# Technische Dokumentation zu VeroScript Python

Dieses Verzeichnis dokumentiert die Python-Sprachgruppe für Maintainer und
Binding-Autoren. Es beschreibt Quell- und Binärverträge und ist kein
Python-Benutzertutorial. Python-Syntax, VeroScript-Syntax, API-Namen,
Modulnamen, Befehlsoptionen, JSON-Schlüssel und Diagnosen bleiben exakt wie im
Quelltext geschrieben.

## Modulverantwortlichkeiten

Die Gruppe umfasst fünf Module:

- `VeroScriptPython` ist der CPython-Adapter über der stabilen C-Interop-ABI. Er
  verwaltet Sessions, typisierte Werte, Container, Pakete, Callbacks,
  Reflection, beibehaltene Callables, Serialisierung und Python-gestützte
  Host-Klassen.
- `VeroScriptPythonAot` erzeugt eigenständigen Python-Quelltext oder ein
  Mehrdatei-Quellpaket. Die generierte Ausgabe lädt weder die VM noch die
  Interop-Shared-Library oder die CPython-Erweiterung.
- `VeroScriptPythonFrontend` parst die unterstützte typisierte
  Python-3.11-Deklarationsteilmenge statisch, ohne Eingabemodule zu importieren
  oder auszuführen.
- `VeroScriptPythonBindGen` konvertiert Frontend-Deklarationen in
  Binding-Catalog-Metadaten und dateibezogene API-Referenzen.
- `VeroScriptPythonTranspiler` senkt die unterstützte typisierte
  Python-Teilmenge nach VeroScript ab und validiert den generierten Quelltext
  mit dem echten Compiler.

## Grenze der statischen Werkzeuge

Frontend, BindGen und Transpiler sind statische Werkzeuge. Sie dürfen ein
Eingabemodul weder importieren noch ausführen oder Laufzeit-Nebeneffekte davon
nutzen. Nicht unterstützte dynamische Features, untypisierte Signaturen,
Arbitrary-Precision-Semantik, die nicht erhalten werden kann, asynchrones
Verhalten, Reflection und nicht unterstützte Vererbung müssen explizit
fehlschlagen, statt angenähert zu werden.

Der Projektmodus löst vor der Ausgabe den vollständigen bereitgestellten
Modulgraphen auf. Relatives Paketlayout, Modulnamen, Importe, Source Maps,
API-Referenzen und Manifest-Einträge müssen zueinander konsistent bleiben.
Ausgaben werden zwischengespeichert und mit Best-Effort-Rollback übernommen; ein
Ersetzen darf nach einem fehlgeschlagenen Parse-, Lowering-,
Importauflösungs- oder abschließenden Compiler-Validierungsschritt nicht
stattfinden.

## Grenze zwischen Laufzeit und generiertem Code

Der CPython-Adapter gibt den GIL um native Arbeit frei, wo die Implementierung
dies zulässt, und fordert ihn für Python-Callbacks erneut an.
Erstellerthread-Beschränkungen, Eigentümerschaft beibehaltener Callables,
Callback-Reentranz und die Synchronisation gemeinsam genutzter Python-Zustände
sind Teil des öffentlichen Vertrags. Ein Worker-Callback darf keine auf den
Erstellerthread beschränkte Session-Operation aufrufen.

Die eigenständige AOT-Laufzeit bewahrt die VeroScript-Semantik für Ganzzahlen,
Container, Ausnahmen, Module und Nebenläufigkeit nur für die dokumentierte
ausführbare Teilmenge. Generierte Worker verwenden Betriebssystem-Threads,
isolieren Skript-Globals und statische Felder und bewahren die Kanalidentität
als expliziten synchronisierten Austauschmechanismus.

## Details zu Python-Objekten und Artefakten

Die primären Laufzeitobjekte sind `Session`, `Value`, `Package`, Handles für
beibehaltene Callables, `HostParameter` sowie Registrierungsobjekte für
Host-Klassen und -Funktionen. Eine Session muss explizit auf ihrem
Erstellerthread geschlossen werden. `Value`-Container verwenden explizite
Elementtypen, sodass leere und schmale Container nicht vom Python-Typ-Raten
abhängen; Iteration sowie `keys()`/`values()`/`items()` liefern eigene
Snapshots. Host-Callbacks und Mutations-Callbacks haben getrennte Ausnahme- und
Threading-Regeln, und Callback-eigener Zustand muss selbst für Synchronisation
sorgen.

Das AOT-Bundle enthält ein Manifest und Kompatibilitäts-Laufzeitdateien. Das
Ersetzen bereitet die Dateien zunächst vor und ist nur für ein leeres reguläres
Verzeichnis oder ein Verzeichnis mit einem strukturell gültigen
VeroScript-Python-AOT-Manifest ohne fremde Inhalte zulässig; erkannte
Interpreter-`__pycache__`-Dateien sind die einzigen tolerierten generierten
Zusatzdateien. Abschließende Links und Windows-Junctions werden abgelehnt; der
Ausgabepfad kann während des Commits kurzzeitig fehlen, und im Fehlerfall wird
eine Wiederherstellung versucht. Das generierte Programm verwendet den
Python-Interpreter des Benutzers und sucht oder bündelt kein Python-SDK.

## Paketierung und Versionierung

Wheel und Quellverteilung müssen zueinander passende native Erweiterung,
Interop-Bibliothek, Python-Quellen, Typinformationen, Standardbibliothek und
Lokalisierungs-Assets enthalten. `VeroScriptVersion.h` ist die maßgebliche
Quelle der semantischen Version; Paketmetadaten und die importierte
Laufzeitversion müssen übereinstimmen.

Der Frontend-Projektmodus erzeugt ein AST-Artefakt pro Eingabe sowie ein
Projektmanifest. Der BindGen-Projektmodus erzeugt einen zusammengeführten
Binding Catalog, eine API-Referenz pro Eingabe und `bindgen.manifest.json`. Der
Transpiler-Projektmodus bewahrt das relative Paketlayout, löst bereitgestellte
projektrelative Importe auf, erzeugt Source Maps und schreibt
`transpile.manifest.json` erst nach der Validierung des vollständigen Graphen.
Ein fehlgeschlagener Import, ein doppeltes Modul, eine mehrdeutige Deklaration
oder eine fehlgeschlagene abschließende Compiler-Prüfung muss die vorherige
Ausgabe unverändert lassen.

## Detailseiten

- [Python-Laufzeit und statische Werkzeuge](runtime-and-tools.md)
- [Python AOT und Paketierung](aot-and-packaging.md)
- [Python-Toolchain und Paketvertrag](toolchain-and-packaging.md)

## Maßgebliche Quellen

Verwenden Sie die Python-Quellpakete, den nativen Adaptercode, den
Frontend-AST, die Generator- und Transpiler-Tests, die CMake-Dateien, die
Paketmetadaten sowie die Werkzeuge zur Distributionsvalidierung als maßgebliche
Quelle. Aktualisieren Sie dieses Dokument immer dann, wenn sich eine
unterstützte Teilmenge, eine Threading-Regel, ein generiertes Artefakt, ein
Paketlayout oder eine ABI-Zuordnung ändert.

[Python unter Android und iOS](mobile.md)

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
