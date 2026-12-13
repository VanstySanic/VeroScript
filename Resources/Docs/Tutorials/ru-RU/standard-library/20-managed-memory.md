# 20: Чтение и копирование бинарного пакета

Вы запишете четырёхбайтовое значение, проверите его через представление только для чтения и сохраните независимый снимок, пока исходный буфер увеличивается. Установите среду выполнения со стандартной библиотекой и выберите VM или Mixed; автономный AOT из исходников не поддерживает эту возможность.

## 1. Сохраните программу

Сохраните следующий код как `memory-packet.vs`. Выделите восемь обнулённых байтов. Запишите значение по смещению 1 в порядке байтов big-endian, чтобы первый байт четырёхбайтового заголовка был равен 1.

```VeroScript
import "memory.vs";

int main()
{
	auto packet = new std::memory::buffer(8);
	std::memory::write<uint32>(packet, 1, 0x01020304u, std::memory::byte_order::big);
	auto header = packet.readonly_slice(1, 4);
	print(header.get(0));
	assert(std::memory::read<uint32>(header, 0, std::memory::byte_order::big) == 0x01020304u);
	auto snapshot = std::memory::clone(packet);
	packet.resize(16);
	print(snapshot.size());
	print(packet.size());
	return 0;
}
```

## 2. Проверьте и запустите

```powershell
veroscript --backend=vm --check memory-packet.vs
veroscript --backend=vm memory-packet.vs
```

```text
1
8
16
```

Программа выводит 1, 8 и 16. Представление разделяет байты пакета; клон владеет копией. Изменение размера пакета до 16 делает `header` недействительным, поэтому программа больше не читает его. Снимок остаётся размером восемь байтов.

## 3. Попробуйте самостоятельно

Измените порядок байтов на little и при чтении, и при записи: первый байт заголовка станет равен 4. Замените клонирование на обычное присваивание: оба имени будут ссылаться на один буфер, поэтому оба размера станут равны 16. Наконец, создайте новое представление только для чтения после изменения размера и проверьте его байты. Не переиспользуйте истёкшее представление.

## 4. Выберите правильную операцию

Используйте представление для временного ограниченного доступа, `clone` или `to_array` для копирования и `from_array` для восстановления байтов. Не сохраняйте нативные адреса или идентификаторы объектов. Для буферов и аренд, принадлежащих хосту, используйте соответствующее руководство SDK.

[Справочник](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/memory.md)

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/standard-library/20-managed-memory.md) · [de-DE](../../de-DE/standard-library/20-managed-memory.md) · [es-ES](../../es-ES/standard-library/20-managed-memory.md) · [fr-FR](../../fr-FR/standard-library/20-managed-memory.md) · [it-IT](../../it-IT/standard-library/20-managed-memory.md) · [ja-JP](../../ja-JP/standard-library/20-managed-memory.md) · [ko-KR](../../ko-KR/standard-library/20-managed-memory.md) · [pt-BR](../../pt-BR/standard-library/20-managed-memory.md) · [ru-RU](20-managed-memory.md) · [zh-CN](../../zh-CN/standard-library/20-managed-memory.md) · [zh-TW](../../zh-TW/standard-library/20-managed-memory.md)
