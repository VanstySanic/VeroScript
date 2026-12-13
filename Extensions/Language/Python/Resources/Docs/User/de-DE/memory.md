# Verwalteter Speicher vom Host aus

Siehe [Gemeinsame Host-Speichereigentümerschaft](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

Prüfen Sie `RuntimeCapabilities.MEMORY`. Python-Ganzzahlen bewahren die volle
ID-Genauigkeit. `wrap_external` erfordert einen zusammenhängenden Python-Puffer;
geben Sie jedes exportierte `memoryview` frei, bevor Sie dessen Lease schließen.
Das Beispiel verwendet einen verschachtelten Context-Manager, um diese
Reihenfolge sicherzustellen. `current_memory()` ist nur während eines
registrierten Callbacks gültig; `argument_address(index)` fragt dessen
ursprüngliches Referenzargument ab. `Value`-Objekte besitzen ihre nativen
Handles und geben sie bei der Freigabe zurück.

## Limits und Eigentümerschaft

Siehe [Gemeinsame Host-Speichereigentümerschaft](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

## Beispiel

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

## Leases und externer Speicher

Siehe [Gemeinsame Host-Speichereigentümerschaft](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

## Abfragen und Callbacks

Siehe [Gemeinsame Host-Speichereigentümerschaft](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

[Referenz](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](memory.md) · [es-ES](../es-ES/memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](../it-IT/memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](../pt-BR/memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
