# Comentarios

Los comentarios añaden notas a un archivo fuente. VeroScript admite comentarios de una sola línea y comentarios de bloque.

## Comentarios de una sola línea

Un comentario de una sola línea comienza con `//` y termina al final de la línea actual:

```VeroScript
// Explain the purpose of the variable below.
int retry_count = 3;

int value = 1; // A comment may follow a statement.
```

## Comentarios de bloque

Un comentario de bloque comienza con `/*` y termina con `*/`. Puede abarcar varias líneas:

```VeroScript
/*
	This note applies to the following code block.
*/
int result = 0;
```

Los comentarios no son sentencias ejecutables. Un comentario de bloque sin cerrar es un error léxico. El anfitrión puede conservar todos los comentarios, solo los comentarios de documentación o ningún comentario; por lo tanto, los metadatos del código fuente pueden exponer comentarios y documentación. Las extensiones de compilación activadas pueden utilizar los metadatos conservados al generar código. Los metadatos de anotación son independientes de la retención de comentarios.

## Documentación del código fuente para herramientas de edición

La información emergente de las herramientas (hover) lee los comentarios contiguos inmediatamente anteriores a una declaración del código fuente. Los elementos de autocompletado de macros del preprocesador definidas en el código fuente también pueden llevar sus comentarios precedentes; la documentación de autocompletado del anfitrión proviene de los metadatos de enlace. Utiliza `//` (incluido `///`) o un bloque `/* ... */`, sin ninguna línea en blanco entre el comentario y la declaración. Esta es una convención de las herramientas; para el compilador, los comentarios siguen siendo comentarios léxicos ordinarios.

`@param name text` documenta un parámetro. `@return text` y `@returns text` documentan el valor de retorno. La información emergente muestra estas etiquetas con rótulos tomados del catálogo de idioma activo. Las etiquetas desconocidas permanecen visibles como texto de comentario ordinario. La documentación de autocompletado de macros conserva el texto del comentario tal como está escrito.

```VeroScript
// Adds two integers.
// @param left First addend.
// @param right Second addend.
// @return The sum.
int Add(int left, int right)
{
	return left + right;
}
```

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/comments.md) · [de-DE](../../de-DE/language-basics/comments.md) · [es-ES](comments.md) · [fr-FR](../../fr-FR/language-basics/comments.md) · [it-IT](../../it-IT/language-basics/comments.md) · [ja-JP](../../ja-JP/language-basics/comments.md) · [ko-KR](../../ko-KR/language-basics/comments.md) · [pt-BR](../../pt-BR/language-basics/comments.md) · [ru-RU](../../ru-RU/language-basics/comments.md) · [zh-CN](../../zh-CN/language-basics/comments.md) · [zh-TW](../../zh-TW/language-basics/comments.md)
