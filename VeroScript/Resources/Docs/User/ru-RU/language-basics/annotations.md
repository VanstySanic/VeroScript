# Аннотации и метаданные исходного кода

Размещайте `@Name` или `@Name(arguments)` перед объявлением. Аннотация является описательными метаданными до тех пор, пока загруженное расширение не назначит ей поведение. Она не связана с контейнером значений `std::attribute<T>`.

Аргументы сохраняют флаги, скалярные виды, именованные значения и вложенные группы в порядке исходного кода, включая повторяющиеся имена. Они не являются произвольными исполняемыми выражениями. Используйте доступ по индексу, чтобы сохранить дубликаты; `find_annotations` следует зарегистрированной политике имён аннотаций; `find_arguments` использует точное сохранённое имя аргумента. Имена аннотаций включают `@`.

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

## Структурированная рефлексия

См. [Рефлексия — Структурированная рефлексия](reflection.md#reflection-metadata-contract).

[Рефлексия](reflection.md) · [Комментарии](comments.md) · [std::compiler](../standard-library/compiler.md)

## Сопоставление имён аннотаций

По умолчанию имена чувствительны к регистру. Расширение может установить `annotation_definition.case_sensitive = false` перед регистрацией, чтобы `@GuiWidget`, `@guiWidget`, `@guiwidget` и `@GUIWIDGET` разрешались в одно определение. Подписки процессоров, `has_annotation`, `find_annotations` и `annotation_info.matches_name(name)` используют эту политику определения. Методы `name()` и `raw_text()` сохраняют написание из исходного кода; `definition().name()` возвращает зарегистрированное имя, а `definition().case_sensitive()` сообщает политику. Имена аргументов и ключи метаданных остаются чувствительными к регистру. Незарегистрированные аннотации также остаются чувствительными к регистру.

Правила обработки ведущего префикса `@` различаются в зависимости от метода запроса:

- `has_annotation(name)` принимает необязательный ведущий префикс `@` (например, как `has_annotation("@Note")`, так и `has_annotation("Note")` соответствуют `@Note`).
- `find_annotations(name)` и `annotation_info.matches_name(name)` требуют, чтобы запрос совпадал с сохранённой формой префикса `@`: для `@Note` (сохранённой с `@`) вызов `find_annotations("@Note")` находит совпадение, тогда как `find_annotations("Note")` возвращает пустой массив. При `case_sensitive = false` вызовы `find_annotations("@guiwidget")` и `matches_name("@gUIwIDGET")` соответствуют `@GuiWidget`, тогда как `find_annotations("guiwidget")` возвращает пустой массив. Макроподобные аннотации, зарегистрированные без `@` (например, `guimeta(...)`), сопоставляются без `@`.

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

## Аннотации элементов перечислений и параметров

Аннотации также можно прикреплять к элементам перечислений (`@Display Ready`) и в качестве префиксных аннотаций к параметрам свободных функций, методов, интерфейсов, конструкторов, операторов и обобщённых объявлений (`@Tag`, `@Tag()`, `@Tag(...)` или `Tag(...)`).

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md) · [en-US](../../en-US/language-basics/annotations.md) · [de-DE](../../de-DE/language-basics/annotations.md) · [es-ES](../../es-ES/language-basics/annotations.md) · [fr-FR](../../fr-FR/language-basics/annotations.md) · [it-IT](../../it-IT/language-basics/annotations.md) · [ja-JP](../../ja-JP/language-basics/annotations.md) · [ko-KR](../../ko-KR/language-basics/annotations.md) · [pt-BR](../../pt-BR/language-basics/annotations.md) · [ru-RU](annotations.md) · [zh-CN](../../zh-CN/language-basics/annotations.md) · [zh-TW](../../zh-TW/language-basics/annotations.md)
