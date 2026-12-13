# Bindings de host e catálogos de bindings

Bindings de host expõem funções, tipos, membros e metadados de um host C++ para o VeroScript. Um catálogo de bindings é uma descrição JSON dessa interface pública. A CLI pode validá-lo e formatá-lo, além de carregar um ou mais catálogos ao verificar ou executar um script.

Um catálogo é um contrato de interface. Ele não substitui o código de registro em C++ e não fornece uma implementação de runtime por si só. Uma entrada em um catálogo significa que o compilador consegue ver a entrada; o host ainda deve registrar a implementação correspondente antes que o script seja executado.

## Arquivo de catálogo e versão

O objeto de nível superior contém os campos a seguir. Os campos de array podem ser omitidos ao importar um catálogo; a exportação do host grava todos eles. O campo obrigatório `version` deve ser o inteiro `1`.

| Campo | Tipo | Descrição |
| --- | --- | --- |
| `version` | Inteiro | Versão do formato do catálogo de bindings; atualmente `1`. |
| `functions` | Array | Descrições de funções de host chamáveis a partir de scripts. |
| `genericTypeTemplates` | Array | Descrições de templates genéricos de tipos de host. |
| `types` | Array | Classes, structs e enums de host e seus membros. |
| `typeAliases` | Array | Descrições de aliases de tipo de host. |
| `annotations` | Array | Vocabulário de anotações para reflexão, ferramentas e documentação. |

Um catálogo vazio completo pode ser escrito como:

```json
{
	"version": 1,
	"functions": [],
	"genericTypeTemplates": [],
	"types": [],
	"typeAliases": [],
	"annotations": []
}
```

Salve o arquivo como `.json`. O rótulo `json` no bloco de código é apenas o rótulo de destaque de sintaxe da documentação; ele não transforma o JSON em um script `.vs`.

## Descrições de funções

Cada objeto em `functions` exige pelo menos `name`, `returnType` e `paramTypes`:

| Campo | Tipo | Obrigatório | Descrição |
| --- | --- | --- | --- |
| `name` | String | Sim | Nome visível para scripts. |
| `returnType` | String | Sim | Nome de tipo de script, como `int`, `string` ou `object`. |
| `paramTypes` | Array de strings | Sim | Tipos de parâmetro na mesma ordem do registro em C++. |
| `documentation` | String | Não | Documentação da função. |
| `paramNames` | Array de strings | Não | Nomes dos parâmetros na ordem dos parâmetros. |
| `paramDocumentation` | Array de strings | Não | Documentação dos parâmetros na ordem dos parâmetros. |
| `returnDocumentation` | String | Não | Documentação do valor de retorno. |
| `annotations` | Array de objetos | Não | Instâncias de anotação na função. |
| `paramAnnotations` | Array de arrays de objetos | Não | Anotações de parâmetro; as posições externas correspondem a `paramTypes`. |
| `returnHostTypeName` | String | Não | Nome de tipo de host ou assinatura para um retorno `object`, `enum` ou `function`. |
| `paramHostTypeNames` | Array de strings | Não | Nomes de tipos de host paralelos a `paramTypes`. |
| `returnElementTypeName` | String | Não | Tipo de elemento de um retorno de contêiner unário. |
| `paramElementTypeNames` | Array de strings | Não | Tipos de elemento de parâmetros de contêiner unário. |
| `returnKeyTypeName` | String | Não | Tipo de chave de um retorno de mapa. |
| `returnValueTypeName` | String | Não | Tipo de valor de um retorno de mapa. |
| `paramKeyTypeNames` | Array de strings | Não | Tipos de chave de parâmetros de mapa. |
| `paramValueTypeNames` | Array de strings | Não | Tipos de valor de parâmetros de mapa. |
| `paramFlags` | Array de inteiros | Não | Modos de passagem de parâmetro; se omitido, todos os parâmetros são passados por valor. |
| `typeParams` | Array de strings | Não | Parâmetros de tipo de uma função de host genérica. |
| `scriptReturnTypeName` | String | Não | Tipo de retorno usado no lado do script de uma chamada genérica. |
| `genericHostObjectCast` | Booleano | Não | Habilita conversão genérica de objeto de host para o registro genérico correspondente. |

Cada array paralelo usa as mesmas posições de parâmetro: `paramHostTypeNames[1]` e `paramFlags[1]` descrevem `paramTypes[1]`. Comprimentos ou posições inconsistentes devem ser corrigidos de acordo com o diagnóstico do validador da CLI.

### Nomes de tipos e metadados de contêiner

`returnType` e `paramTypes` usam os nomes de tipo suportados pelos bindings de host:

| Categoria de tipo | Nomes aceitos |
| --- | --- |
| Tipos primitivos e chamáveis | `void`, `bool`, `char`, `short`, `int`, `long`, `float`, `double`, `string`, `wstring`, `unsigned`, `unsigned int`, `unsigned char`, `unsigned short`, `unsigned long`, `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64`, `enum`, `function`, `fn` |
| Objeto de host | `object`, `HostObject` |
| Contêineres unários | `array`, `DynamicArray`, `set`, `DynamicSet`, `multiset`, `MultiSet`, `ordered_multiset`, `OrderedMultiSet`, `queue`, `stack`, `deque`, `channel`, `priority_queue`, `PriorityQueue` |
| Mapas | `map`, `DynamicMap`, `ordered_map`, `OrderedMap`, `multimap`, `MultiMap`, `ordered_multimap`, `OrderedMultiMap` |

Os tipos de elemento, chave e valor de contêineres são armazenados em campos de metadados separados:

| Tipo | Campos de retorno | Campos de parâmetro |
| --- | --- | --- |
| `array`, conjuntos, filas, pilhas, deques, `channel` e filas de prioridade | `returnElementTypeName` | `paramElementTypeNames` |
| `map`, `ordered_map`, `multimap` e `ordered_multimap` | `returnKeyTypeName`, `returnValueTypeName` | `paramKeyTypeNames`, `paramValueTypeNames` |
| `object`, `enum` e `function` | `returnHostTypeName` | `paramHostTypeNames` |

Por exemplo, uma função que retorna um objeto de host `Widget` e aceita `array<int>` e `map<string,double>` pode descrever seus tipos da seguinte forma:

```json
{
	"name": "inspect_widget",
	"returnType": "object",
	"paramTypes": ["array", "map"],
	"returnHostTypeName": "Widget",
	"paramElementTypeNames": ["int", ""],
	"paramKeyTypeNames": ["", "string"],
	"paramValueTypeNames": ["", "double"]
}
```

### Flags de parâmetro

Cada elemento de `paramFlags` é uma máscara de bits:

| Valor | Significado |
| --- | --- |
| `0` | Passado por valor. |
| `1` (`0x01`) | Referência não-`const`. |
| `3` (`0x01 | 0x02`) | Referência `const`. |

Outras combinações de bits são inválidas; o bit `const` só é válido junto com o bit de referência. As flags devem corresponder à assinatura C++ registrada. Um catálogo não pode transformar uma função C++ por valor em uma função por referência.

## Tipos de host e membros

Cada objeto em `types` exige `name` e `kind`. `kind` deve ser `enum`, `struct` ou `class`:

| Campo | Tipo | Descrição |
| --- | --- | --- |
| `name` | String | Nome visível para scripts. |
| `kind` | String | `enum`, `struct` ou `class`. |
| `documentation` | String | Documentação do tipo. |
| `annotations` | Array de objetos | Instâncias de anotação no tipo. |
| `inheritable` | Booleano | Se o tipo permite derivação. |
| `scopedEnum` | Booleano | Se um enum usa semântica de acesso com escopo. |
| `hasClone` | Booleano | Se o comportamento de cópia é fornecido. |
| `hasEquals` | Booleano | Se a comparação de igualdade é fornecida. |
| `hasHash` | Booleano | Se o cálculo de hash é fornecido. |
| `hasSubclass` | Booleano | Se a construção de subclasse de host é suportada. |
| `genericTemplateName` | String | Template genérico de host a partir do qual este tipo foi instanciado. |
| `genericTypeArguments` | Array de strings | Argumentos de tipo reais para o template genérico. |
| `members` | Array de objetos | Construtores, métodos, propriedades, campos ou membros de enum. |

Cada membro exige `kind`; membros comuns também exigem `name`. Os tipos de membro suportados são:

| `kind` | Significado |
| --- | --- |
| `constructor` | Construtor; seu nome pode ser uma string vazia. |
| `method` | Método de instância. |
| `staticMethod` | Método estático. |
| `propertyGetter` | Getter de propriedade. |
| `propertySetter` | Setter de propriedade. |
| `enumMember` | Membro de enum. |
| `field` | Campo de instância. |
| `staticConstant` | Constante estática. |

Os membros aceitam os campos de documentação de função, anotação, parâmetro, retorno e metadados de tipo. Além disso, suportam:

| Campo | Tipo | Descrição |
| --- | --- | --- |
| `enumValue` | Inteiro | Valor do enum; deve ser um inteiro JSON exato dentro do intervalo seguro de números JSON. |
| `enumValueInt64` | String | Valor completo de enum com sinal de 64 bits; use-o fora do intervalo exato de números JSON. |
| `operator` | Booleano | Se o membro é um operador. |
| `constMethod` | Booleano | Se o método é `const`. |
| `mutableThis` | Booleano | Se o método pode mutar o objeto atual. |
| `nativeName` | String | Nome nativo do host; o nome visível para o script é `name`. |

Os membros usam os mesmos significados para `returnType`, `paramTypes` e `paramFlags` que as funções. Use `enumMember` para entradas de enum. Para um valor fora do intervalo exato de inteiros JSON, não escreva um número JSON aproximado em `enumValue`; escreva sua representação decimal em `enumValueInt64`.

Membros que não são de enum exigem `returnType`. Construtores, métodos, métodos estáticos e setters de propriedade exigem `paramTypes`, usando `[]` para uma assinatura sem argumentos. Membros de enum exigem `enumValue` ou `enumValueInt64`.

## Templates genéricos e aliases de tipo

### `genericTypeTemplates`

Cada template genérico contém:

| Campo | Tipo | Obrigatório | Descrição |
| --- | --- | --- | --- |
| `name` | String | Sim | Nome do template. |
| `arity` | Inteiro de `1` a `255` | Sim | Número de parâmetros de tipo. |
| `documentation` | String | Não | Documentação do template. |

### `typeAliases`

Cada alias contém:

| Campo | Tipo | Obrigatório | Descrição |
| --- | --- | --- | --- |
| `name` | String | Sim | Nome do alias. |
| `typeParams` | Array de strings | Sim | Parâmetros de tipo do alias; pode estar vazio. |
| `targetTypeName` | String | Sim | Nome do tipo de destino. |
| `documentation` | String | Não | Documentação do alias. |

Por exemplo:

```json
{
	"version": 1,
	"genericTypeTemplates": [
		{ "name": "Box", "arity": 1, "documentation": "A generic host box." }
	],
	"typeAliases": [
		{
			"name": "WidgetId",
			"typeParams": [],
			"targetTypeName": "int",
			"documentation": "The identifier used by the host."
		}
	]
}
```

## Vocabulário e instâncias de anotação

O array `annotations` de nível superior é um vocabulário de anotações. Cada entrada suporta:

| Campo | Tipo | Descrição |
| --- | --- | --- |
| `name` | String | Nome da anotação. |
| `detail` | String | Descrição curta de categoria ou assinatura. |
| `documentation` | String | Documentação da anotação. |
| `arguments` | Array de objetos | Descrições de argumentos para a anotação. |
| `caseSensitive` | Booleano | Padrão `true`; `false` ignora maiúsculas/minúsculas de letras ASCII para esta definição. |
| `targets` | Inteiro | Máscara de bits de destino, padrão `131071` (todos os destinos suportados); valores válidos são de `1` a `131071`. |

Os nomes preservam sua grafia de origem. Registros sobrepostos são rejeitados quando suas grafias aceitas se intersectam. Nomes de argumentos e chaves de metadados continuam diferenciando maiúsculas e minúsculas. Cada descrição de argumento também pode conter um array `children` recursivo com o mesmo formato; ele descreve argumentos aninhados, não valores executáveis. Use `FHostBindingRegistry::RegisterAnnotation(..., Targets, CaseSensitive)` para registro nativo. Metadados de catálogo não instalam callbacks de processador.

Cada argumento de vocabulário suporta `name`, `detail` e `documentation`. Um vocabulário documenta os nomes de anotação disponíveis; ele não aplica uma anotação a uma função ou tipo automaticamente.

O campo `annotations` em uma função, tipo ou membro contém instâncias de anotação:

```json
{
	"name": "HOST_FUNCTION",
	"arguments": [
		{ "name": "Category", "value": "Examples|Math" },
		{ "name": "ReadOnly" }
	]
}
```

O campo `value` pode ser omitido. A omissão significa um argumento de sinalizador sem valor; `"value": ""` significa que o argumento tem explicitamente um valor de string vazia. Esses significados são distintos. `paramAnnotations` é um array bidimensional de instâncias de anotação de parâmetro, e suas posições externas devem corresponder a `paramTypes`.

Obtenha o [exemplo de catálogo de bindings](../../../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) na documentação integrada de Resources e salve uma cópia como `bindings.sample.json` em um diretório de trabalho gravável. Ele demonstra metadados de anotação personalizados e tipos de host; não presuma que um arquivo compactado funcional do SDK o contenha. Execute os comandos a seguir a partir desse diretório e substitua `app.vs` pelo seu próprio script.

## Validação, formatação e carregamento

A CLI fornece comandos de manutenção de catálogo:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Sem `-o` ou `--output`, `bindings format` reescreve o catálogo de entrada. Com um caminho de saída, grava nesse arquivo em vez disso. A saída padrão contém uma confirmação de gravação, não o JSON formatado; use o arquivo de saída para ler o resultado.

`validate` verifica tipos JSON, campos obrigatórios, valores de enum suportados, arrays paralelos e intervalos numéricos. `format` emite JSON no formato estável do conjunto de ferramentas. Ao formatar para um novo arquivo, use um caminho temporário e revise o resultado antes de substituir o original.

Carregue um ou mais catálogos ao verificar ou executar um script com a opção repetível `--binding-catalog`:

```powershell
veroscript --binding-catalog bindings.sample.json app.vs
```

Um catálogo importado fornece visibilidade e metadados em tempo de compilação. Descrições importadas de funções e membros não substituem callbacks de runtime; se o host não tiver registrado a implementação correspondente, o script ainda poderá falhar em tempo de execução.

O importador também impõe limites de recursos: tamanho máximo de arquivo de `128 MiB`, `4.194.304` valores JSON e profundidade de aninhamento `256`. Esses limites impedem que um catálogo consuma recursos excessivos durante a validação.

## Registrando bindings em C++

Um host incorporado normalmente usa `VeroScriptSession` para registrar bindings. A fronteira pública de registro inclui:

- `RegisterNative` para funções nativas simples ou funções estruturadas com metadados de parâmetro.
- `RegisterHostType` para classes, structs e enums de host.
- `RegisterHostMember` para construtores, métodos, membros estáticos, propriedades e campos.
- `RegisterHostOperator` para operadores em tipos de host.
- `RegisterHostTypeClone` para comportamento de cópia de tipos de host.
- `SetHostTypeInheritable` e `SetHostEnumScoped` para semântica de tipos e enums.
- `RegisterHostTypeSubclassFactory` para construir instâncias de tipos de host deriváveis.
- `RegisterGenericHostTypeTemplate` e `InstantiateGenericHostType` para templates genéricos de tipos de host.
- `GetBindingCatalog` para ler o catálogo exportado pela sessão atual.

Após o registro do host, exporte o catálogo e execute o validador da CLI para que documentação, verificação estática e registro em tempo de execução permaneçam alinhados. Membros estáticos de host normalmente são acessados como `Type.staticMethod(...)`; constantes de host usam `Type::Constant`. Para o ciclo de vida mais amplo da engine e o uso de `CheckSource`/`RunSource` ou `CheckFile`/`RunFile`, consulte [Integração de host](embedding.md).

## Argumentos anuláveis de objeto de host

Um membro estático de host cujo parâmetro explícito é um `HostObject` pode receber
`nullptr` do script. O callback recebe um identificador vazio de objeto de host e deve
verificá-lo antes de desreferenciar a carga útil. Um receptor de instância nulo continua
inválido; essa regra se aplica ao argumento explícito de uma chamada estática anulável de host.

## Princípios de compatibilidade

Um catálogo de bindings faz parte da interface pública. Adicionar uma função ou membro normalmente é uma extensão compatível; remover uma entrada, alterar um tipo de parâmetro ou flag de referência, alterar um valor de enum, alterar um nome de tipo de host ou alterar a visibilidade de um membro pode quebrar scripts. Ao atualizar um catálogo ou bindings de host, execute juntos a validação do catálogo, as verificações de script e os testes de integração do projeto de destino.

## Sobrecargas de host

<a id="host-overload-resolution"></a>

Métodos de instância/estáticos comuns de host e funções livres nativas suportam sobrecargas por tipos canônicos de parâmetro e qualificadores de referência. O registro rejeita assinaturas de parâmetro duplicadas e diferenças apenas no tipo de retorno. Chamadas usam tipos de argumento, conversões numéricas e regras de fallback de variante; candidatos com classificação igual são diagnosticados como ambíguos. Membros nomeados de host carregam identidades nativas estáveis derivadas da assinatura. Construtores e operadores mantêm seus protocolos existentes. `FindFunction` apenas por nome retorna nulo para um conjunto de sobrecargas; enumere `GetFunctions()` para inspecionar cada declaração e sua própria documentação. A exportação/importação do catálogo de bindings preserva todas as sobrecargas. Registros existentes de assinatura única usam as mesmas APIs públicas.

Omitir `ref` preserva o comportamento nativo de entrada por valor/identificador; substituir o armazenamento do chamador ainda exige `ref` explícito. Uma sobrecarga por valor vence uma entrada de referência implícita compatível. Referências explícitas preservam o tipo de armazenamento e a mutabilidade; `const ref` aceita variáveis const. Extensões de compilação preservam todas as sobrecargas. VM, Mixed, JIT e Core AOT compartilham a seleção do núcleo. A exportação de código-fonte C++ independente mantém seu contrato separado de ponte com vinculação C e relata sobrecargas nomeadas de host não suportadas com uma dica de Core AOT.

## Metadados de callback nativo

`IScriptCallInvoker::GetActiveModule()` expõe metadados semânticos emprestados e somente leitura durante o callback nativo atual. Um host de execução pode retornar `nullptr` quando indisponível. Não mantenha esse ponteiro, o invocador emprestado nem referências para dentro dos metadados após o retorno do callback; um valor retido ou proprietário de programa não estende esse contrato de empréstimo de callback.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/bindings.md) · [de-DE](../de-DE/bindings.md) · [es-ES](../es-ES/bindings.md) · [fr-FR](../fr-FR/bindings.md) · [it-IT](../it-IT/bindings.md) · [ja-JP](../ja-JP/bindings.md) · [ko-KR](../ko-KR/bindings.md) · [pt-BR](bindings.md) · [ru-RU](../ru-RU/bindings.md) · [zh-CN](../zh-CN/bindings.md) · [zh-TW](../zh-TW/bindings.md)
