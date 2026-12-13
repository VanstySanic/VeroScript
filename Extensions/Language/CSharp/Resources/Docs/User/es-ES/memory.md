# Memoria administrada desde el host

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

Comprueba `VeroScriptCapabilities.Memory` en `VeroScriptRuntime.Capabilities`. Libera los identificadores `VeroScriptValue` y las concesiones devueltas. `WrapExternal(Memory<byte>, readOnly)` fija su almacenamiento hasta la liberación final; un `MemoryManager` personalizado debe admitir el fijado y `Unpin` en el hilo que realiza la liberación final. Usa `context.Memory` y `context.GetArgumentAddress(index)` únicamente dentro del callback activo. No permitas que los spans ni los punteros sin procesar escapen de su concesión.

## Límites y propiedad

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

## Ejemplo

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

## Concesiones y almacenamiento externo

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

## Consultas y callbacks

Consulta [Propiedad compartida de la memoria del host](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#host-memory-ownership).

[Referencia](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](../de-DE/memory.md) · [es-ES](memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](../it-IT/memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](../pt-BR/memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
