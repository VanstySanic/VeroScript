# 10: Сборка пакетов и распространение приложения

Когда скрипт становится поставляемой программой, упакуйте его как приложение или библиотеку. `.vsapp` предназначен для запуска, а `.vslib` — для импорта из другого скрипта.

## Шаг 1: создайте библиотечный модуль

Создайте `package_library.vs`:

```VeroScript
export enum class OperationKind
{
	Add
};

export int calculate(int left, int right)
{
	return left + right;
}
```

Только экспортируемые объявления становятся частью API библиотеки. Соберите и проверьте библиотеку:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
veroscript package inspect DemoLibrary.vslib
```

## Шаг 2: создайте точку входа приложения

Создайте `package_app.vs`:

```VeroScript
#ifdef VERO_USE_BINARY_PACKAGE
import "DemoLibrary.vslib";
#else
import "package_library.vs";
#endif

int main()
{
	print(calculate(20, 22));
	return 0;
}
```

Соберите и запустите приложение:

```powershell
veroscript -D VERO_USE_BINARY_PACKAGE --emit-package DemoApp.vsapp package_app.vs
veroscript package inspect DemoApp.vsapp
veroscript DemoApp.vsapp
```

Последняя команда выводит `42`. Если вы переключаете версии среды выполнения, пересоберите `DemoLibrary.vslib` и `DemoApp.vsapp` выбранной средой выполнения перед повторным запуском приложения.

Пакет приложения содержит точку входа и зависимости, поэтому исходный библиотечный пакет не обязан находиться рядом во время выполнения. `package_app.vs` по умолчанию импортирует исходный модуль; `-D VERO_USE_BINARY_PACKAGE` переключает его на сгенерированный `DemoLibrary.vslib`, который, следовательно, должен быть доступен при компиляции приложения.

## Шаг 3: проверьте публичную границу

Неэкспортированную функцию можно использовать внутри исходного кода самой библиотеки, но зависимые скрипты не могут её вызывать. Перед публикацией пакета проверьте:

1. Экспортированы только нужные типы и функции.
2. Типы параметров, типы возвращаемых значений и значения перечислений стабильны.
3. Версия пакета совместима с целевой средой выполнения и привязками.
4. Для сгенерированных файлов выполнена команда `package inspect`.

Поставляемые примеры включают полный рабочий процесс с пакетами в [`examples/package/README.md`](../../../../../VeroScript/Resources/Scripts/examples/package/README.md), [`package_library.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_library.vs) и [`package_app.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_app.vs).

## Упражнения

1. Добавьте экспортируемую функцию `subtract`.
2. Удалите `export` и посмотрите на ошибку компиляции приложения.
3. Задайте версию пакета и зафиксируйте точную команду сборки, используемую для выпуска.

См. [Пакеты и распространение](../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/packages.md). Далее: [Отладка и генерация AOT](11-debugging-and-aot.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/10-packages-and-distribution.md) · [de-DE](../../de-DE/toolchain/10-packages-and-distribution.md) · [es-ES](../../es-ES/toolchain/10-packages-and-distribution.md) · [fr-FR](../../fr-FR/toolchain/10-packages-and-distribution.md) · [it-IT](../../it-IT/toolchain/10-packages-and-distribution.md) · [ja-JP](../../ja-JP/toolchain/10-packages-and-distribution.md) · [ko-KR](../../ko-KR/toolchain/10-packages-and-distribution.md) · [pt-BR](../../pt-BR/toolchain/10-packages-and-distribution.md) · [ru-RU](10-packages-and-distribution.md) · [zh-CN](../../zh-CN/toolchain/10-packages-and-distribution.md) · [zh-TW](../../zh-TW/toolchain/10-packages-and-distribution.md)
