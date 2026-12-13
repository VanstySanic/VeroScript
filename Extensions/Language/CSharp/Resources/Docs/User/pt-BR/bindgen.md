# C# BindGen

`VeroScriptCSharpBindGen` consome o modelo semântico do frontend C# e emite metadados do Binding Catalog v1. As saídas opcionais são o registro ao vivo sem reflexão para `VeroScriptCSharp`, uma referência de API e uma ponte AOT para programas C# gerados.

## Escolha das saídas

A CLI exige `--catalog`. `--registration`, `--aot-bridge`, `--api-reference` e `--api-reference-dir` selecionam saídas adicionais; omita as opções de registro e ponte para gerar somente metadados. Um Catálogo descreve o contrato de vinculação e não instala callbacks executáveis. Compile o registro ao vivo com `VeroScript.CSharp`. Compile a ponte AOT com as declarações gerenciadas originais e o programa C# gerado; esse caminho usa chamadas diretas sem reflexão nem `VeroScriptInterop`.

A biblioteca possui padrões diferentes: `CSharpBindGenOptions.EmitRegistrationSource` e `EmitApiReference` são `true`, enquanto `EmitAotBridgeSource` é `false`. Para gerar metadados sem nenhum adaptador executável, defina explicitamente tanto `EmitRegistrationSource=false` quanto `EmitAotBridgeSource=false`. Uma limitação de um adaptador opcional não torna automaticamente os metadados correspondentes do Catálogo não suportados.

## Regras compartilhadas de entrada

Classes públicas, structs, enums e membros públicos são considerados por padrão. `--require-attribute` seleciona tipos marcados com `[VeroScriptBinding]`; `[VeroScriptIgnore]` exclui declarações. Tipos ou membros genéricos do host, async, ponteiros, tipos anuláveis ou delegates, parâmetros opcionais ou `params`, operadores, retornos por referência, campos por referência, indexadores, membros `required` e sobrecargas não representáveis são rejeitados. Construtores de classes abstratas são omitidos. Restrições adicionais específicas de cada saída são descritas abaixo.

### Chaves de contêineres

Chaves de mapas e mapas ordenados, bem como elementos de conjuntos, podem ser `sbyte`, `int`,
`uint`, `long`, `ulong`, `string` ou um enum declarado. `sbyte` é mapeado para o `char` de 8
bits com sinal do VeroScript; outros formatos de chave falham antes que um Binding Catalog
chegue ao importador de runtime.

## Limites do registro ao vivo

Contêineres gerados para registro ao vivo são arrays/listas, mapas, conjuntos, filas ou pilhas de um nível com elementos escalares, string ou enum declarado. Chaves de mapa e elementos de conjunto também devem satisfazer as regras de chave acima. Contêineres aninhados e elementos de objeto do host não são suportados por este gerador. Multimapas, multiconjuntos, filas de prioridade e deques exigem a API de valores do SDK ou um wrapper explícito do host.

O registro ao vivo rejeita campos, propriedades e métodos estáticos de contêiner com `VSCB3004`. Ele também rejeita structs que expõem campos de instância públicos, propriedades ou métodos que não sejam construtores com `VSCB3001`, incluindo membros de instância somente leitura. Essas são restrições do gerador ao vivo: a geração somente de metadados e a ponte AOT têm suas próprias verificações. A ponte AOT rejeita métodos públicos de instância de structs, campos de instância graváveis e setters públicos comuns com `VSCB3006`, porque não consegue preservar a regravação em receptores encaixotados (boxed); consulte [C# AOT](aot.md).

## Comando para arquivo único

```powershell
veroscript-csharp-bindgen HostApi.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference generated/Bindings.vs.txt
```

## Comando de projeto e saídas

```powershell
veroscript-csharp-bindgen Models/A.cs Models/B.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference-dir generated/api `
  --manifest generated/bindings.manifest.json
```

O modo de projeto mescla declarações parciais, atribui referências estáveis às entradas e prepara todas as saídas selecionadas antes da substituição. Um erro de geração deixa as saídas existentes intactas; uma falha de gravação aciona uma restauração de melhor esforço. `--reference` pode ser repetido. `--language-version` seleciona a versão da sintaxe C# e tem como padrão `latest`. `--api-reference` e `--api-reference-dir` são mutuamente exclusivos. Para combinar arquivos de referência de API com `--manifest`, use `--api-reference-dir`; `--manifest` sozinho não exige saída de referência de API.

## Limites de execução

Callbacks ao vivo podem ser executados concorrentemente em workers da VM; sincronize o estado compartilhado do host. A ponte AOT chama as declarações gerenciadas diretamente. Mantenha juntos o Catálogo, a ponte, as declarações originais e o programa gerado da mesma geração.

## Limites de contêineres gerados

Metadados do Binding Catalog podem descrever mapas ordenados. O registro ao vivo rejeita `SortedDictionary<TKey, TValue>` com `VSCB3002`, e a ponte AOT gerada o rejeita com `VSCB3003`; use um wrapper explícito do host para integração executável. O marshaling de contêineres ao vivo cria instantâneos gerenciados: apenas parâmetros `ref`/`out` são regravados após um callback bem-sucedido. Mutações em contêineres passados por valor não atualizam o contêiner do script. Pontes AOT passam contêineres gerenciados suportados diretamente e preservam sua identidade de objeto.

## Caminhos de saída vinculados

No Windows, aliases de caminho `\\?\`, `\\.\` e GUID de volume são comparados por sua localização final no sistema de arquivos. Esses aliases não podem contornar as mesmas verificações; caminhos de saída distintos continuam suportados.

As CLIs do BindGen e do Transpiler resolvem links simbólicos de diretórios e arquivos existentes antes de preparar a saída. Caminhos através de links simbólicos ou junções do Windows não podem sobrescrever uma fonte de entrada nem nomear a mesma saída duas vezes. Saídas distintas dentro de diretórios vinculados continuam suportadas.

Classes abstratas do host mantêm métodos suportados e instâncias retornadas por fábrica; seus construtores são omitidos do Catálogo, do registro ao vivo e da ponte AOT. Tipos aninhados que dependem de um tipo externo genérico são rejeitados com `VSCB1001`, incluindo exportações selecionadas por atributo.

Parâmetros AOT `ref`, `out`, `in` e `ref readonly` preservam armazenamento compartilhado para escalares diretamente compatíveis e contêineres suportados. Parâmetros por referência que exigem conversão de representação de string, caractere, enum ou objeto do host falham com `VSCB3007`; gere o Catálogo com `EmitRegistrationSource=false` e `EmitAotBridgeSource=false` para fornecer uma ponte parcial explícita.

## Colisões de nomes de saída

Nomes de referência de API do BindGen são comparados sem distinção entre maiúsculas e minúsculas em todos os hosts. Entradas com o mesmo nome-base recebem hashes de caminho estáveis; qualquer colisão restante recebe um sufixo numérico. A alocação segue a ordem dos caminhos de entrada, portanto reordenar a lista de entradas não altera esses nomes. Use os registros de referência de API retornados ou o manifesto para localizar os arquivos `.api.vs.txt` gerados.

<a id="binding-marker-attributes"></a>

Atributos marcadores pertencem às declarações de entrada; o SDK não injeta suas definições. As opções da biblioteca têm como padrão `BindingAttributeName="VeroScriptBindingAttribute"` e `IgnoreAttributeName="VeroScriptIgnoreAttribute"`, e podem selecionar nomes equivalentes. O registro ao vivo gerado tem como padrão `VeroScript.GeneratedBindings.VeroScriptCSharpBindings`; `RegistrationNamespace` e `RegistrationClassName` o personalizam. Esses nomes não habilitam o registro quando essa saída está desabilitada.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
