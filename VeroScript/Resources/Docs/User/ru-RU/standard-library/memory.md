# Управляемые байтовые буферы — std::memory

Импортируйте `memory.vs` или `core.vs` и используйте квалифицированные имена `std::memory`. Используйте буферы для двоичных данных, представления (`view`) — для ограниченной части буфера, а `clone` — когда требуется независимая копия.

## Буферы и представления

Присваивание буфера разделяет его байты, а не копирует их. Представление (`view`) удерживает владельца живым и охватывает фиксированное смещение и длину. `readonly_view` запрещает запись через это представление. Пустое представление по умолчанию допустимо. Изменение размера или ёмкости навсегда аннулирует существующие представления, даже если буфер позже вернётся к прежнему размеру. После структурного изменения создавайте представления заново. Операции `resize` или `reserve`, не меняющие состояние, сохраняют представления; завершившаяся ошибкой операция сохраняет состояние буфера. Вновь открытые байты заполняются нулями.

## Байтовые операции

Смещения и количества имеют неотрицательный тип `int64` и должны помещаться в выбранную область. Операции нулевой длины всё равно проверяют область, границы и разрешение на запись. `copy` корректно обрабатывает перекрывающиеся диапазоны. `read<T>` и `write<T>` принимают знаковые и беззнаковые целые числа фиксированной разрядности 8/16/32/64 бит, их псевдонимы, `float` и `double`; порядок байтов по умолчанию — `little`. Невыровненные смещения поддерживаются. `from_array` копирует `array<uint8>` (также записываемый как `array<unsigned char>`); `to_array` возвращает независимый снимок байтов.

## Справочник API

Следующий блок описывает сигнатуры. `region`, `object`, `value`, `source` и `destination` обозначают совместимые аргументы; это не законченный скрипт.

```text
bool std::memory::native_addresses_available();
uint64 std::memory::address_of(&value);
uint64 std::memory::object_id(object);
uint64 std::memory::object_address(object);
uint64 std::memory::data_address(region);
void std::memory::copy(destination, int64 offset, source, int64 source_offset, int64 count);
void std::memory::fill(destination, int64 offset, int64 count, uint8 value);
bool std::memory::equal(left, int64 offset, right, int64 right_offset, int64 count);
std::memory::buffer std::memory::clone(region);
std::memory::buffer std::memory::from_array(array<uint8> bytes);
array<uint8> std::memory::to_array(region);
T std::memory::read<T>(region, int64 offset, std::memory::byte_order order = std::memory::byte_order::little);
void std::memory::write<T>(region, int64 offset, T value, std::memory::byte_order order = std::memory::byte_order::little);
```

| Тип | Члены |
| --- | --- |
| `buffer` | `new buffer()`, `new buffer(int64 size)`, `size()`, `capacity()`, `get(int64 offset)`, `set(int64 offset, uint8 value)`, `resize(int64 size)`, `reserve(int64 capacity)`, `slice(int64 offset, int64 count)`, `readonly_slice(int64 offset, int64 count)` |
| `view` | `view()`, `size()`, `get`, `set`, `slice`, `readonly_slice` |
| `readonly_view` | `readonly_view()`, `size()`, `get`, `slice` → `readonly_view` |
| `byte_order` | `little = 0`, `big = 1` |

## Запросы и разрешения

`object_id` возвращает стабильный идентификатор `uint64` для живого разделяемого объекта в пределах одного экземпляра среды выполнения: классов, поддерживаемых классов хоста, разделяемых контейнеров, каналов, функций и буферов. Нулевой разделяемый дескриптор возвращает `0`. Скаляры, строки, структуры, представления и слабые дескрипторы не поддерживаются. Идентификатор не удерживает объект живым и не является постоянным или межэкземплярным идентификатором.

`address_of(&value)` возвращает конечное расположение хранения существующей ссылочной цели, а не адрес её числовой полезной нагрузки. Геттеры и результаты, возвращаемые по значению, не могут предоставить такую цель. `object_address` возвращает адрес разделяемого объекта, а `data_address` — адрес байтов области. Эти временные числа нельзя разыменовывать в скрипте или сохранять как долговечные идентификаторы. Сначала проверяйте `native_addresses_available()`: политика хоста может запрещать доступ к адресам, а WebAssembly не предоставляет нативных адресов. Идентификаторы объектов и ограниченные байтовые операции при этом остаются доступными.

## Ограничения и сбои

Хост задаёт квоты на размер одного буфера и на общий объём удерживаемых байтов. Отклонённое выделение памяти или структурное изменение сохраняет прежний буфер. Массовые операции записи могут быть прерваны отменой, лимитом времени или лимитом инструкций; уже выполненная часть записи остаётся видимой. Представления могут завершиться с ошибкой истёкшей области; запись через представления только для чтения завершается ошибкой; конфликты с арендой хоста сообщают `Busy`. Для сохранения состояния копируйте снимок байтов: стандартные снимки объектов не сериализуют дескрипторы областей памяти. Области памяти нельзя передавать через захваты задач, аргументы, результаты или каналы.

## Выполнение и API хоста

Используйте выполнение в режиме VM или Mixed. Автономный AOT для C++, C# и Python отклоняет фактическое использование операций или типов памяти; неиспользуемый импорт разрешён. Мобильные интеграции остаются экспериментальными и по умолчанию запрещают нативные адреса. В приостановленном отладчике можно просматривать метаданные области, но произвольное чтение и запись памяти через DAP недоступны.

## Пример

```VeroScript
import "memory.vs";

int main()
{
	int value = 42;
	int& alias = value;
	if (std::memory::native_addresses_available())
	{
		assert(std::memory::address_of(&value) == std::memory::address_of(&alias));
	}

	auto bytes = new std::memory::buffer(8);
	auto sharedBytes = bytes;
	assert(std::memory::object_id(bytes) == std::memory::object_id(sharedBytes));
	std::memory::write<uint32>(bytes, 1, 0x01020304u, std::memory::byte_order::big);
	auto header = bytes.readonly_slice(1, 4);
	assert(header.get(0) == 1u);
	assert(std::memory::read<uint32>(header, 0, std::memory::byte_order::big) == 0x01020304u);
	std::memory::copy(bytes, 2, bytes, 1, 4);
	auto snapshot = std::memory::clone(bytes);
	assert(std::memory::object_id(bytes) != std::memory::object_id(snapshot));
	assert(std::memory::equal(bytes, 0, snapshot, 0, 8));
	bytes.resize(16); // header is now expired.
	assert(bytes.get(8) == 0u && snapshot.size() == 8);
	auto packet = std::memory::from_array(std::memory::to_array(snapshot));
	assert(std::memory::equal(packet, 0, snapshot, 0, 8));
	print("memory example passed");
	return 0;
}
```

[Пошаговое руководство](../../../../../../Resources/Docs/Tutorials/ru-RU/standard-library/20-managed-memory.md)

## Справочники для хостов

- [C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/embedding.md)
- [C#](../../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/memory.md)
- [Python](../../../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/memory.md)
- [Interop](../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md)
- [WebAssembly](../../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md)


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../../en-US/standard-library/memory.md) · [de-DE](../../de-DE/standard-library/memory.md) · [es-ES](../../es-ES/standard-library/memory.md) · [fr-FR](../../fr-FR/standard-library/memory.md) · [it-IT](../../it-IT/standard-library/memory.md) · [ja-JP](../../ja-JP/standard-library/memory.md) · [ko-KR](../../ko-KR/standard-library/memory.md) · [pt-BR](../../pt-BR/standard-library/memory.md) · [ru-RU](memory.md) · [zh-CN](../../zh-CN/standard-library/memory.md) · [zh-TW](../../zh-TW/standard-library/memory.md)
