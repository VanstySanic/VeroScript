# Псевдонимы типов и специальные объявления

VeroScript поддерживает псевдонимы типов и использует `= default` или `= delete`, чтобы явно задавать состояние конструкторов, деструкторов, методов, операторов и свободных функций.

## Псевдонимы типов

Используйте `using`, чтобы дать существующему типу другое имя:

```VeroScript
using Ints = array<int>;
using Scores = map<string, int>;

Ints values = Ints{1, 2, 3};
Scores scores = Scores();
```

Для псевдонимов типов также поддерживается `typedef`:

```VeroScript
typedef array<string> Names;
Names names = Names();
```

Псевдоним типа не создаёт новый тип времени выполнения. Псевдоним можно объявить в области видимости модуля или в локальном блоке; локальный псевдоним виден только в своей области видимости.

## Экспорт псевдонимов

Используйте `export using` или `export typedef` в области видимости модуля, в том числе внутри пространства имён. `export using` использует запись `Alias = Type`, а `export typedef` — запись `Type Alias`. Обычный псевдоним остаётся приватным для своего модуля; локальный псевдоним остаётся локальным. Импортирующие модули могут использовать экспортированный псевдоним с квалификацией его пространства имён. `export import` пересылает экспортированные псевдонимы, не раскрывая приватные. `using namespace` влияет на поиск имён только в содержащем его модуле/области видимости; `export using namespace` отклоняется.

Сохраните это как `aliases.vs`:

```VeroScript
namespace Measures
{
	export using Count = int;
	export typedef string Label;
	using InternalCount = int;
}
```

```VeroScript
import "aliases.vs";

int main()
{
	Measures::Count count = 42;
	Measures::Label label = "total";
	print(count);
	return 0;
}
```

Сохраните использующий модуль как `main.vs` и выполните `veroscript main.vs`; он выведет `42`. Вместо этого можно импортировать фасад, содержащий `export import "aliases.vs";`. Чтобы распространять бинарную библиотеку, выполните `veroscript --emit-package aliases.vslib aliases.vs`, а затем измените импорт в использующем модуле на `"aliases.vslib"`.

## Объявления с реализацией по умолчанию (`= default`)

Конструктор или деструктор может использовать `= default` для запроса реализации, генерируемой компилятором:

```VeroScript
struct Token
{
	int value = 7;

	Token() = default;
	~Token() = default;
};
```

Конструирование по умолчанию объединяет значения полей по умолчанию с обычными правилами конструирования по умолчанию для типа. Запись `= default` делает намерение использовать сгенерированную реализацию явным и сохраняет объявление видимым в интерфейсе типа.

## Удалённые объявления (`= delete`)

Используйте `= delete`, чтобы сохранить сигнатуру, но явно запретить данную форму вызова:

```VeroScript
struct Token
{
	Token() = default;
	Token(string text) = delete;

	int read() const
	{
		return 7;
	}
	int read(string mode) const = delete;
};
```

Вызов удалённого конструктора, метода, оператора или функции вызывает диагностическую ошибку компиляции. Удалённые объявления полезны для отклонения нежелательных неявных вызовов или некорректных перегрузок; они не создают пустую функцию времени выполнения.

`= default` и `= delete` являются частью объявления и не могут сочетаться с телом функции. Виртуальные функции и слоты интерфейсов по-прежнему должны удовлетворять правилам наследования и реализации.

## Обобщённые псевдонимы типов (0.5.1)

Начиная с версии 0.5.1, `typedef` использует C-подобную запись `typedef Type Alias;` (устаревшая форма `typedef Alias = Type;` выдаёт диагностическое сообщение о миграции). И `using`, и `typedef` поддерживают обобщённые псевдонимы типов на уровне модуля и пространства имён (`template<typename T> using Boxed = shared<T>;` или `template<typename T> typedef array<T> List;`), включая аргументы типа по умолчанию, вывод аргументов, проверку рекурсии и экспорт в `.vslib`.

## Спецификаторы типа выражений (`decltype`)

`decltype(expr)` можно использовать везде, где ожидается имя типа, включая объявления переменных, хвостовые возвращаемые типы и нессылочные псевдонимы типов. Его операнд не вычисляется (побочные эффекты не выполняются), а заключение lvalue-выражения в дополнительные скобки (`decltype((x))`) даёт ссылочный тип (`T&` или `const T&`). Обычные псевдонимы типов по-прежнему не допускают голых ссылочных типов; когда требуется снять ссылку, используйте `std::traits::remove_reference_t<decltype((x))>`.

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/language-basics/declarations.md) · [de-DE](../../de-DE/language-basics/declarations.md) · [es-ES](../../es-ES/language-basics/declarations.md) · [fr-FR](../../fr-FR/language-basics/declarations.md) · [it-IT](../../it-IT/language-basics/declarations.md) · [ja-JP](../../ja-JP/language-basics/declarations.md) · [ko-KR](../../ko-KR/language-basics/declarations.md) · [pt-BR](../../pt-BR/language-basics/declarations.md) · [ru-RU](declarations.md) · [zh-CN](../../zh-CN/language-basics/declarations.md) · [zh-TW](../../zh-TW/language-basics/declarations.md)
