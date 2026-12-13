# Python-Pakete, Reflection und Lokalisierung

## Pakete

Siehe [Interop-SDK — Pakete und Hot Reload](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#package-container-format).

`Package.from_file(path)` parst ein Paket von der Festplatte, und
`package_kind` gibt an, ob es sich um ein Anwendungs- oder ein Bibliothekspaket
handelt. Die Eigenschaft `canonical_signed_bytes` liefert die exakte kanonische
Bytefolge, auf die eine Herausgebersignatur angewendet werden sollte. Eine
Session kann Pakete über `load_package`, `reload_package` und
`build_package_file` laden, neu laden oder erstellen.

Ein geparstes `Package` ist ein unveränderlicher Snapshot. Erstellen Sie ein
neues Objekt, um andere Bytes zu lesen; ein erneuter Aufruf von `__init__` löst
`veroscript.Error` aus.

`Session.build_package_file` liefert Paket-Bytes und ein `RunResult`:

```Python
from veroscript import Package, PackageKind, Session

with Session() as builder:
	data, result = builder.build_package_file(
		"main.vs",
		kind=PackageKind.APPLICATION,
		package_name="example",
		package_version=1,
		metadata={"build": b"release"},
	)
	if not result.success:
		raise RuntimeError(result.diagnostics)

package = Package(data)
with Session() as runner:
	loaded = runner.load_package(package)
	if loaded.success:
		runner.run()
```

`PackageKind.APPLICATION` erzeugt ein ausführbares Anwendungspaket;
`PackageKind.LIBRARY` erzeugt ein Bibliothekspaket. Ein geparstes Paket besitzt
sein natives Handle und kann die Session überleben, die seine Bytes erzeugt hat.
Das Parsen eines Pakets validiert die Containerstruktur, nicht die
Authentizität des Herausgebers. Prüfen Sie vor dem Laden nicht
vertrauenswürdiger Daten die Herausgebersignatur über die kanonischen
signierten Bytes des Pakets.

## Reflection- und Binding-Metadaten

`session.reflection()` gibt das Laufzeit-Reflection-JSON dekodiert in
Python-Mappings zurück. `session.bindings()` liefert Metadaten für registrierte
Host-Bindings. Diese Objekte beschreiben Deklarationen und Werkzeugmetadaten;
sie sind nicht die Laufzeitimplementierung der entsprechenden Typen.

Quell-Overlays sind nützlich für Reflection- und Editor-Workflows:

```Python
with Session(source_overlays={
	"virtual/helper.vs": "export int Answer() { return 42; }",
}) as session:
	session.load_source(
		'import "helper.vs"; int main() { print(Answer()); return 0; }',
		"virtual/main.vs",
	)
	metadata = session.reflection()
```

## Objektreferenzen

`enumerate_object_references(instance)` akzeptiert ein Skriptobjekt-`Value` und
muss auf dem Erstellerthread der Session aufgerufen werden, während die Session
im Leerlauf ist. Es gibt ein Tupel aus `ExternalReference`-Datensätzen zurück.
Jedes `kind` ist `ExternalReferenceKind.SCRIPT_OBJECT` oder
`ExternalReferenceKind.HOST_OBJECT`; jedes `value` besitzt einen geklonten
`Value`-Wrapper. Dies kopiert die Referenz unter Wahrung der Objektidentität,
nicht den Objektgraphen. Das Tupel und seine Werte können nach der Aufzählung
behalten werden und sind keine geliehenen Callback-Views. Es gelten weiterhin
die normalen Wert-, Session-, Freigabe- und Thread-Regeln.

## Diagnose-Lokalisierung

```Python
from veroscript import available_languages, get_language, set_language

print(available_languages())
set_language("zh-CN")
print(get_language())
```

Die Sprachauswahl gilt prozessweit. Laufzeitdiagnosen verwenden den ausgewählten
Katalog und fallen auf maßgeblichen englischen Text zurück, wenn ein Katalog
oder eine Übersetzung fehlt. Verwenden Sie
`merge_catalog_directory(directory, override_existing=False)`, um
Anwendungskataloge hinzuzufügen, ohne den Laufzeit-Katalogbaum zu ersetzen.

## Kompatibilität und Leistung

`ABI_VERSION`, `RUNTIME_VERSION` und `CAPABILITIES` identifizieren die geladene
native Laufzeit. Prüfen Sie die Fähigkeiten, bevor Sie sich auf optionale
Funktionen wie Pakete, Reflection, Containerwerte, JIT-Diagnosen, Hot Reload
oder Ausführungssteuerung verlassen. Die Ausführungssteuerung umfasst
kooperative Instruktions-/Zeitlimits, Abbruch und die
Standardbibliotheks-Fähigkeitsrichtlinie.

JIT-Statistiken legen Kompilierungs-, Dispatch-, Fallback-, Budget- und
Fast-Path-Zähler offen. Der Zähler `direct_native_calls` erfasst
generationsbezogene JIT-Aufrufe, die einen anderen nativen Einstiegspunkt ohne
Umweg über die VM-Wertbrücke erreicht haben. Diese Werte sind diagnostische
Nachweise für eine bestimmte Session, keine Zusicherung einer festen
Beschleunigung. Verwenden Sie für Messungen einen normalen Lauf, eine
repräsentative Arbeitslast, ein festes Backend sowie feste Eingaben und eine
kontrollierte Aufwärmphase.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/packages.md) · [de-DE](packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
