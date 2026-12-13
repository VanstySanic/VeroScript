# Valores y propiedad en C#

`VeroScriptValue` posee un identificador de valor independiente de Interop; no es un objeto hijo de la sesión. Libera los valores propietarios después de usarlos; `Clone()` crea otro identificador propietario según la semántica de clonación del tiempo de ejecución, sin prometer una copia profunda. `Reset()` reemplaza el valor actual por un valor vacío. Las instancias no son seguras para mutación o liberación concurrentes.

## Cargas útiles dependientes del módulo

Un identificador propietario no hace que su carga útil sea independiente de una sesión. Los objetos y funciones de script, así como los contenedores mutables con ranuras de valores de módulo, permanecen confinados al hilo creador de la sesión y dejan de estar disponibles cuando esta se cierra, incluso si están vacíos. El almacenamiento creado por el host con estas ranuras se vincula cuando lo usa por primera vez una sesión; los alias compartidos existentes siguen esa propiedad. `Clone()` no elimina estas restricciones. Los callbacks de trabajadores de la VM solo pueden exportar valores propietarios independientes; los contenedores vacíos con ranuras `variant`/función no pueden clonarse en almacenamiento propietario externo. Los retornos prestados privados de callbacks aún pueden reenviar valores dentro del trabajador. Libera los identificadores propietarios después de usarlos, incluso después de que su sesión se haya cerrado.

## Valores escalares

La API de valores mantiene distintos los anchos numéricos:

| Método Set | Método Get | Tipo de script |
| --- | --- | --- |
| `Set(sbyte)` | `GetInt8()` | `int8` |
| `Set(byte)` | `GetUInt8()` | `uint8` |
| `Set(short)` | `GetInt16()` | `int16` |
| `Set(ushort)` | `GetUInt16()` | `uint16` |
| `Set(int)` | `GetInt32()` | `int32` |
| `Set(uint)` | `GetUInt32()` | `uint32` |
| `Set(long)` | `GetInt64()` | `int64` |
| `Set(ulong)` | `GetUInt64()` | `uint64` |
| `Set(float)` | `GetFloat()` | `float` |
| `Set(double)` | `GetDouble()` | `double` |
| `Set(bool)` | `GetBool()` | `bool` |
| `SetString` | `GetString` | `string` |
| `SetWideString` | `GetWideString` | `wstring` |

`SetEnum(typeName, value)` y `GetEnum()` gestionan valores de enumeración tipados. `Kind` y `TypeName` describen la representación actual del valor.

`SetNull()` crea el valor de script `nullptr`. `IsNull` solo comprueba ese valor; después de `Reset()`, `Kind` es `Invalid` e `IsNull` es `false`. Acceder a un contenedor liberado lanza `ObjectDisposedException`. Las llamadas nativas tipadas pueden normalizar un valor nulo de objeto del host a la referencia anulable del host declarada; la API receptora sigue decidiendo si su firma permite `null`.

Usa `Set(VeroScriptValue)` cuando asignes un valor completo del tiempo de ejecución en lugar de un escalar. Esto conserva la semántica de identidad en tiempo de ejecución de contenedores, objetos del host, invocables y canales. El destino debe ser escribible; los valores prestados de solo lectura no pueden usarse como destino.

## Contenedores

Usa `SetArray`, `SetSequence`, `SetMap`, `SetSet` y `SetChannel` con nombres de tipo explícitos. `VeroScriptValueKind` distingue `Array`, `Queue`, `PriorityQueue`, `Stack`, `Deque`, `Map`, `OrderedMap`, `MultiMap`, `OrderedMultiMap`, `Set`, `MultiSet`, `OrderedMultiSet`, `Channel`, arreglos nativos y otros valores de tiempo de ejecución. Las sobrecargas con tipo explícito `SetSequence(kind, ...)`, `SetMap(kind, ...)` y `SetSet(kind, ...)` seleccionan el contenedor exacto del tiempo de ejecución. `SetMap(kind, ...)` acepta `Map`, `OrderedMap`, `MultiMap` u `OrderedMultiMap`; `SetSet(kind, ...)` acepta `Set`, `MultiSet` u `OrderedMultiSet`.

Los mapas ordinarios reemplazan una clave repetida, mientras que los multimapas conservan cada asociación clave/valor. Los conjuntos ordinarios eliminan elementos repetidos, mientras que los multiconjuntos conservan su multiplicidad. Una cola de prioridad normaliza su entrada según el contrato de cola de prioridad del tiempo de ejecución; sus operaciones `top` y `pop` exponen primero el elemento de mayor prioridad.

`SequenceCount` y `GetSequenceElement` acceden a valores de secuencia. `MapCount` y `TryGetMapValue` leen mapas. `SetCount` y `SetContains` consultan conjuntos. `EnumerateMap` y `EnumerateSet` visitan instantáneas de solo lectura cuando el tiempo de ejecución cargado anuncia `VeroScriptCapabilities.ContainerEnumeration`.

```CSharp
using var key = new VeroScriptValue();
key.SetString("answer");
using var number = new VeroScriptValue();
number.Set(42);
using var map = new VeroScriptValue();
map.SetMap("string", "int", [key], [number]);

map.EnumerateMap((entryKey, entryValue) =>
{
	Console.WriteLine(entryKey.GetString());
	Console.WriteLine(entryValue.GetInt32());
});
```

Los parámetros clave y valor de un callback de enumeración son instancias de `VeroScriptBorrowedValue`. Expiran cuando regresa esa invocación del callback; llama a `Clone()` dentro del callback si un valor debe retenerse.

Los canales exponen `ChannelSend`, `ChannelTrySend`, `ChannelSendFor`, `ChannelReceive`, `ChannelTryReceive`, `ChannelReceiveFor` y `ChannelClose`. `ChannelTrySend` devuelve `bool`; `ChannelSendFor` acepta un tiempo de espera en milisegundos. Los métodos de recepción no bloqueantes y temporizados devuelven un valor propietario o `null`. `ChannelCount`, `ChannelCapacity` e `IsChannelClosed` informan del estado del canal. Una recepción bloqueante sigue el contrato de canales del tiempo de ejecución y no debe usarse mientras el hilo creador deba mantenerse receptivo. Las operaciones de canal están sincronizadas por el tiempo de ejecución y pueden ejecutarse en varios hilos mientras el contenedor siga siendo un canal; no lo restablezcas, reemplaces ni liberes de forma concurrente.

## Objetos del host

`SetHostObject(typeId, typeName, managedObject)` enraíza una carga útil administrada mientras el valor nativo la retiene. La sobrecarga que acepta `Func<string, bool> isType` puede informar de subtipos compatibles del host durante la validación de sobrecargas y tipos. `GetHostObject()` devuelve `VeroScriptHostObjectInfo`; `GetHostObject<T>()` comprueba el tipo administrado.

## Valores prestados e invocables

`VeroScriptBorrowedValue` solo es válido durante el ámbito del callback actual. Se usa para valores de retorno de callbacks nativos, argumentos de callbacks, eventos de mutación, enumeración de contenedores y visitantes de referencias. Nunca lo almacenes; clónalo cuando el valor deba sobrevivir al callback.

`VeroScriptCallable` es una función de script o clausura retenida con propiedad. Libérala después de usarla. La invocación está sincronizada, pero la invocación exclusiva desde el hilo creador es el comportamiento predeterminado; activa la invocación entre hilos únicamente cuando el invocable y todo el estado del host asociado sean seguros. Con `RetainCallable(..., ownerThreadOnly: false)`, el host debe serializar la invocación con cualquier otra operación en la sesión asociada; el bloqueo interno del invocable no protege toda la sesión.

## Propiedad de hilo en callbacks

Usa contextos y valores prestados únicamente en el hilo que ejecuta su callback actual. Esto incluye funciones nativas, interceptores, fábricas genéricas, serialización, mutaciones y visitantes de contenedores/referencias. El acceso desde un hilo ajeno lanza `VeroScriptException` con `WrongThread`; el acceso después de que el callback regrese lanza `InvalidOperationException`. Clona una carga útil independiente permitida en el hilo del callback antes de transferirla a otro hilo; la clonación no desvincula cargas útiles dependientes del módulo.

## API numéricas exactas

C# mantiene los resultados `bigint`/`rational` de Core como valores opacos de host `VeroScriptValue`. `VeroScriptCapabilities.Numerics` informa de la característica nativa; no agrega conversión automática a `System.Numerics.BigInteger` ni un servicio numérico público administrado. Usa funciones de script tipadas o la ABI C nativa pública para esa integración.

<a id="managed-call-lifetime"></a>

## Ciclo de vida de llamadas administradas

Las operaciones nativas retienen los contenedores administrados de valores/paquetes que suministran sus identificadores hasta que finalizan la llamada y la copia de vistas nativas devueltas. Esto incluye valores producidos por un indexador `IReadOnlyList<VeroScriptValue>` y receptores de operaciones bloqueantes de canal o visitantes. Los contenedores retenidos son instantáneas: reemplazar una ranura de arreglo de argumentos durante un callback no redirige la escritura de vuelta nativa `ref`/`out` al reemplazo. Estas garantías de ciclo de vida no permiten la liberación explícita concurrente ni amplían los ámbitos prestados de callbacks.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/values.md) · [de-DE](../de-DE/values.md) · [es-ES](values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](../it-IT/values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](../pt-BR/values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
