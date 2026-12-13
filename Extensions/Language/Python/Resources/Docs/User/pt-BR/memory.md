# Memória gerenciada a partir do host

Consulte [Propriedade compartilhada de memória de host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

Verifique `RuntimeCapabilities.MEMORY`. Inteiros Python mantêm precisão total de ID. `wrap_external` exige um buffer Python contíguo; mantenha todo `memoryview` exportado liberado antes de fechar seu lease. O exemplo usa um gerenciador de contexto aninhado para garantir essa ordem. `current_memory()` é válido somente durante um callback registrado; `argument_address(index)` consulta seu argumento de referência original. Objetos Value possuem seus handles nativos e os liberam quando coletados.

## Limites e propriedade

Consulte [Propriedade compartilhada de memória de host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

## Exemplo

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

## Leases e armazenamento externo

Consulte [Propriedade compartilhada de memória de host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

## Consultas e callbacks

Consulte [Propriedade compartilhada de memória de host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

[Referência](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](../de-DE/memory.md) · [es-ES](../es-ES/memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](../it-IT/memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
