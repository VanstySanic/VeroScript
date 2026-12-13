# Buffers de bytes gerenciados — std::memory

Importe `memory.vs`, ou `core.vs`, e use os nomes qualificados `std::memory`. Use buffers para dados binários, visualizações (`view`) para uma parte delimitada de um buffer e `clone` quando for necessária uma cópia independente.

## Buffers e visualizações

Atribuir um buffer compartilha seus bytes; não os copia. Uma visualização mantém seu proprietário vivo e cobre um deslocamento e comprimento fixos. `readonly_view` impede gravações por meio dessa visualização. Uma visualização padrão vazia é válida. Redimensionar ou alterar a capacidade expira permanentemente as visualizações existentes, mesmo que o buffer recupere depois o tamanho anterior. Recrie visualizações após uma alteração estrutural. Um `resize` ou `reserve` sem efeito as preserva; uma operação com falha preserva o estado do buffer. Bytes recém-expostos são zerados.

## Operações de bytes

Deslocamentos e contagens são valores `int64` não negativos e devem caber dentro da região selecionada. Operações de comprimento zero ainda validam a região, os limites e a permissão de gravação. `copy` lida com intervalos sobrepostos. `read<T>` e `write<T>` aceitam inteiros de largura fixa com/sem sinal de 8/16/32/64 bits, seus aliases, `float` e `double`; a ordem de bytes padrão é `little`. Deslocamentos desalinhados são suportados. `from_array` copia `array<uint8>` (também grafado `array<unsigned char>`); `to_array` retorna um instantâneo independente de bytes.

## Referência da API

O bloco a seguir descreve assinaturas. `region`, `object`, `value`, `source` e `destination` representam argumentos compatíveis; não é um script completo.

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

| Tipo | Membros |
| --- | --- |
| `buffer` | `new buffer()`, `new buffer(int64 size)`, `size()`, `capacity()`, `get(int64 offset)`, `set(int64 offset, uint8 value)`, `resize(int64 size)`, `reserve(int64 capacity)`, `slice(int64 offset, int64 count)`, `readonly_slice(int64 offset, int64 count)` |
| `view` | `view()`, `size()`, `get`, `set`, `slice`, `readonly_slice` |
| `readonly_view` | `readonly_view()`, `size()`, `get`, `slice` → `readonly_view` |
| `byte_order` | `little = 0`, `big = 1` |

## Consultas e permissões

`object_id` retorna uma identidade `uint64` estável para um objeto compartilhado ativo dentro de uma instância de runtime: classes, classes de host suportadas, contêineres compartilhados, canais, funções e buffers. Um identificador compartilhado nulo retorna `0`. Escalares, strings, structs, visualizações e identificadores fracos não são suportados. Um ID não mantém o objeto vivo e não é um identificador persistente nem entre runtimes.

`address_of(&value)` observa o local de armazenamento final de um alvo de referência existente, em vez do endereço de sua carga útil numérica. Getters e resultados por valor não podem fornecer esse alvo. `object_address` observa o objeto compartilhado e `data_address` observa os bytes da região. Esses números transitórios não podem ser desreferenciados em script nem salvos como identificadores duráveis. Verifique `native_addresses_available()` primeiro: a política do host pode negar endereços, e o WebAssembly não fornece endereços nativos. IDs de objeto e operações limitadas de bytes permanecem disponíveis.

## Limites e falhas

O host define cotas por buffer e de bytes retidos. Uma alocação rejeitada ou alteração estrutural preserva o buffer antigo. Gravações em massa podem ser interrompidas por cancelamento, tempo ou limites de instruções; gravações concluídas permanecem visíveis. Visualizações podem falhar com um erro de região expirada; gravações por meio de visualizações somente leitura falham; conflitos com uma concessão do host relatam `Busy`. Copie um instantâneo de bytes para persistência: instantâneos padrão de objeto não serializam identificadores de região de memória. Regiões não podem ser transferidas por meio de capturas de tarefa, argumentos, resultados ou canais.

## Execução e APIs do host

Use execução VM ou Mixed. AOT autônomo em C++, C# e Python rejeita o uso efetivo de operações ou tipos de memória; uma importação não utilizada é permitida. Integrações móveis permanecem experimentais e negam endereços nativos por padrão. Em um depurador pausado, metadados de região podem ser inspecionados, mas leituras/gravações arbitrárias de memória via DAP não estão disponíveis.

## Exemplo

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

[Tutorial passo a passo](../../../../../../Resources/Docs/Tutorials/pt-BR/standard-library/20-managed-memory.md)

## Referências de host

- [C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md)
- [C#](../../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/memory.md)
- [Python](../../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/memory.md)
- [Interop](../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md)
- [WebAssembly](../../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md)


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../../en-US/standard-library/memory.md) · [de-DE](../../de-DE/standard-library/memory.md) · [es-ES](../../es-ES/standard-library/memory.md) · [fr-FR](../../fr-FR/standard-library/memory.md) · [it-IT](../../it-IT/standard-library/memory.md) · [ja-JP](../../ja-JP/standard-library/memory.md) · [ko-KR](../../ko-KR/standard-library/memory.md) · [pt-BR](memory.md) · [ru-RU](../../ru-RU/standard-library/memory.md) · [zh-CN](../../zh-CN/standard-library/memory.md) · [zh-TW](../../zh-TW/standard-library/memory.md)
