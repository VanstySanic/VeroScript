# Расширения компиляции скриптов

## Запросы объявлений

`context.declarations(target, module, owner)` фильтрует объявления по цели, идентификатору модуля и идентификатору владельца в их исходном порядке. Пустая строка модуля или владельца оставляет соответствующее измерение без ограничений. `context.has_top_level_function("::Example::run")` проверяет наличие функций верхнего уровня в текущем модуле. Обработчик может заменить тип, а затем добавить объявления, разрешённые на той же фазе, используя исходный идентификатор владельца.

<a id="source-extension-activation"></a>

Используйте расширение, предоставленное хостом или приложением, для обработки аннотаций или генерации объявлений до обычной проверки. Активируйте исходные расширения с помощью `import compiler` в начале входного файла после необязательных комментариев и предыдущих импортов компилятора. Обычный `import` не запускает регистрацию расширения.

## Описательное расширение

Сохраните первый файл как `notes.vs`, а второй — как `main.vs`. Это расширение только документирует `@Note`; оно не генерирует бизнес-логику.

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

Программа выведет `A descriptive annotation.` Стандартная библиотека среды выполнения должна включать `compiler.vs`. `core.vs` не реэкспортирует эту точку входа, предназначенную только для компиляции.

## Упакованные расширения и ограничения

`compiler-package` создаёт расширение `.vslib` без запуска регистрации. Чтобы использовать его, сохраните `consumer.vs` с той же бизнес-программой, но уберите `import compiler`, а затем явно выберите `notes.vslib`. Не активируйте исходную и упакованную копии одновременно.

```sh
veroscript compiler-package notes.vs notes.vslib
veroscript --backend=vm --compiler-extension notes.vslib consumer.vs
```

См. [Инструмент командной строки — Расширения компиляции скриптов](../../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md#cli-compiler-options).

```sh
veroscript --backend=vm --compiler-extension notes.vslib --compiler-config "note.text=Configured annotation." consumer.vs
```

```text
Configured annotation.
```

[Аннотации](../language-basics/annotations.md)

Общий бюджет расширений по умолчанию составляет 1 000 000 инструкций VM и 2 000 мс. Нулевое значение отключает соответствующий лимит; ограничения не прерывают блокирующий нативный обратный вызов.

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md) · [en-US](../../en-US/standard-library/compiler.md) · [de-DE](../../de-DE/standard-library/compiler.md) · [es-ES](../../es-ES/standard-library/compiler.md) · [fr-FR](../../fr-FR/standard-library/compiler.md) · [it-IT](../../it-IT/standard-library/compiler.md) · [ja-JP](../../ja-JP/standard-library/compiler.md) · [ko-KR](../../ko-KR/standard-library/compiler.md) · [pt-BR](../../pt-BR/standard-library/compiler.md) · [ru-RU](compiler.md) · [zh-CN](../../zh-CN/standard-library/compiler.md) · [zh-TW](../../zh-TW/standard-library/compiler.md)
