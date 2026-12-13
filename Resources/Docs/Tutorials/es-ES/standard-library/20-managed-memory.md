# 20: Leer y copiar un paquete binario

Escribirás un valor de cuatro bytes, lo inspeccionarás mediante una vista de solo lectura y conservarás una instantánea independiente mientras crece el búfer original. Instala el Runtime con su biblioteca estándar y elige VM o Mixed; AOT de código fuente independiente no admite esta característica.

## 1. Guarda el programa

Guarda lo siguiente como `memory-packet.vs`. Reserva ocho bytes inicializados a cero. Escribe en el desplazamiento 1 en orden big-endian, de modo que el primer byte de la cabecera de cuatro bytes sea 1.

```VeroScript
import "memory.vs";

int main()
{
	auto packet = new std::memory::buffer(8);
	std::memory::write<uint32>(packet, 1, 0x01020304u, std::memory::byte_order::big);
	auto header = packet.readonly_slice(1, 4);
	print(header.get(0));
	assert(std::memory::read<uint32>(header, 0, std::memory::byte_order::big) == 0x01020304u);
	auto snapshot = std::memory::clone(packet);
	packet.resize(16);
	print(snapshot.size());
	print(packet.size());
	return 0;
}
```

## 2. Comprueba y ejecuta

```powershell
veroscript --backend=vm --check memory-packet.vs
veroscript --backend=vm memory-packet.vs
```

```text
1
8
16
```

El programa imprime 1, 8 y 16. La vista comparte los bytes del paquete; el clon posee una copia propia. Redimensionar el paquete a 16 hace caducar `header`, por lo que el programa ya no lo lee. La instantánea sigue teniendo ocho bytes.

## 3. Pruébalo tú mismo

Cambia el orden de bytes a `little` tanto en la lectura como en la escritura; el primer byte de la cabecera pasará a ser 4. Cambia `clone` por una asignación simple: ambos nombres compartirán el búfer, así que ambos tamaños pasarán a ser 16. Por último, crea una nueva vista de solo lectura tras `resize` y verifica sus bytes. No reutilices la vista caducada.

## 4. Elige la operación adecuada

Usa una vista para acceso temporal acotado, `clone` o `to_array` para una copia, y `from_array` para restaurar bytes. No persistas direcciones nativas ni ID de objetos. Para búferes y concesiones propiedad del anfitrión, consulta la guía del SDK correspondiente.

[Referencia](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md)

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/standard-library/20-managed-memory.md) · [de-DE](../../de-DE/standard-library/20-managed-memory.md) · [es-ES](20-managed-memory.md) · [fr-FR](../../fr-FR/standard-library/20-managed-memory.md) · [it-IT](../../it-IT/standard-library/20-managed-memory.md) · [ja-JP](../../ja-JP/standard-library/20-managed-memory.md) · [ko-KR](../../ko-KR/standard-library/20-managed-memory.md) · [pt-BR](../../pt-BR/standard-library/20-managed-memory.md) · [ru-RU](../../ru-RU/standard-library/20-managed-memory.md) · [zh-CN](../../zh-CN/standard-library/20-managed-memory.md) · [zh-TW](../../zh-TW/standard-library/20-managed-memory.md)
