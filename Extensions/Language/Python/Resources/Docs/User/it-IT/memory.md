# Memoria gestita dall'host

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

Verifica `RuntimeCapabilities.MEMORY`. Gli interi Python mantengono l'intera precisione dell'ID. `wrap_external` richiede un buffer Python contiguo; assicurati che ogni `memoryview` esportata sia rilasciata prima di chiudere il relativo lease. L'esempio usa un context manager annidato per garantire tale ordine. `current_memory()` è valido solo durante un callback registrato; `argument_address(index)` interroga il suo argomento riferimento originale. Gli oggetti Value possiedono i propri handle nativi e li rilasciano quando vengono raccolti dal garbage collector.

## Limiti e proprietà

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

## Esempio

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

## Lease e archiviazione esterna

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

## Query e callback

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

[Riferimento](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](../de-DE/memory.md) · [es-ES](../es-ES/memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](../pt-BR/memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
