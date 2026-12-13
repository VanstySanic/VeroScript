# Buffer di byte gestiti — std::memory

Importare `memory.vs` oppure `core.vs` e utilizzare i nomi qualificati `std::memory`. Usare i buffer per dati binari, le viste (`view`) per una porzione delimitata di un buffer e `clone` quando occorre una copia indipendente.

## Buffer e viste

L'assegnazione di un buffer ne condivide i byte; non li copia. Una vista mantiene in vita il proprio proprietario e copre un offset e una lunghezza fissi. `readonly_view` impedisce le scritture attraverso tale vista. Una vista predefinita vuota è valida. Il ridimensionamento o la modifica della capacità fa scadere permanentemente le viste esistenti, anche se il buffer recupera successivamente la dimensione precedente. Ricreare le viste dopo una modifica strutturale. Un `resize` o `reserve` che non apporta modifiche le preserva; un'operazione fallita preserva lo stato del buffer. I byte appena esposti vengono azzerati.

## Operazioni sui byte

Offset e conteggi sono valori `int64` non negativi e devono rientrare nella regione selezionata. Anche le operazioni di lunghezza zero convalidano la regione, i limiti e il permesso di scrittura. `copy` gestisce intervalli sovrapposti. `read<T>` e `write<T>` accettano interi a larghezza fissa con/senza segno a 8/16/32/64 bit, i loro alias, `float` e `double`; l'ordine dei byte predefinito è `little`. Sono supportati offset non allineati. `from_array` copia `array<uint8>` (scritto anche `array<unsigned char>`); `to_array` restituisce uno snapshot indipendente di byte.

## Riferimento API

Il blocco seguente descrive le firme. `region`, `object`, `value`, `source` e `destination` rappresentano argomenti compatibili; non è uno script completo.

```text
bool std::memory::native_addresses_available();
uint64 std::memory::address_of(&value);
uint64 std::memory::object_id(object);
uint64 std::memory::object_address(object);
uint64 std::memory::data_address(region);
void std::memory::copy(destination, int64 offset, source, int64 source_offset, int64 count);
void std::memory::fill(destination, int64 offset, int64 count, uint8 value);
bool std::memory::equal(left, int64 offset, right, int64 right_offset, int64 count);
std::memory::buffer std::memory::clone(region);
std::memory::buffer std::memory::from_array(array<uint8> bytes);
array<uint8> std::memory::to_array(region);
T std::memory::read<T>(region, int64 offset, std::memory::byte_order order = std::memory::byte_order::little);
void std::memory::write<T>(region, int64 offset, T value, std::memory::byte_order order = std::memory::byte_order::little);
```

| Tipo | Membri |
| --- | --- |
| `buffer` | `new buffer()`, `new buffer(int64 size)`, `size()`, `capacity()`, `get(int64 offset)`, `set(int64 offset, uint8 value)`, `resize(int64 size)`, `reserve(int64 capacity)`, `slice(int64 offset, int64 count)`, `readonly_slice(int64 offset, int64 count)` |
| `view` | `view()`, `size()`, `get`, `set`, `slice`, `readonly_slice` |
| `readonly_view` | `readonly_view()`, `size()`, `get`, `slice` → `readonly_view` |
| `byte_order` | `little = 0`, `big = 1` |

## Interrogazioni e permessi

`object_id` restituisce un'identità `uint64` stabile per un oggetto condiviso attivo all'interno di una singola istanza di runtime: classi, classi host supportate, contenitori condivisi, canali, funzioni e buffer. Un handle condiviso nullo restituisce `0`. Scalari, stringhe, struct, viste e handle deboli non sono supportati. Un ID non mantiene in vita l'oggetto e non è un identificatore persistente o valido tra runtime diversi.

`address_of(&value)` osserva la posizione finale di archiviazione di un bersaglio di riferimento esistente, anziché l'indirizzo del suo payload numerico. I getter e i risultati per valore non possono fornire tale bersaglio. `object_address` osserva l'oggetto condiviso e `data_address` osserva i byte della regione. Questi numeri transitori non possono essere dereferenziati nello script né salvati come identificatori durevoli. Controllare prima `native_addresses_available()`: la policy dell'host può negare gli indirizzi e WebAssembly non fornisce indirizzi nativi. Gli ID degli oggetti e le operazioni delimitate sui byte rimangono disponibili.

## Limiti ed errori

L'host imposta quote per singolo buffer e per byte trattenuti. Un'allocazione o una modifica strutturale rifiutata preserva il vecchio buffer. Le scritture massive possono essere interrotte da annullamento o limiti di tempo o di istruzioni; le scritture completate rimangono visibili. Le viste possono fallire con un errore di regione scaduta; le scritture tramite viste in sola lettura falliscono; i conflitti con un lease dell'host segnalano `Busy`. Copiare uno snapshot di byte per la persistenza: gli snapshot predefiniti degli oggetti non serializzano gli handle di regione di memoria. Le regioni non possono essere trasferite tramite catture di task, argomenti, risultati o canali.

## Esecuzione e API host

Usare l'esecuzione VM o Mixed. L'AOT autonomo C++, C# e Python rifiuta l'uso effettivo di operazioni o tipi di memoria; un'importazione inutilizzata è consentita. Le integrazioni mobile rimangono sperimentali e negano gli indirizzi nativi per impostazione predefinita. In un debugger in pausa è possibile ispezionare i metadati delle regioni, ma non sono disponibili letture/scritture arbitrarie di memoria DAP.

## Esempio

```VeroScript
import "memory.vs";

int main()
{
	int value = 42;
	int& alias = value;
	if (std::memory::native_addresses_available())
	{
		assert(std::memory::address_of(&value) == std::memory::address_of(&alias));
	}

	auto bytes = new std::memory::buffer(8);
	auto sharedBytes = bytes;
	assert(std::memory::object_id(bytes) == std::memory::object_id(sharedBytes));
	std::memory::write<uint32>(bytes, 1, 0x01020304u, std::memory::byte_order::big);
	auto header = bytes.readonly_slice(1, 4);
	assert(header.get(0) == 1u);
	assert(std::memory::read<uint32>(header, 0, std::memory::byte_order::big) == 0x01020304u);
	std::memory::copy(bytes, 2, bytes, 1, 4);
	auto snapshot = std::memory::clone(bytes);
	assert(std::memory::object_id(bytes) != std::memory::object_id(snapshot));
	assert(std::memory::equal(bytes, 0, snapshot, 0, 8));
	bytes.resize(16); // header is now expired.
	assert(bytes.get(8) == 0u && snapshot.size() == 8);
	auto packet = std::memory::from_array(std::memory::to_array(snapshot));
	assert(std::memory::equal(packet, 0, snapshot, 0, 8));
	print("memory example passed");
	return 0;
}
```

[Tutorial passo passo](../../../../../../Resources/Docs/Tutorials/it-IT/standard-library/20-managed-memory.md)

## Riferimenti host

- [C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md)
- [C#](../../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/memory.md)
- [Python](../../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/memory.md)
- [Interop](../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md)
- [WebAssembly](../../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md)


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../../en-US/standard-library/memory.md) · [de-DE](../../de-DE/standard-library/memory.md) · [es-ES](../../es-ES/standard-library/memory.md) · [fr-FR](../../fr-FR/standard-library/memory.md) · [it-IT](memory.md) · [ja-JP](../../ja-JP/standard-library/memory.md) · [ko-KR](../../ko-KR/standard-library/memory.md) · [pt-BR](../../pt-BR/standard-library/memory.md) · [ru-RU](../../ru-RU/standard-library/memory.md) · [zh-CN](../../zh-CN/standard-library/memory.md) · [zh-TW](../../zh-TW/standard-library/memory.md)
