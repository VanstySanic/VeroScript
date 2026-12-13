# Búferes de bytes administrados — std::memory

Importe `memory.vs`, o `core.vs`, y utilice los nombres calificados `std::memory`. Utilice búferes para datos binarios, vistas para una parte acotada de un búfer y `clone` cuando necesite una copia independiente.

## Búferes y vistas

Asignar un búfer comparte sus bytes; no los copia. Una vista mantiene vivo a su propietario y cubre un desplazamiento y una longitud fijos. `readonly_view` impide escrituras a través de esa vista. Una vista vacía predeterminada es válida. Redimensionar o cambiar la capacidad hace expirar las vistas existentes de forma permanente, incluso si el búfer recupera más adelante su tamaño anterior. Vuelva a crear las vistas tras un cambio estructural. Un `resize` o `reserve` sin efecto las preserva; una operación fallida preserva el estado del búfer. Los bytes recién expuestos se ponen a cero.

## Operaciones de bytes

Los desplazamientos y recuentos son valores `int64` no negativos y deben caber dentro de la región seleccionada. Las operaciones de longitud cero siguen validando la región, los límites y el permiso de escritura. `copy` gestiona rangos superpuestos. `read<T>` y `write<T>` aceptan enteros con signo y sin signo de ancho fijo de 8/16/32/64 bits, sus alias, `float` y `double`; el orden de bytes es `little` por defecto. Se admiten desplazamientos no alineados. `from_array` copia `array<uint8>` (también escrito `array<unsigned char>`); `to_array` devuelve una instantánea de bytes independiente.

## Referencia de API

El siguiente bloque describe firmas. `region`, `object`, `value`, `source` y `destination` representan argumentos compatibles; no es un script completo.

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

| Tipo | Miembros |
| --- | --- |
| `buffer` | `new buffer()`, `new buffer(int64 size)`, `size()`, `capacity()`, `get(int64 offset)`, `set(int64 offset, uint8 value)`, `resize(int64 size)`, `reserve(int64 capacity)`, `slice(int64 offset, int64 count)`, `readonly_slice(int64 offset, int64 count)` |
| `view` | `view()`, `size()`, `get`, `set`, `slice`, `readonly_slice` |
| `readonly_view` | `readonly_view()`, `size()`, `get`, `slice` → `readonly_view` |
| `byte_order` | `little = 0`, `big = 1` |

## Consultas y permisos

`object_id` devuelve una identidad `uint64` estable para un objeto compartido vivo dentro de una instancia en tiempo de ejecución: clases, clases anfitrión compatibles, contenedores compartidos, canales, funciones y búferes. Un identificador compartido nulo devuelve 0. Los escalares, cadenas, estructuras, vistas e identificadores débiles no son compatibles. Un ID no mantiene vivo el objeto ni es un identificador persistente ni válido entre tiempos de ejecución.

`address_of(&value)` observa la ubicación final de almacenamiento de un destino de referencia existente, en lugar de la dirección de su carga numérica. Los captadores y los resultados por valor no pueden proporcionar ese destino. `object_address` observa el objeto compartido y `data_address` observa los bytes de la región. Estos números transitorios no pueden desreferenciarse en script ni guardarse como identificadores duraderos. Compruebe primero `native_addresses_available()`: la política del anfitrión puede denegar direcciones, y WebAssembly no proporciona direcciones nativas. Los ID de objetos y las operaciones de bytes acotadas siguen estando disponibles.

## Límites y fallos

El anfitrión establece cuotas por búfer y de bytes retenidos. Una asignación o cambio estructural rechazado preserva el búfer anterior. Las escrituras masivas pueden verse interrumpidas por cancelación o límites de tiempo o instrucciones; las escrituras completadas permanecen visibles. Las vistas pueden fallar con un error de región expirada; las escrituras a través de vistas de solo lectura fallan; los conflictos con una concesión del anfitrión notifican Busy. Copie una instantánea de bytes para persistencia: las instantáneas de objetos predeterminadas no serializan identificadores de regiones de memoria. Las regiones no pueden transferirse a través de capturas de tareas, argumentos, resultados ni canales.

## Ejecución y API del anfitrión

Utilice ejecución VM o Mixed. AOT independiente de C++, C# y Python rechaza el uso real de operaciones o tipos de memoria; se permite una importación sin usar. Las integraciones móviles siguen siendo experimentales y deniegan las direcciones nativas por defecto. En un depurador pausado se pueden inspeccionar los metadatos de región, pero las lecturas/escrituras arbitrarias de memoria DAP no están disponibles.

## Ejemplo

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

[Tutorial paso a paso](../../../../../../Resources/Docs/Tutorials/es-ES/standard-library/20-managed-memory.md)

## Referencias del anfitrión

- [C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md)
- [C#](../../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/memory.md)
- [Python](../../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/memory.md)
- [Interop](../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md)
- [WebAssembly](../../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md)


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../../en-US/standard-library/memory.md) · [de-DE](../../de-DE/standard-library/memory.md) · [es-ES](memory.md) · [fr-FR](../../fr-FR/standard-library/memory.md) · [it-IT](../../it-IT/standard-library/memory.md) · [ja-JP](../../ja-JP/standard-library/memory.md) · [ko-KR](../../ko-KR/standard-library/memory.md) · [pt-BR](../../pt-BR/standard-library/memory.md) · [ru-RU](../../ru-RU/standard-library/memory.md) · [zh-CN](../../zh-CN/standard-library/memory.md) · [zh-TW](../../zh-TW/standard-library/memory.md)
