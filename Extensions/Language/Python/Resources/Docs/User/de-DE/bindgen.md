# Python BindGen

`VeroScriptPythonBindGen` konvertiert Deklarationen aus der unterstützten
typisierten Python-Teilmenge in Binding-Catalog-v1-JSON. Es liest Quelltext
statisch; es importiert keine Module, führt keine Dekoratoren aus und erstellt
keine Python-Objekte. Der Katalog beschreibt eine Host-Oberfläche und ist keine
Laufzeitimplementierung.

## Unterstützte Deklarationen

Die anfängliche Binding-Oberfläche umfasst öffentliche Funktionen, Klassen,
Dataclasses, `IntEnum`- und `IntFlag`-Enums, annotierte Instanzfelder,
Konstruktoren, Instanz-/Static-/Class-Methoden sowie Properties. Python-Klassen
und Dataclasses werden als Host-Klassen dargestellt, da Python-Instanzen
Referenzsemantik besitzen. Annotierte Felder erzeugen einen Live-Getter und,
sofern in der generierten Definition nicht deaktiviert, einen Property-Setter.

Dynamische oder untypisierte Signaturen, Variadics, Standardargumente,
Modul-Globals, nicht unterstützte Vererbung und nicht darstellbare
Typannotationen schlagen geschlossen fehl. Der generierte Katalog muss jedes
referenzierte Enum und seine zugrunde liegenden Werte enthalten. Zur Laufzeit
verlangen `bind_module` und `bind_modules`, dass die bereitgestellte Enum-Klasse
von `IntEnum` oder `IntFlag` erbt; ein einfaches `Enum` wird abgelehnt. Die
Enum-Mitglieder und Ganzzahlwerte zur Laufzeit müssen exakt mit dem Katalog
übereinstimmen. Auch Member-Deskriptoren müssen zum Katalog passen: Eine
Instanzmethode muss weiterhin eine Instanzmethode sein, und eine
`staticMethod`-Deklaration muss weiterhin eine Static- oder Class-Methode sein.
Veraltete oder nicht passende Deklarationen schlagen fehl, bevor die Session
verändert wird.

Die Laufzeitimplementierung wird separat über die Host-APIs von
`VeroScriptPython` registriert.

## Einzeldatei-Befehl

```powershell
python -m veroscript_python_bindgen host_api.py `
  --module-name host `
  --catalog host.bindings.json `
  --api-reference host.vs.txt `
  --validate `
  --veroscript veroscript
```

`--validate` weist die VeroScript-CLI an, den generierten Katalog zu
validieren. `--api-reference` erzeugt eine für Menschen lesbare Referenz; sie
wird nicht als Implementierung kompiliert. Der Katalog ist auch dann
erforderlich, wenn nur eine Referenz angefordert wird. `--timeout <seconds>`
begrenzt die externe Validierung und muss eine endliche positive Zahl sein.

## Projektbefehl

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . `
  --output-dir generated/bindings `
  --validate `
  --veroscript veroscript
```

`--output-dir` wählt den Projektmodus aus, auch für eine einzelne Eingabe.
Mehrere Eingaben erfordern ihn. `--project-root` und `--manifest` sind nur im
Projektmodus gültig; `--manifest` überschreibt den Ausgabepfad des Manifests.
Der Projektmodus kann nicht mit `--catalog`, `--api-reference` oder
`--module-name` kombiniert werden. Ausgaben werden gemeinsam zwischengespeichert
und mit Best-Effort-Rollback übernommen; bewahren Sie das Manifest zusammen mit
seinem zugehörigen Katalog und seinen Referenzen auf.

Der Projektmodus erzeugt eine zusammengeführte `bindings.json`, eine
API-Referenz pro Eingabe und `bindgen.manifest.json` mittels
zwischengespeicherter Schreibvorgänge und Best-Effort-Rollback.
Modulübergreifende typisierte Referenzen werden vor der Katalogvalidierung
gegen die zusammengeführte Deklarationsmenge aufgelöst. Verwenden Sie das
Manifest zusammen mit denselben generierten Dateien; behandeln Sie
eingabebezogene Referenzen nicht als separate Kataloge.

## Bibliotheksgrenze und Vertrauen

Die Bibliotheks-API umfasst `generate_bindings`,
`generate_bindings_from_source`, `generate_bindings_from_file`,
`generate_binding_project`, `validate_catalog`, `bind_module` und
`bind_modules`. Die beiden Binding-Hilfsfunktionen erfordern Module, die die
Anwendung explizit importiert hat; BindGen importiert niemals analysierte
Eingaben. Verwenden Sie `bind_module` für ein einzelnes Quellmodul und
`bind_modules` für einen zusammengeführten Projektkatalog. Das Projekt-Binding
prüft, ob für jeden Katalog-Eigentümer ein Modul bereitgestellt wurde, und
registriert anschließend alle Host-Typen vor modulübergreifenden
Member-Signaturen. Prüfen Sie die zurückgegebenen Diagnosen, bevor Sie Artefakte
veröffentlichen. Ein Katalog kann Namen offenlegen, die syntaktisch gültig sind,
aber zur Laufzeit dennoch fehlschlagen, wenn das bereitgestellte Modul keine
passende Implementierung bietet. `bind_module` und `bind_modules` importieren
keine Module für Sie: Importieren Sie die genauen Module in der Anwendung und
binden Sie sie anschließend explizit. `bind_modules` prüft die vollständige
Projektabdeckung, bevor die Session verändert wird.

Wenn Projektmodule denselben Typnamen deklarieren, verwenden Sie qualifizierte
Annotationen wie `models.Item`. Mehrdeutige unqualifizierte Namen werden
abgelehnt, einschließlich skalarer Aliasnamen wie `Int8`. Im aktuellen Modul
deklarierte Typen haben Vorrang vor Projekt-Blattaliasen und skalaren Aliasen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/bindgen.md) · [de-DE](bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
