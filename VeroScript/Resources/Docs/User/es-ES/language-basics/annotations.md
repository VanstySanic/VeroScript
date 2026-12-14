# Anotaciones y metadatos del código fuente

Coloca `@Name` o `@Name(arguments)` antes de una declaración. Una anotación es un metadato descriptivo hasta que una extensión cargada le asigna comportamiento. Es independiente del contenedor de valores `std::attribute<T>`.

Los argumentos conservan indicadores, tipos escalares, valores con nombre y grupos anidados en el orden del código fuente, incluidos los nombres repetidos. No son expresiones ejecutables arbitrarias. Utiliza acceso indexado para preservar los duplicados; `find_annotations` sigue la política de nombres de anotación registrada; `find_arguments` utiliza el nombre exacto del argumento almacenado. Los nombres de anotación incluyen `@`.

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

## Reflexión estructurada

Consulta [Reflexión — Reflexión estructurada](reflection.md#reflection-metadata-contract).

[Reflexión](reflection.md) · [Comentarios](comments.md) · [std::compiler](../standard-library/compiler.md)

## Coincidencia de nombres de anotación

Los nombres distinguen entre mayúsculas y minúsculas de forma predeterminada. Una extensión puede establecer `annotation_definition.case_sensitive = false` antes del registro para hacer que `@GuiWidget`, `@guiWidget`, `@guiwidget` y `@GUIWIDGET` se resuelvan a una única definición. Las suscripciones de procesador, `has_annotation`, `find_annotations` y `annotation_info.matches_name(name)` utilizan esa política de definición. `name()` y `raw_text()` conservan la escritura original del código fuente; `definition().name()` devuelve el nombre registrado y `definition().case_sensitive()` informa la política. Los nombres de argumentos y las claves de metadatos siguen distinguiendo entre mayúsculas y minúsculas. Las anotaciones no registradas siguen distinguiendo entre mayúsculas y minúsculas.

Los límites del prefijo inicial `@` difieren según el método de consulta:

- `has_annotation(name)` acepta un prefijo inicial `@` opcional (por ejemplo, tanto `has_annotation("@Note")` como `has_annotation("Note")` coinciden con `@Note`).
- `find_annotations(name)` y `annotation_info.matches_name(name)` requieren que la consulta coincida con la forma del prefijo `@` almacenada: para `@Note` (almacenado con `@`), `find_annotations("@Note")` coincide mientras que `find_annotations("Note")` devuelve un arreglo vacío. Bajo `case_sensitive = false`, `find_annotations("@guiwidget")` y `matches_name("@gUIwIDGET")` coinciden con `@GuiWidget`, mientras que `find_annotations("guiwidget")` devuelve un arreglo vacío. Las anotaciones de estilo macro registradas sin `@` (como `guimeta(...)`) se buscan sin `@`.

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

## Anotaciones en miembros de enumeración y parámetros

Las anotaciones también se adjuntan a miembros de enumeración (`@Display Ready`) y como anotaciones prefijo en parámetros de funciones libres, métodos, interfaces, constructores, operadores y declaraciones genéricas (`@Tag`, `@Tag()`, `@Tag(...)` o `Tag(...)`).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md) · [en-US](../../en-US/language-basics/annotations.md) · [de-DE](../../de-DE/language-basics/annotations.md) · [es-ES](annotations.md) · [fr-FR](../../fr-FR/language-basics/annotations.md) · [it-IT](../../it-IT/language-basics/annotations.md) · [ja-JP](../../ja-JP/language-basics/annotations.md) · [ko-KR](../../ko-KR/language-basics/annotations.md) · [pt-BR](../../pt-BR/language-basics/annotations.md) · [ru-RU](../../ru-RU/language-basics/annotations.md) · [zh-CN](../../zh-CN/language-basics/annotations.md) · [zh-TW](../../zh-TW/language-basics/annotations.md)
