# Управляемая память со стороны хоста

См. [Общее владение памятью хоста](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#host-memory-ownership).

Проверьте `RuntimeCapabilities.MEMORY`. Целые числа Python сохраняют полную точность идентификаторов. `wrap_external` требует непрерывный буфер Python; освободите каждый экспортированный `memoryview` до закрытия его аренды. В примере для гарантии этого порядка используется вложенный менеджер контекста. `current_memory()` действительна только во время зарегистрированного обратного вызова; `argument_address(index)` запрашивает адрес исходного ссылочного аргумента. Объекты `Value` владеют своими нативными дескрипторами и освобождают их при сборке мусора.

## Лимиты и владение

См. [Общее владение памятью хоста](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#host-memory-ownership).

## Пример

```python
from veroscript import Backend, ByteOrder, Session

with Session(backend=Backend.VM) as session:
	session.set_memory_limits(16 * 1024 * 1024, 32 * 1024 * 1024)
	memory = session.memory
	packet = memory.buffer(8)
	memory.write(packet, 1, "uint32", 0x01020304, ByteOrder.BIG)
	header = memory.slice(packet, 1, 4, read_only=True)
	assert memory.read(header, 0, "uint32", ByteOrder.BIG) == 0x01020304
	with memory.acquire_lease(packet, write=True) as lease:
		with memoryview(lease) as bytes_view:
			bytes_view[0] = 7
	assert memory.read(packet, 0, "uint8") == 7
	snapshot = memory.clone(packet)
	memory.resize(packet, 16)
	assert memory.size(snapshot) == 8
	print(memory.read(snapshot, 0, "uint8"))
```

## Аренды и внешнее хранилище

См. [Общее владение памятью хоста](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#host-memory-ownership).

## Запросы и обратные вызовы

См. [Общее владение памятью хоста](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#host-memory-ownership).

[Справочник](../../../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](../de-DE/memory.md) · [es-ES](../es-ES/memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](../it-IT/memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](../pt-BR/memory.md) · [ru-RU](memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
