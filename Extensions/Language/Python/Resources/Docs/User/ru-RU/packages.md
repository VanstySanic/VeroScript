# Пакеты, рефлексия и локализация Python

## Пакеты

См. [Interop SDK — Пакеты и горячая перезагрузка](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#package-container-format).

`Package.from_file(path)` разбирает пакет с диска, а `package_kind` определяет,
является ли он пакетом приложения или библиотеки. Свойство `canonical_signed_bytes`
возвращает точную каноническую последовательность байтов, к которой должна
применяться подпись издателя. Сеанс может загружать, перезагружать или собирать пакеты
через `load_package`, `reload_package` и `build_package_file`.

Разобранный `Package` представляет собой неизменяемый снимок. Создайте новый объект,
чтобы прочитать другие байты; повторный вызов `__init__` вызывает `veroscript.Error`.

`Session.build_package_file` возвращает байты пакета и `RunResult`:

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

`PackageKind.APPLICATION` создаёт исполняемый пакет приложения; `PackageKind.LIBRARY`
создаёт библиотечный пакет. Разобранный пакет владеет своим нативным дескриптором и
может пережить сеанс, создавший его байты. Разбор пакета проверяет структуру
контейнера, но не подлинность издателя. Проверяйте подпись издателя по каноническим
подписанным байтам пакета перед загрузкой недоверенных данных.

## Рефлексия и метаданные привязок

`session.reflection()` возвращает JSON рефлексии среды выполнения, декодированный в
отображения Python. `session.bindings()` возвращает метаданные зарегистрированных
привязок хоста. Эти объекты описывают объявления и метаданные инструментов; они не
являются реализацией соответствующих типов во время выполнения.

Наложения исходного кода полезны при работе с рефлексией и редакторами:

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

## Ссылки на объекты

`enumerate_object_references(instance)` принимает `Value` объекта скрипта и должна вызываться в потоке-создателе сеанса, пока сеанс простаивает. Она возвращает кортеж записей `ExternalReference`. Каждое поле `kind` имеет значение `ExternalReferenceKind.SCRIPT_OBJECT` или `ExternalReferenceKind.HOST_OBJECT`; каждое `value` владеет клонированной обёрткой `Value`. Это копирует ссылку с сохранением идентичности объекта, а не граф объектов. Кортеж и его значения можно сохранять после перечисления — они не являются заимствованными представлениями обратных вызовов. Обычные правила значений, сеанса, освобождения и потоков продолжают действовать.

## Локализация диагностики

```Python
from veroscript import available_languages, get_language, set_language

print(available_languages())
set_language("zh-CN")
print(get_language())
```

Выбор языка действует на уровне всего процесса. Диагностика среды выполнения использует
выбранный каталог и откатывается к авторитетному английскому тексту, если каталог или
перевод отсутствуют. Используйте `merge_catalog_directory(directory,
override_existing=False)`, чтобы добавить каталоги приложения без замены дерева
каталогов среды выполнения.

## Совместимость и производительность

`ABI_VERSION`, `RUNTIME_VERSION` и `CAPABILITIES` идентифицируют загруженную нативную
среду выполнения. Проверяйте возможности перед использованием опциональных функций,
таких как пакеты, рефлексия, контейнерные значения, диагностика JIT, горячая
перезагрузка или контроль выполнения. Контроль выполнения охватывает кооперативные
лимиты инструкций/времени, отмену и политику возможностей стандартной библиотеки.

Статистика JIT предоставляет счётчики компиляции, диспетчеризации, откатов, бюджетов и
быстрых путей. Счётчик `direct_native_calls` фиксирует вызовы JIT в пределах поколения,
достигшие другой нативной точки входа без прохождения через мост значений ВМ. Эти
значения служат диагностическими данными для конкретного сеанса, а не обещанием
фиксированного ускорения. Для замеров используйте обычный запуск, репрезентативную
нагрузку, фиксированный бэкенд и входные данные, а также контролируемый прогрев.

<!-- docs-navigation -->

---

[Документация пользователя](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
