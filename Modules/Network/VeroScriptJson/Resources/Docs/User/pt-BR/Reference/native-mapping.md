# Mapeamento em C++

Inclua `VeroScriptJsonMapping.h` e vincule `VeroScript::Json`; nenhum Core é necessário. Registre campos e propriedades explicitamente com `TObjectMapping<T>` e chame `TryEncode/TryDecode`. A saída só muda em caso de sucesso. Decode prepara as conversões antes da construção e atribuição normais; um tipo sem construtor padrão pode fornecer uma fábrica `shared_ptr<T>`. Efeitos colaterais de construtores, propriedades ou conversores fora do resultado não são revertidos.

Nomes de campo permitem UTF-8 válido e NUL; caminhos usam escape RFC 6901. Campos desconhecidos falham, a menos que `bIgnoreUnknownFields` esteja ativo; `FFieldOptions` controla required/ignore/serialize/deserialize. Um campo somente de saída na entrada falha; campos ignorados são pulados. Direções duplicadas ou conflitantes falham no registro. Adicione campos da base explicitamente; membros estáticos e propriedades não são refletidos automaticamente, e apenas acessores Property registrados são executados.

Booleanos, inteiros de até 64 bits, pontos flutuantes finitos e strings UTF-8 de propriedade própria preservam seu tipo JSON. Inteiros não passam por double. `bExactFloatingPoint` rejeita arredondamento; caso contrário, o arredondamento verificado de ponto flutuante é permitido. vector/list/deque/arrays fixos mapeiam para arrays, com verificação de tamanhos fixos. set rejeita duplicatas, multiset as mantém; a ordem de iteração segue o contrato do contêiner. Mapas com chave string única mapeiam por padrão para objetos; outros mapas e multimapas exigem `bMapAsPairs`. optional/shared_ptr/unique_ptr aceitam null, valores comuns não. Enums registrados usam nomes, a menos que `bEnumsAsNumbers` esteja ativo, e ainda rejeitam valores não registrados. Tipos não suportados e não registrados falham em vez de emitir objetos vazios.

`RegisterConverter<T>` fornece callbacks tipados de encode/decode/Schema. `FMappingContext::Encode/Decode/Schema` recursivo compartilha caminho, orçamento e cancelamento. Cada chamada congela um snapshot do registro; cópias do registro compartilham o estado de registro, mas a substituição não altera uma chamada ativa. O Owner do conversor deve reter código, destrutor e RTTI. shared_ptrs mapeados retornados e aninhados retêm o conjunto de conversores da chamada, incluindo cópias e aliases, após a destruição do registro ou do objeto externo. Mover objetos por valor ou usar outro bloco de controle exige seu próprio proprietário de código. O Owner de RTTI da primeira chave de tipo permanece até que o registro e os snapshots desapareçam; callbacks e fábricas são destruídos antes dos Owners, fora do bloqueio do registro, inclusive em inserções com falha.

Ciclos no caminho ativo relatam `json.cycle`; compartilhamento em ramos separados repete valores, sem restauração de identidade de grafo. `TryMappingSchema<T>(Input/Output, ...)` usa os mesmos campos/direções, `$defs/$ref`, intervalos inteiros, comprimentos e enums. Schema personalizado ausente é um erro. Invariantes de construção, comparações personalizadas, unicidade de chaves em mapas de pares e conversão exata de ponto flutuante continuam sendo verificações do decodificador. `FMappingOptions::Limits` e FWork emprestado limitam bytes JSON compactos, profundidade, nós, texto e números. Erros preservam o primeiro erro/caminho; cancelamento não confirma saída.

```cpp
#include <VeroScriptJsonMapping.h>
using namespace VeroScript::Json;

struct Settings
{
	std::string Name;
	int Port = 8080;
};
FMappingRegistry registry;
FError error;
FFieldOptions required;
required.bRequired = true;
bool registered = TObjectMapping<Settings>("app::Settings")
	.Field("name", &Settings::Name, required)
	.Field("port", &Settings::Port)
	.Register(registry, error);

FJsonValue input;
std::shared_ptr<Settings> settings;
bool decoded = registered && TryParse("{\"name\":\"Vero\"}", input, error)
	&& TryDecode(input, settings, error, registry);
// Successful decoding preserves the constructed default port, 8080.
```

```cpp
FJsonValue input_schema, output_schema;
bool ok = TryMappingSchema<Settings>(EMappingDirection::Input, input_schema, error, registry)
	&& TryMappingSchema<Settings>(EMappingDirection::Output, output_schema, error, registry);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/native-mapping.md) · [de-DE](../../de-DE/Reference/native-mapping.md) · [es-ES](../../es-ES/Reference/native-mapping.md) · [fr-FR](../../fr-FR/Reference/native-mapping.md) · [it-IT](../../it-IT/Reference/native-mapping.md) · [ja-JP](../../ja-JP/Reference/native-mapping.md) · [ko-KR](../../ko-KR/Reference/native-mapping.md) · [pt-BR](native-mapping.md) · [ru-RU](../../ru-RU/Reference/native-mapping.md) · [zh-CN](../../zh-CN/Reference/native-mapping.md) · [zh-TW](../../zh-TW/Reference/native-mapping.md)
