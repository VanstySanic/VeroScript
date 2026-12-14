# Annotationen und Quellcode-Metadaten

Platzieren Sie `@Name` oder `@Name(arguments)` vor einer Deklaration. Eine Annotation ist beschreibende Metainformation, bis eine geladene Erweiterung ihr Verhalten zuweist. Sie ist getrennt vom Wertcontainer `std::attribute<T>`.

Argumente behalten Flags, Skalartypen, benannte Werte und verschachtelte Gruppen in Quellcode-Reihenfolge bei, einschließlich wiederholter Namen. Sie sind keine beliebigen ausführbaren Ausdrücke. Verwenden Sie indizierten Zugriff, um Duplikate beizubehalten; `find_annotations` folgt der registrierten Richtlinie für Annotationsnamen; `find_arguments` verwendet den exakt gespeicherten Argumentnamen. Annotationsnamen enthalten das `@`.

```VeroScript
/// Example metadata.
@Tag(data=(size=4, enabled=true), label="Example")
class Value
{
};

int main()
{
	type<Value> info = type<Value>();
	assert(info.has_annotation("@Tag"));
	annotation_info tag = info.annotation(0);
	assert(tag.name() == "@Tag");
	assert(tag.argument(0).argument(1).bool_value());
	print(tag.argument(0).argument(0).int64_value());
	return 0;
}
```

## Strukturierte Reflexion

Siehe [Reflexion — Strukturierte Reflexion](reflection.md#reflection-metadata-contract).

[Reflexion](reflection.md) · [Kommentare](comments.md) · [std::compiler](../standard-library/compiler.md)

## Abgleich von Annotationsnamen

Namen unterscheiden standardmäßig zwischen Groß- und Kleinschreibung. Eine Erweiterung kann vor der Registrierung `annotation_definition.case_sensitive = false` setzen, sodass `@GuiWidget`, `@guiWidget`, `@guiwidget` und `@GUIWIDGET` auf eine gemeinsame Definition aufgelöst werden. Prozessor-Abonnements, `has_annotation`, `find_annotations` und `annotation_info.matches_name(name)` verwenden diese Definitionsrichtlinie. `name()` und `raw_text()` behalten die Schreibweise aus dem Quellcode bei; `definition().name()` gibt den registrierten Namen zurück, und `definition().case_sensitive()` meldet die Richtlinie. Argumentnamen und Metadatenschlüssel bleiben weiterhin groß-/kleinschreibungsabhängig. Nicht registrierte Annotationen bleiben ebenfalls groß-/kleinschreibungsabhängig.

Die Regeln für ein führendes `@`-Präfix unterscheiden sich je nach Abfragemethode:

- `has_annotation(name)` akzeptiert ein optionales führendes `@`-Präfix (beispielsweise stimmen sowohl `has_annotation("@Note")` als auch `has_annotation("Note")` mit `@Note` überein).
- `find_annotations(name)` und `annotation_info.matches_name(name)` erfordern, dass die Abfrage der gespeicherten `@`-Präfixform entspricht: Für `@Note` (mit `@` gespeichert) passt `find_annotations("@Note")`, während `find_annotations("Note")` ein leeres Array zurückgibt. Bei `case_sensitive = false` passen `find_annotations("@guiwidget")` und `matches_name("@gUIwIDGET")` auf `@GuiWidget`, während `find_annotations("guiwidget")` ein leeres Array zurückgibt. Makroähnliche Annotationen, die ohne `@` registriert wurden (wie `guimeta(...)`), werden ohne `@` abgeglichen.

```VeroScript
@Note(text="example")
class Marked
{
};

int main()
{
	type<Marked> info = type<Marked>();
	assert(info.has_annotation("@Note"));
	assert(info.has_annotation("Note"));
	assert(len(info.find_annotations("@Note")) == 1);
	assert(len(info.find_annotations("Note")) == 0);
	return 0;
}
```

## Annotationen an Aufzählungsmitgliedern und Parametern

Annotationen lassen sich auch an Aufzählungsmitglieder (`@Display Ready`) sowie als Präfix-Annotationen an Parameter freier Funktionen, Methoden, Schnittstellen, Konstruktoren, Operatoren und generischer Deklarationen anhängen (`@Tag`, `@Tag()`, `@Tag(...)` oder `Tag(...)`).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md) · [en-US](../../en-US/language-basics/annotations.md) · [de-DE](annotations.md) · [es-ES](../../es-ES/language-basics/annotations.md) · [fr-FR](../../fr-FR/language-basics/annotations.md) · [it-IT](../../it-IT/language-basics/annotations.md) · [ja-JP](../../ja-JP/language-basics/annotations.md) · [ko-KR](../../ko-KR/language-basics/annotations.md) · [pt-BR](../../pt-BR/language-basics/annotations.md) · [ru-RU](../../ru-RU/language-basics/annotations.md) · [zh-CN](../../zh-CN/language-basics/annotations.md) · [zh-TW](../../zh-TW/language-basics/annotations.md)
