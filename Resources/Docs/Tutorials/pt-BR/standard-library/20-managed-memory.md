# 20: Ler e copiar um pacote binário

Você gravará um valor de quatro bytes, o inspecionará por meio de uma visualização somente leitura e manterá um snapshot independente enquanto o buffer original cresce. Instale o Runtime com sua biblioteca padrão e escolha VM ou Mixed; AOT de código-fonte autônomo não suporta este recurso.

## 1. Salve o programa

Salve o código a seguir como `memory-packet.vs`. Aloque oito bytes zerados. Grave no deslocamento 1 em ordem big-endian, de modo que o primeiro byte do cabeçalho de quatro bytes seja 1.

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

## 2. Verifique e execute

```powershell
veroscript --backend=vm --check memory-packet.vs
veroscript --backend=vm memory-packet.vs
```

```text
1
8
16
```

O programa imprime 1, 8 e 16. A visualização compartilha os bytes do pacote; o clone possui uma cópia própria. Redimensionar o pacote para 16 expira `header`, de modo que o programa não o lê mais. O snapshot permanece com oito bytes.

## 3. Experimente você mesmo

Altere a ordem de bytes para `little` tanto na leitura quanto na gravação; o primeiro byte do cabeçalho passa a ser 4. Altere o clone para uma atribuição simples: ambos os nomes compartilham o buffer, de modo que ambos os tamanhos passam a ser 16. Por fim, crie uma nova visualização somente leitura após o redimensionamento e verifique seus bytes. Não reutilize a visualização expirada.

## 4. Escolha a operação certa

Use uma visualização para acesso limitado temporário, `clone` ou `to_array` para uma cópia e `from_array` para restaurar bytes. Não persista endereços nativos nem IDs de objetos. Para buffers e concessões pertencentes ao host, use o guia de SDK correspondente.

[Referência](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md)

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/standard-library/20-managed-memory.md) · [de-DE](../../de-DE/standard-library/20-managed-memory.md) · [es-ES](../../es-ES/standard-library/20-managed-memory.md) · [fr-FR](../../fr-FR/standard-library/20-managed-memory.md) · [it-IT](../../it-IT/standard-library/20-managed-memory.md) · [ja-JP](../../ja-JP/standard-library/20-managed-memory.md) · [ko-KR](../../ko-KR/standard-library/20-managed-memory.md) · [pt-BR](20-managed-memory.md) · [ru-RU](../../ru-RU/standard-library/20-managed-memory.md) · [zh-CN](../../zh-CN/standard-library/20-managed-memory.md) · [zh-TW](../../zh-TW/standard-library/20-managed-memory.md)
