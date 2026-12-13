# Frontend C#

`VeroScriptCSharpFrontend` é o frontend semântico de declarações C# usado pelo
gerador de vinculações C#. Ele utiliza Roslyn internamente, mas publica um modelo de
declarações pertencente ao VeroScript, de modo que os consumidores não dependam da
sintaxe do Roslyn nem dos ciclos de vida de seus objetos semânticos em sua fronteira pública.

## Modelo de declarações

O frontend aceita múltiplos arquivos-fonte e registra declarações parciais, namespaces,
classes, structs, interfaces, records, enums, delegates, campos, propriedades, eventos,
construtores, métodos, operadores, atributos, documentação XML, formato de tipos genéricos,
localizações de origem e metadados de parâmetros e retorno `ref`/`in`/`out`. Os IDs de
diagnóstico e localizações de origem do Roslyn são preservados para ferramentas posteriores.

O mapeamento de tipos cobre primitivos C#, arrays unidimensionais, `List<T>`,
`Dictionary<TKey,TValue>`, `SortedDictionary<TKey,TValue>`, `HashSet<T>`, `Queue<T>`,
`Stack<T>`, enums declarados e tipos de host conhecidos explicitamente. Tipos anuláveis,
ponteiros, delegates, `dynamic`, tipos não resolvidos e parâmetros de tipo abertos falham de
forma fechada (fail closed) em vez de perderem sua semântica.

A acessibilidade de propriedades e tipos aninhados é avaliada de forma independente. Tipos
base implícitos do CLR são distinguidos da herança escrita pelo usuário para que um consumidor
de vinculação não exponha mutação privada nem confunda `System.ValueType` com uma classe base
do host.

## Relação com o BindGen e o Transpiler

Este módulo é uma biblioteca semântica em tempo de compilação, não o SDK de runtime gerenciado
nem um motor de execução VeroScript. `VeroScriptCSharpBindGen` consome seu modelo para
produzir Binding Catalogs, código-fonte de registro ao vivo e código-fonte de ponte AOT.
`VeroScriptCSharpTranspiler` consome o mesmo modelo para conversão estrita de código-fonte
C# para VeroScript e mapas de origem. O Roslyn é uma dependência de compilação/ferramentas
apenas do frontend; o SDK de runtime permanece sem dependências e compatível com NativeAOT.

Use o frontend diretamente quando uma ferramenta de compilação precisar da estrutura de
declarações ou de diagnósticos de código-fonte. Use a CLI do BindGen quando o resultado
precisar ser consumido pela compilação do VeroScript ou pelo registro do host.

## Aridade genérica de contêineres padrão

<a id="container-mapping-arity"></a>

O mapeamento de contêineres padrão exige a aridade genérica declarada: um argumento para `List<T>`, `HashSet<T>`, `Queue<T>` e `Stack<T>`, e dois para `Dictionary<TKey,TValue>` e `SortedDictionary<TKey,TValue>`. Um tipo personalizado de mesmo nome com aridade diferente não é convertido em um contêiner embutido malformado; ele precisa de um mapeamento explícito de host conhecido ou falha com `VSCF2008`.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
