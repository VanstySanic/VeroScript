# Memoria gestita dall'host

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

Verifica `VeroScriptRuntime.Capabilities` per `VeroScriptCapabilities.Memory`. Elimina gli handle `VeroScriptValue` e i lease restituiti. `WrapExternal(Memory<byte>, readOnly)` esegue il pinning della propria archiviazione fino al rilascio finale; un MemoryManager personalizzato deve supportare il pinning e Unpin sul thread di rilascio finale. Usa `context.Memory` e `context.GetArgumentAddress(index)` solo all'interno del callback attivo. Non lasciare che span o puntatori grezzi sfuggano al proprio lease.

## Limiti e proprietà

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

## Esempio

```CSharp
using VeroScript;

using var session = new VeroScriptSession();
session.SetMemoryLimits(new VeroScriptMemoryLimits(16 * 1024 * 1024, 32 * 1024 * 1024));
var memory = session.Memory;
using var packet = memory.CreateBuffer(8);
using var number = new VeroScriptValue();
number.Set(0x01020304u);
memory.Write(packet, 1, VeroScriptNativeTypeKind.UInt32, number, VeroScriptByteOrder.Big);
using var header = memory.Slice(packet, 1, 4, readOnly: true);
using var decoded = memory.Read(header, 0, VeroScriptNativeTypeKind.UInt32, VeroScriptByteOrder.Big);
Console.WriteLine(decoded.GetUInt32());
using (var lease = memory.AcquireLease(packet, write: true))
{
	lease.WritableBytes[0] = 7;
}
using var snapshot = memory.Clone(packet);
memory.Resize(packet, 16);
Console.WriteLine(memory.Size(snapshot));
```

## Lease e archiviazione esterna

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

## Query e callback

Consulta [Proprietà condivisa della memoria host](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#host-memory-ownership).

[Riferimento](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](../de-DE/memory.md) · [es-ES](../es-ES/memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](../pt-BR/memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
