# Verwalteter Speicher vom Host aus

Siehe [Gemeinsames Host-Speicherbesitzmodell](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

Prüfen Sie `VeroScriptRuntime.Capabilities` auf `VeroScriptCapabilities.Memory`. Geben Sie zurückgegebene `VeroScriptValue`-Handles und Leases frei. `WrapExternal(Memory<byte>, readOnly)` pinnt seinen Speicher bis zur endgültigen Freigabe; ein benutzerdefinierter `MemoryManager` muss das Pinnen und `Unpin` auf dem endgültig freigebenden Thread unterstützen. Verwenden Sie `context.Memory` und `context.GetArgumentAddress(index)` ausschließlich innerhalb des aktiven Callbacks. Lassen Sie Spans oder rohe Zeiger nicht aus ihrem Lease entkommen.

## Limits und Besitzmodell

Siehe [Gemeinsames Host-Speicherbesitzmodell](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

## Beispiel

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

## Leases und externer Speicher

Siehe [Gemeinsames Host-Speicherbesitzmodell](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

## Abfragen und Callbacks

Siehe [Gemeinsames Host-Speicherbesitzmodell](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#host-memory-ownership).

[Referenz](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](memory.md) · [es-ES](../es-ES/memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](../it-IT/memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](../pt-BR/memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
