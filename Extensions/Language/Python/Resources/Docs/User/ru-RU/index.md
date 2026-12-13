# Python SDK

`VeroScriptPython` — это адаптер CPython для VeroScript Interop ABI. Он позволяет
приложению на Python загружать и выполнять VeroScript, вызывать функции скрипта,
предоставлять типизированные обратные вызовы и классы Python, инспектировать метаданные
и работать с пакетами и значениями без использования закрытых типов среды выполнения
C++.

Пакет поддерживает выполнение VM, Mixed и JIT; структурированную диагностику;
типизированные скалярные и контейнерные значения; функции и классы хоста; наложения
исходного кода; горячую перезагрузку; политику и статистику JIT; рефлексию; операции с
пакетами; удерживаемые вызываемые объекты; внешнюю сериализацию; события мутаций и
локализацию.

## Установка и граница среды выполнения

Установите опубликованный пакет wheel командой:

```text
python -m pip install veroscript
```

Расширение требует точного совпадения нативного Interop ABI: `0x00000102` (0.1.2). Несовпадение вызывает `ImportError` при импорте `veroscript`. Храните нативные библиотеки из wheel вместе; не заменяйте его библиотеку Interop библиотекой из другого выпуска. После успешного импорта `veroscript.ABI_VERSION` сообщает версию ABI, а `veroscript.RUNTIME_VERSION` сообщает версию среды выполнения.

Пакет wheel содержит расширение Python, согласованную библиотеку Interop, каталоги
среды выполнения, информацию о типах и файлы стандартной библиотеки. Среда выполнения
Python предоставляется хостовым приложением. Нативное расширение привязано к минорной
версии CPython, поэтому устанавливайте wheel, соответствующий запущенной версии Python
и архитектуре.

Пакет типизирован: в него включены `py.typed` и нативный контракт `_veroscript.pyi` для
статических проверщиков типов. Обратные вызовы хоста на Python повторно захватывают GIL;
исключения обратных вызовов сообщаются как `CallbackError`, а не раскручиваются через
C ABI.

Опубликованные wheel поддерживают стандартный CPython 3.11–3.15 с включённым GIL; отладочные и free-threaded интерпретаторы не поддерживаются. Выбирайте wheel, соответствующий вашей операционной системе, архитектуре процесса и минорной версии CPython. Пакеты wheel для Linux сохраняют свою нативную платформенную совместимость; не предполагайте, что wheel, собранный на другом дистрибутиве Linux, будет работать на вашем.

Нативный модуль в архиве или установщике Python SDK соответствует только той минорной версии CPython, которая использовалась для этого пакета. Чтобы использовать другую поддерживаемую минорную версию, установите соответствующий ей wheel в окружение этого интерпретатора.

## Минимальное выполнение

```Python
from veroscript import Backend, Session

source = """
int main(string[] args)
{
	print("arguments={}", len(args));
	return 0;
}
"""

with Session(backend=Backend.MIXED, script_args=("one", "two")) as session:
	result = session.load_source(source, "main.vs")
	if not result.success:
		raise RuntimeError(result.diagnostics)
	result = session.run()
	if not result.success:
		raise RuntimeError(result.diagnostics)
```

## Карта документации

- [Сеансы и выполнение](session.md): конфигурация, загрузка, вызовы, результаты, бэкенды, политика JIT, горячая перезагрузка и многопоточность.
- [Значения и контейнеры](values.md): скалярные значения, типизированные контейнеры, каналы, владение и удерживаемые вызываемые объекты.
- [Привязки хоста](host-bindings.md): типизированные функции, декораторы, классы Python, обратные вызовы и обработка мутаций.
- [Пакеты, рефлексия и локализация](packages.md): пакеты, метаданные, рефлексия, сериализация, ссылки и языковые каталоги.
- [Python AOT](aot.md): автономная генерация Python, пакеты исходного кода, поддерживаемая семантика и намеренные исключения.
- [Фронтенд Python](frontend.md): статический анализ типизированного Python и AST объявлений.
- [Python BindGen](bindgen.md): преобразование типизированных объявлений Python в Binding Catalog v1 и артефакты проекта.
- [Транспилятор Python](transpiler.md): строгое преобразование исходного кода типизированного Python в проверенный VeroScript.

Справочник языка остаётся источником истины по синтаксису и семантике VeroScript. Этот
модуль документирует границу Python и не превращает синтаксис Python в синтаксис
VeroScript.

[Python на Android и iOS](mobile.md)

## Управляемая память

API хоста: `session.memory` / `current_memory()` / `set_memory_limits`. См. справочник [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/memory.md) по вопросам владения, квот, срока действия представлений и аренд.

- [Управляемая память со стороны хоста](memory.md)

## variant

См. [Interop SDK — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#exported-value-lifetime).

```python
from veroscript import Session, Value
with Session() as session:
	payload = Value(42, kind="int32")
	box = session.variant("int", payload)
	assert box.variant_has_value()
	assert box.variant_type_name() == "int"
	extracted = box.variant_get()
	assert extracted.value == 42
```

Загружайте приложение с помощью `Session.load_application(absolute_path, options=...)` и проверяйте результат перед вызовом `run()`. Пути в параметрах хоста должны быть абсолютными. Следуйте [контракту загрузки приложений](../../../../../../../VeroScriptApplication/Resources/Docs/User/ru-RU/index.md) для настройки окружения, подписей и доверия.

<!-- docs-navigation -->

---

[Документация пользователя](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
