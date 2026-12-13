# 07: Модули, импорты и препроцессор

Когда программа занимает более одного файла, модули организуют зависимости и публичные API. Препроцессор выбирает исходный код до компиляции. Это пособие начинается с закрытой реализации и экспортирует только ту функцию, которая нужна другим файлам.

## Шаг 1: создайте модуль

Создайте `math_utils.vs`:

```VeroScript
export int square(int value)
{
	return value * value;
}

int hidden_value()
{
	return 99;
}
```

`export` делает `square` частью публичных объявлений модуля. `hidden_value` остаётся закрытой для модуля и не является публичным API библиотеки.

Создайте `main.vs`:

```VeroScript
import "math_utils.vs";

int main()
{
	print(square(7));
	return 0;
}
```

Запустите оба файла из одного каталога:

```powershell
veroscript --check main.vs
veroscript main.vs
```

## Шаг 2: реэкспортируйте модуль

Создайте `facade.vs`:

```VeroScript
export import "math_utils.vs";
```

Теперь точка входа может импортировать только фасад:

```VeroScript
import "facade.vs";

int main()
{
	print(square(8));
	return 0;
}
```

Реэкспорт продолжает открывать объявления, экспортированные исходным модулем; он не делает `hidden_value` публичной.

## Шаг 3: добавьте условие времени компиляции

Препроцессор выбирает исходный код во время компиляции; для решений времени выполнения используйте обычные инструкции `if`:

```VeroScript
#define MESSAGE "development"

#ifdef RELEASE
#define MESSAGE "release"
#endif

int main()
{
	print(MESSAGE);
	return 0;
}
```

Определите `RELEASE` в командной строке:

```powershell
veroscript --check main.vs
veroscript -D RELEASE main.vs
```

Макросы раскрываются до компиляции. Избегайте давать макросам те же имена, что и функциям, и используйте настоящую функцию, когда логика становится существенной.

## Шаг 4: сгруппируйте объявления с помощью анонимного пространства имён

Анонимное пространство имён использует `namespace { ... }`. Оно группирует объявления без добавления дополнительной квалификации. В VeroScript оно прозрачно: оно не создаёт искусственного пространства имён и не обеспечивает внутреннего связывания в стиле C++.

```VeroScript
namespace
{
	int local_helper()
	{
		return 6;
	}
}

int main()
{
	print(local_helper());
	return 0;
}
```

Внутри именованного пространства имён члены сохраняют внешнее пространство имён:

```VeroScript
namespace Diagnostics
{
	namespace
	{
		int code()
		{
			return 200;
		}
	}
}

int main()
{
	print(Diagnostics::code());
	return 0;
}
```

Используйте `export` на отдельных объявлениях, когда другой модуль должен их видеть. Само анонимное пространство имён не экспортируется и само по себе не делает объявления закрытыми.

## Упражнения

1. Экспортируйте функцию `cube` и вызовите её из главного модуля.
2. Создайте фасад, который реэкспортирует как строковый модуль, так и ваш математический модуль.
3. Добавьте ветвь `#if`, выводящую дополнительную информацию в отладочной сборке.
4. Поместите вспомогательную функцию в анонимное пространство имён внутри именованного пространства имён и вызовите её через внешнюю квалификацию.

См. [Модули](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/modules.md), [Препроцессор](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/preprocessor.md) и [Пространства имён](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/namespaces.md). Поставляемые примеры: [`examples/reexport_main.vs`](../../../../../VeroScript/Resources/Scripts/examples/reexport_main.vs) и [`examples/preprocessor.vs`](../../../../../VeroScript/Resources/Scripts/examples/preprocessor.vs).

Далее: [Строки, файлы и пути](../standard-library/08-strings-files-and-paths.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/language/07-modules-and-preprocessor.md) · [de-DE](../../de-DE/language/07-modules-and-preprocessor.md) · [es-ES](../../es-ES/language/07-modules-and-preprocessor.md) · [fr-FR](../../fr-FR/language/07-modules-and-preprocessor.md) · [it-IT](../../it-IT/language/07-modules-and-preprocessor.md) · [ja-JP](../../ja-JP/language/07-modules-and-preprocessor.md) · [ko-KR](../../ko-KR/language/07-modules-and-preprocessor.md) · [pt-BR](../../pt-BR/language/07-modules-and-preprocessor.md) · [ru-RU](07-modules-and-preprocessor.md) · [zh-CN](../../zh-CN/language/07-modules-and-preprocessor.md) · [zh-TW](../../zh-TW/language/07-modules-and-preprocessor.md)
