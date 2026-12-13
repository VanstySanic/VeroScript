# Memoria administrada desde el host

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

Comprueba `RuntimeCapabilities.MEMORY`. Los enteros de Python conservan la precisión completa de los identificadores. `wrap_external` requiere un búfer contiguo de Python; mantén liberado cada `memoryview` exportado antes de cerrar su concesión. El ejemplo utiliza un gestor de contexto anidado para garantizar ese orden. `current_memory()` solo es válido durante un callback registrado; `argument_address(index)` consulta su argumento de referencia original. Los objetos `Value` poseen sus identificadores nativos y los liberan al ser recolectados.

## Límites y propiedad

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

## Ejemplo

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

## Concesiones y almacenamiento externo

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

## Consultas y callbacks

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

[Referencia](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](../de-DE/memory.md) · [es-ES](memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](../it-IT/memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](../pt-BR/memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
