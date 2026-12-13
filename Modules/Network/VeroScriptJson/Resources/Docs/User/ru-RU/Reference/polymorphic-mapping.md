# Закрытое полиморфное отображение

Нативное отображение и отображение скриптов используют явно закрытую таблицу и внешний объект вида `{"kind":"cat","value":{"lives":9}}`. Имена обоих ключей настраиваются. `kind` — строка, `value` — ненулевой результат конвертера производного типа; внешний корень может быть `null`. Обёртка исключает коллизии с полями и допускает пользовательскую полезную нагрузку в виде строк или массивов. Зарегистрируйте от 1 до 256 конкретных вариантов с уникальными типами и тегами. Неизвестные фактические типы или теги, а также отсутствующая или `null`-нагрузка приводят к ошибке; откат к зарегистрированному базовому типу не выполняется.

C++: зарегистрируйте конвертер каждого производного типа, затем вызовите `TPolymorphicMapping<Base>.Add<Derived>(tag).Register`. `Base` должен быть полиморфным и может быть абстрактным; наследование должно быть открытым и однозначным, а производные типы — конкретными. Декодирование использует обычную фабрику и проверяет фактический тип. Четвёртый аргумент конструктора таблицы удерживает владельца (Owner) кода таблицы; второй аргумент `Add` удерживает владельца производного типа, покрывая RTTI, преобразование и уничтожение. Возвращаемые `shared_ptr` удерживают этих владельцев по обычным правилам отображения. Неудачная регистрация сохраняет старую таблицу; вызовы используют неизменяемые снимки; обратные вызовы диспетчеризации уничтожаются раньше владельцев.

`TryDecode<T>` возвращает `shared_ptr<T>`, владеющий вновь созданным объектом `T`. Декодирование ненулевого `Animal` напрямую выполняется через `TryDecode<Animal>`; допускающая `null` цель `shared_ptr<Animal>` даёт внешний `shared_ptr<shared_ptr<Animal>>`. Поля объекта типа `shared_ptr<Animal>` напрямую допускают `null`. Генерируйте Schema для фактического целевого типа.

Скрипты: `JsonPolymorphic(base, discriminator, payload, variants)` помечает нешаблонный класс таблицы и генерирует типизированные статические методы `create`/`encode`/`decode`/`schema`. Регистрируйте варианты через `cat="Cat"` или `dog=(type="Dog",tag="good-dog")`; расширенные теги допускают Unicode. Таблицы могут быть классами модуля, пространства имён, локальными или вложенными классами при условии, что они не объявляют параметров шаблона (типов или значений) и не захватывают параметры окружающих шаблонов. Базовые типы и варианты могут быть закрытыми обобщениями и подчиняются обычным проверкам доступа. Имена типов разрешаются в области видимости таблицы, псевдонимы — в объявляющем их модуле с учётом импортируемой и реэкспортируемой видимости. Используйте `custom_converter<Base,Table>`, если `Base` нельзя изменить; `JsonConverter`/`JsonFactory` на `Base` заставляют обычный `converter<Base>` использовать таблицу. Экспортированные таблицы и типы могут пересекать границы модулей и библиотек `.vslib`, собранных процессором; обычные библиотеки не получают методы автоматически.

Входная и выходная Schema использует `oneOf` и схемы производных типов с `$defs` для рекурсии. Только `ignore_unknown` на входе разрешает лишние ключи обёртки; вывод всегда их отклоняет. Ошибки сохраняют экранированные указатели JSON Pointer для дискриминатора, полезной нагрузки и полей производного типа. При сбое выходное значение не изменяется; бюджеты, отмена и обнаружение циклов разделяют контекст. Внешние побочные эффекты фабрик и конвертеров не откатываются. Разделяемые графы сериализуются повторением значений; циклы сообщают `Cycle`.

```json
{"kind":"cat","value":{"lives":9}}
```

```cpp
TObjectMapping<Cat> cat("cat");
cat.Field("lives", &Cat::Lives);
cat.Register(registry, error);
TObjectMapping<Dog> dog("dog");
dog.Field("name", &Dog::Name);
dog.Register(registry, error);
TPolymorphicMapping<Animal> animals("animal");
animals.Add<Cat>("cat").Add<Dog>("dog");
animals.Register(registry, error);
std::shared_ptr<Animal> source = std::make_shared<Cat>();
TryEncode(source, value, error, registry);
std::shared_ptr<Animal> result;
TryDecode(value, result, error, registry);
```

```VeroScript
@JsonConverter(type="AnimalJson")
@JsonFactory(type="AnimalJson")
class Animal
{
public:
	virtual string voice() = 0;
};
class Cat : public Animal
{
public:
	string voice() override
	{
		return "cat";
	}

	int lives = 9;
};
class Dog : public Animal
{
public:
	string voice() override
	{
		return "dog";
	}
};
@JsonPolymorphic(base="Animal", discriminator="kind", payload="value",
	variants=(cat="Cat", dog=(type="Dog",tag="good-dog")))
class AnimalJson
{
};

Animal source=Cat();
VS::Json::value data=VS::Json::converter<Animal>::write(source);
Animal copy=VS::Json::converter<Animal>::read(data);
```

Полный запускаемый пример см. в [polymorphic.vs](../../../../Examples/polymorphic.vs).

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/polymorphic-mapping.md) · [de-DE](../../de-DE/Reference/polymorphic-mapping.md) · [es-ES](../../es-ES/Reference/polymorphic-mapping.md) · [fr-FR](../../fr-FR/Reference/polymorphic-mapping.md) · [it-IT](../../it-IT/Reference/polymorphic-mapping.md) · [ja-JP](../../ja-JP/Reference/polymorphic-mapping.md) · [ko-KR](../../ko-KR/Reference/polymorphic-mapping.md) · [pt-BR](../../pt-BR/Reference/polymorphic-mapping.md) · [ru-RU](polymorphic-mapping.md) · [zh-CN](../../zh-CN/Reference/polymorphic-mapping.md) · [zh-TW](../../zh-TW/Reference/polymorphic-mapping.md)
