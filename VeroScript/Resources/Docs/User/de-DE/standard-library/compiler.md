# Skript-Kompiliererweiterungen

## Deklarationsabfragen

`context.declarations(target, module, owner)` filtert Deklarationen nach Ziel, Modul-ID und Eigentümer-ID in ihrer ursprünglichen Reihenfolge. Eine leere Modul- oder Eigentümer-Zeichenkette lässt diese Dimension uneingeschränkt. `context.has_top_level_function("::Example::run")` prüft Top-Level-Funktionen im aktuellen Modul. Ein Prozessor kann einen Typ ersetzen und anschließend Deklarationen hinzufügen, die in derselben Phase unter Verwendung der ursprünglichen Eigentümer-ID erlaubt sind.

<a id="source-extension-activation"></a>

Verwenden Sie eine von Ihrem Host oder Ihrer Anwendung bereitgestellte Erweiterung, um Annotationen zu verarbeiten oder Deklarationen vor der regulären Prüfung zu erzeugen. Aktivieren Sie Quellerweiterungen mit `import compiler` am Anfang der Einstiegsdatei, nach optionalen Kommentaren und früheren Compiler-Importen. Ein gewöhnlicher `import` führt keine Erweiterungsregistrierung aus.

## Beschreibende Erweiterung

Speichern Sie die erste Datei als `notes.vs` und die zweite als `main.vs`. Diese Erweiterung dokumentiert lediglich `@Note`; sie erzeugt kein Geschäftsverhalten.

```VeroScript
import "compiler.vs";

export void register_extension(std::compiler::registration reg)
{
	std::compiler::annotation_definition note = std::compiler::annotation_definition();
	note.name = "@Note";
	std::compiler::configuration_value label = std::compiler::configuration("note.text");
	note.documentation = label.exists() ? label.value() : "A descriptive annotation.";
	note.targets = array<std::compiler::target>{std::compiler::target::class_type};
	reg.register_annotation(note);
}
```

```VeroScript
import compiler "notes.vs";

@Note class Message {};

int main()
{
	type<Message> info = type<Message>();
	print(info.annotation(0).definition().documentation());
	return 0;
}
```

```sh
veroscript --backend=vm --check main.vs
veroscript --backend=vm main.vs
```

Das Programm gibt `A descriptive annotation.` aus. Die Runtime-Standardbibliothek muss `compiler.vs` enthalten. `core.vs` re-exportiert diesen reinen Kompilierzeit-Einstieg nicht.

## Paketierte Erweiterungen und Limits

`compiler-package` erzeugt eine `.vslib`-Erweiterung, ohne die Registrierung auszuführen. Um sie zu nutzen, speichern Sie `consumer.vs` mit demselben Geschäftsprogramm, lassen jedoch `import compiler` weg und wählen `notes.vslib` explizit aus. Aktivieren Sie Quell- und Paketkopie nicht gleichzeitig.

```sh
veroscript compiler-package notes.vs notes.vslib
veroscript --backend=vm --compiler-extension notes.vslib consumer.vs
```

Siehe [Befehlszeilenwerkzeug — Skript-Kompiliererweiterungen](../../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md#cli-compiler-options).

```sh
veroscript --backend=vm --compiler-extension notes.vslib --compiler-config "note.text=Configured annotation." consumer.vs
```

```text
Configured annotation.
```

[Annotationen](../language-basics/annotations.md)

Das standardmäßige Gesamtbudget für Erweiterungen beträgt 1.000.000 VM-Instruktionen und 2.000 ms. Ein Wert von Null deaktiviert das jeweilige Budget; die Limits unterbrechen keinen blockierenden nativen Callback.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md) · [en-US](../../en-US/standard-library/compiler.md) · [de-DE](compiler.md) · [es-ES](../../es-ES/standard-library/compiler.md) · [fr-FR](../../fr-FR/standard-library/compiler.md) · [it-IT](../../it-IT/standard-library/compiler.md) · [ja-JP](../../ja-JP/standard-library/compiler.md) · [ko-KR](../../ko-KR/standard-library/compiler.md) · [pt-BR](../../pt-BR/standard-library/compiler.md) · [ru-RU](../../ru-RU/standard-library/compiler.md) · [zh-CN](../../zh-CN/standard-library/compiler.md) · [zh-TW](../../zh-TW/standard-library/compiler.md)
