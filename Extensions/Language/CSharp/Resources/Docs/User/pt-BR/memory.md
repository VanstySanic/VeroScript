# Memória gerenciada a partir do host

Consulte [Propriedade compartilhada de memória do host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

Verifique `VeroScriptRuntime.Capabilities` quanto a `VeroScriptCapabilities.Memory`. Descarte os identificadores `VeroScriptValue` e as concessões (leases) retornados. `WrapExternal(Memory<byte>, readOnly)` fixa seu armazenamento até a liberação final; um `MemoryManager` personalizado deve suportar fixação (pinning) e `Unpin` na thread final de liberação. Use `context.Memory` e `context.GetArgumentAddress(index)` apenas dentro do callback ativo. Não deixe spans nem ponteiros brutos escaparem de sua concessão.

## Limites e propriedade

Consulte [Propriedade compartilhada de memória do host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

## Exemplo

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

## Concessões e armazenamento externo

Consulte [Propriedade compartilhada de memória do host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

## Consultas e callbacks

Consulte [Propriedade compartilhada de memória do host](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#host-memory-ownership).

[Referência](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md)

<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory.md) · [de-DE](../de-DE/memory.md) · [es-ES](../es-ES/memory.md) · [fr-FR](../fr-FR/memory.md) · [it-IT](../it-IT/memory.md) · [ja-JP](../ja-JP/memory.md) · [ko-KR](../ko-KR/memory.md) · [pt-BR](memory.md) · [ru-RU](../ru-RU/memory.md) · [zh-CN](../zh-CN/memory.md) · [zh-TW](../zh-TW/memory.md)
