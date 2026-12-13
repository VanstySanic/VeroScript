# Verwaltete Bytepuffer — std::memory

Importieren Sie `memory.vs` oder `core.vs` und verwenden Sie die qualifizierten Namen unter `std::memory`. Nutzen Sie Puffer für Binärdaten, Ansichten (`view`) für einen begrenzten Teil eines Puffers und `clone`, wenn eine unabhängige Kopie benötigt wird.

## Puffer und Ansichten

Die Zuweisung eines Puffers teilt dessen Bytes; sie werden nicht kopiert. Eine Ansicht hält ihren Eigentümer am Leben und deckt einen festen Offset sowie eine feste Länge ab. `readonly_view` verhindert Schreibzugriffe über diese Ansicht. Eine leere Standardansicht ist gültig. Eine Größen- oder Kapazitätsänderung macht bestehende Ansichten dauerhaft ungültig, selbst wenn der Puffer später wieder seine frühere Größe annimmt. Erstellen Sie Ansichten nach einer strukturellen Änderung neu. Ein wirkungsloses `resize` oder `reserve` erhält sie; eine fehlgeschlagene Operation erhält den Pufferzustand. Neu freigelegte Bytes werden mit Null initialisiert.

## Byte-Operationen

Offsets und Anzahlen sind nicht-negative `int64`-Werte und müssen innerhalb des gewählten Bereichs liegen. Operationen mit Länge Null prüfen dennoch Bereich, Grenzen und Schreibberechtigung. `copy` unterstützt überlappende Bereiche. `read<T>` und `write<T>` akzeptieren vorzeichenbehaftete und vorzeichenlose 8/16/32/64-Bit-Ganzzahlen fester Breite, deren Aliase, `float` und `double`; die Byte-Reihenfolge ist standardmäßig `little`. Nicht ausgerichtete Offsets werden unterstützt. `from_array` kopiert `array<uint8>` (auch als `array<unsigned char>` geschrieben); `to_array` liefert einen unabhängigen Byte-Snapshot.

## API-Referenz

Der folgende Block beschreibt Signaturen. `region`, `object`, `value`, `source` und `destination` stehen für kompatible Argumente; es handelt sich nicht um ein vollständiges Skript.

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

| Typ | Member |
| --- | --- |
| `buffer` | `new buffer()`, `new buffer(int64 size)`, `size()`, `capacity()`, `get(int64 offset)`, `set(int64 offset, uint8 value)`, `resize(int64 size)`, `reserve(int64 capacity)`, `slice(int64 offset, int64 count)`, `readonly_slice(int64 offset, int64 count)` |
| `view` | `view()`, `size()`, `get`, `set`, `slice`, `readonly_slice` |
| `readonly_view` | `readonly_view()`, `size()`, `get`, `slice` → `readonly_view` |
| `byte_order` | `little = 0`, `big = 1` |

## Abfragen und Berechtigungen

`object_id` gibt eine stabile `uint64`-Identität für ein lebendes gemeinsam genutztes Objekt innerhalb einer Laufzeitinstanz zurück: Klassen, unterstützte Host-Klassen, gemeinsam genutzte Container, Kanäle, Funktionen und Puffer. Ein Null-Shared-Handle gibt `0` zurück. Skalare, Zeichenketten, Structs, Ansichten und schwache Handles werden nicht unterstützt. Eine ID hält das Objekt nicht am Leben und ist kein persistenter oder laufzeitübergreifender Bezeichner.

`address_of(&value)` beobachtet den endgültigen Speicherort eines bestehenden Referenzziels, nicht die Adresse seiner numerischen Nutzdaten. Getter und Wert-Rückgaben können dieses Ziel nicht liefern. `object_address` beobachtet das gemeinsam genutzte Objekt und `data_address` die Bytes des Bereichs. Diese flüchtigen Zahlen können im Skript nicht dereferenziert oder als dauerhafte Bezeichner gespeichert werden. Prüfen Sie zuerst `native_addresses_available()`: Host-Richtlinien können Adressen verbieten, und WebAssembly stellt keine nativen Adressen bereit. Objekt-IDs und begrenzte Byte-Operationen bleiben verfügbar.

## Limits und Fehler

Der Host legt Kontingente pro Puffer und für insgesamt gehaltene Bytes fest. Eine abgelehnte Allokation oder Strukturänderung erhält den alten Puffer. Massenschreibvorgänge können durch Abbruch, Zeit- oder Instruktionslimits unterbrochen werden; bereits abgeschlossene Schreibvorgänge bleiben sichtbar. Ansichten können mit einem Fehler wegen abgelaufenem Bereich fehlschlagen; Schreibvorgänge über schreibgeschützte Ansichten schlagen fehl; Konflikte mit einem Host-Lease melden `Busy`. Kopieren Sie für Persistenz einen Byte-Snapshot: Standard-Objekt-Snapshots serialisieren keine Speicherbereichs-Handles. Bereiche können nicht über Task-Captures, Argumente, Ergebnisse oder Kanäle übertragen werden.

## Ausführung und Host-APIs

Verwenden Sie VM- oder Mixed-Ausführung. Eigenständiges C++-, C#- und Python-AOT lehnen die tatsächliche Verwendung von Speicheroperationen oder -typen ab; ein ungenutzter Import ist zulässig. Mobile Integrationen bleiben experimentell und verweigern native Adressen standardmäßig. In einem pausierten Debugger können Bereichsmetadaten inspiziert werden, beliebige DAP-Speicherlese- oder -schreibzugriffe sind jedoch nicht verfügbar.

## Beispiel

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

[Schritt-für-Schritt-Tutorial](../../../../../../Resources/Docs/Tutorials/de-DE/standard-library/20-managed-memory.md)

## Host-Referenzen

- [C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md)
- [C#](../../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/memory.md)
- [Python](../../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/memory.md)
- [Interop](../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md)
- [WebAssembly](../../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md)


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../../en-US/standard-library/memory.md) · [de-DE](memory.md) · [es-ES](../../es-ES/standard-library/memory.md) · [fr-FR](../../fr-FR/standard-library/memory.md) · [it-IT](../../it-IT/standard-library/memory.md) · [ja-JP](../../ja-JP/standard-library/memory.md) · [ko-KR](../../ko-KR/standard-library/memory.md) · [pt-BR](../../pt-BR/standard-library/memory.md) · [ru-RU](../../ru-RU/standard-library/memory.md) · [zh-CN](../../zh-CN/standard-library/memory.md) · [zh-TW](../../zh-TW/standard-library/memory.md)
