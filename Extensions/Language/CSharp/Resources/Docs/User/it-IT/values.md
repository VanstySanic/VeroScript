# Valori e proprietà C#

`VeroScriptValue` possiede un handle di valore Interop indipendente; non è un
oggetto figlio della sessione. Elimina i valori proprietari dopo l'uso;
`Clone()` crea un altro handle proprietario secondo la semantica di clonazione
del runtime, senza promettere una copia profonda. `Reset()` sostituisce il valore
corrente con un valore vuoto. Le istanze non sono sicure per mutazione o
eliminazione concorrente.

## Payload dipendenti dal modulo

Un handle proprietario non rende il suo payload indipendente da una sessione.
Gli oggetti e le funzioni script, così come i contenitori mutabili con slot di
valori di modulo, rimangono confinati al thread creatore della sessione e
diventano non disponibili quando questa si chiude, anche se vuoti.
L'archiviazione creata dall'host con questi slot si lega al primo utilizzo da
parte di una sessione; gli alias condivisi esistenti seguono tale proprietà.
`Clone()` non rimuove queste restrizioni. I callback dei worker VM possono
esportare solo valori proprietari indipendenti; i contenitori vuoti con slot
variant/funzione non possono essere clonati in archiviazione proprietaria
esterna. I ritorni in prestito privati dei callback possono comunque inoltrare
valori all'interno del worker. Elimina gli handle proprietari dopo l'uso, anche
dopo la chiusura della relativa sessione.

## Valori scalari

L'API dei valori mantiene distinte le larghezze numeriche:

| Metodo Set | Metodo Get | Tipo script |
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

`SetEnum(typeName, value)` e `GetEnum()` gestiscono valori enum tipizzati. `Kind`
e `TypeName` descrivono la rappresentazione corrente del valore.

`SetNull()` crea il valore script `nullptr`. `IsNull` verifica solo quel valore;
dopo `Reset()`, `Kind` è `Invalid` e `IsNull` è false. Accedere a un wrapper
eliminato genera `ObjectDisposedException`. Le chiamate native tipizzate possono
normalizzare un valore oggetto host null al riferimento host nullable dichiarato;
l'API ricevente decide comunque se null è consentito dalla propria firma.

Usa `Set(VeroScriptValue)` quando assegni un valore runtime completo anziché uno
scalare. Ciò preserva la semantica di identità runtime di contenitori, oggetti
host, callable e canali. La destinazione deve essere scrivibile; i valori in
prestito di sola lettura non possono essere usati come destinazione.

## Contenitori

Usa `SetArray`, `SetSequence`, `SetMap`, `SetSet` e `SetChannel` con nomi di
tipo espliciti. `VeroScriptValueKind` distingue `Array`, `Queue`,
`PriorityQueue`, `Stack`, `Deque`, `Map`, `OrderedMap`, `MultiMap`,
`OrderedMultiMap`, `Set`, `MultiSet`, `OrderedMultiSet`, `Channel`, array nativi
e altri valori runtime. Gli overload consapevoli del tipo `SetSequence(kind, ...)`,
`SetMap(kind, ...)` e `SetSet(kind, ...)` selezionano l'esatto contenitore
runtime. `SetMap(kind, ...)` accetta `Map`, `OrderedMap`, `MultiMap` o
`OrderedMultiMap`; `SetSet(kind, ...)` accetta `Set`, `MultiSet` o
`OrderedMultiSet`.

Le mappe ordinarie sostituiscono una chiave ripetuta, mentre le multi-mappe
preservano ogni associazione chiave/valore. Gli insiemi ordinari rimuovono gli
elementi ripetuti, mentre i multi-insiemi ne preservano la molteplicità. Una coda
di priorità normalizza il proprio input secondo il contratto runtime delle code
di priorità; le operazioni `top` e `pop` espongono per primo l'elemento con
priorità più alta.

`SequenceCount` e `GetSequenceElement` accedono ai valori di sequenza.
`MapCount` e `TryGetMapValue` leggono le mappe. `SetCount` e `SetContains`
interrogano gli insiemi. `EnumerateMap` ed `EnumerateSet` visitano istantanee di
sola lettura quando il runtime caricato annuncia
`VeroScriptCapabilities.ContainerEnumeration`.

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

I parametri chiave e valore di un callback di enumerazione sono istanze di
`VeroScriptBorrowedValue`. Scadono al ritorno di quella invocazione del
callback; chiama `Clone()` dentro il callback se un valore deve essere
trattenuto.

I canali espongono `ChannelSend`, `ChannelTrySend`, `ChannelSendFor`,
`ChannelReceive`, `ChannelTryReceive`, `ChannelReceiveFor` e `ChannelClose`.
`ChannelTrySend` restituisce `bool`; `ChannelSendFor` accetta un timeout in
millisecondi. I metodi di ricezione non bloccanti e temporizzati restituiscono un
valore proprietario o `null`. `ChannelCount`, `ChannelCapacity` e
`IsChannelClosed` segnalano lo stato del canale. Una ricezione bloccante segue il
contratto runtime dei canali e non dovrebbe essere usata mentre il thread
creatore deve rimanere reattivo. Le operazioni sui canali sono sincronizzate dal
runtime e possono essere eseguite su più thread finché il wrapper rimane un
canale; non reimpostarlo, sostituirlo o eliminarlo contemporaneamente.

## Oggetti host

`SetHostObject(typeId, typeName, managedObject)` radica un payload gestito finché
il valore nativo lo trattiene. L'overload che accetta `Func<string, bool> isType`
può segnalare sottotipi host compatibili durante la validazione di overload e
tipi. `GetHostObject()` restituisce `VeroScriptHostObjectInfo`;
`GetHostObject<T>()` verifica il tipo gestito.

## Valori in prestito e callable

`VeroScriptBorrowedValue` è valido solo per l'ambito del callback corrente. Viene
utilizzato per valori di ritorno dei callback nativi, argomenti dei callback,
eventi di mutazione, enumerazione di contenitori e visitor di riferimenti. Non
memorizzarlo mai; clonalo quando il valore deve sopravvivere al callback.

`VeroScriptCallable` è una funzione o chiusura script trattenuta proprietaria.
Eliminala dopo l'uso. L'invocazione è sincronizzata, ma l'invocazione riservata
al solo thread creatore è l'impostazione predefinita; abilita l'invocazione
cross-thread solo quando il callable e tutto lo stato host associato sono sicuri.
Con `RetainCallable(..., ownerThreadOnly: false)`, l'host deve serializzare
l'invocazione con ogni altra operazione sulla sessione associata; il lock
interno del callable non protegge l'intera sessione.

## Proprietà del thread dei callback

Usa i contesti e i valori in prestito solo sul thread che esegue il loro callback
corrente. Ciò include funzioni native, intercettori, factory generiche,
serializzazione, mutazioni e visitor di contenitori/riferimenti. L'accesso da un
thread estraneo genera `VeroScriptException` con `WrongThread`; l'accesso dopo il
ritorno del callback genera `InvalidOperationException`. Clona un payload
indipendente consentito sul thread del callback prima di trasferirlo a un altro
thread; la clonazione non scollega i payload dipendenti dal modulo.

## API numeriche esatte

C# mantiene i risultati bigint/rational del Core come valori host `VeroScriptValue`
opachi. `VeroScriptCapabilities.Numerics` segnala la funzionalità nativa; non
aggiunge conversione automatica a `System.Numerics.BigInteger` né un servizio
numerico gestito pubblico. Usa funzioni script tipizzate o l'ABI C nativa
pubblica per tale integrazione.

<a id="managed-call-lifetime"></a>

## Ciclo di vita delle chiamate gestite

Le operazioni native trattengono i wrapper gestiti di valori/pacchetti che forniscono i loro handle fino al completamento della chiamata e della copia delle viste native restituite. Ciò include i valori prodotti da un indexer `IReadOnlyList<VeroScriptValue>` e i ricevitori di operazioni bloccanti sui canali o visitor. I wrapper trattenuti sono istantanee: sostituire uno slot dell'array degli argomenti durante un callback non reindirizza la riscrittura nativa `ref`/`out` al sostituto. Queste garanzie del ciclo di vita non consentono l'eliminazione esplicita concorrente né estendono gli ambiti dei callback in prestito.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/values.md) · [de-DE](../de-DE/values.md) · [es-ES](../es-ES/values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](../pt-BR/values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
