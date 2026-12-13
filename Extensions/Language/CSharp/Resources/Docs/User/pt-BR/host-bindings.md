# Vinculações do host em C#

Registre as declarações do host antes de carregar o código-fonte que as utiliza. A API
gerenciada descreve assinaturas recursivamente com `VeroScriptNativeType`; anotações de
callback ou reflexão em C# não substituem uma assinatura VeroScript explícita.

## Descrições de tipos nativos

`VeroScriptNativeType` suporta `Void`, todos os tipos inteiros e de ponto flutuante de largura
fixa, `Bool`, `String`, `HostObject`, `Enum`, contêineres e `Function`. Tipos de contêiner e
função usam `TypeArguments`. Nomes de função na fronteira nativa usam assinaturas canônicas
como `fn(int)->int`, enquanto o código-fonte VeroScript escreve o mesmo tipo como
`function(int)->int`.

`VeroScriptNativeParameter` combina um tipo com `None`, `Ref` ou `ConstRef`. Use `Ref` apenas
quando o callback gravar de volta no armazenamento do script.

A superfície de registro inclui a API compacta `RegisterFunction` e os métodos voltados a
metadados `RegisterHostFunction`, `RegisterAnnotation`, `RegisterHostType`,
`RegisterHostMember`, `RegisterHostProtocol`, `RegisterTypeAlias`,
`RegisterGenericHostTypeTemplate` e `InstantiateGenericHostType`. Registre as declarações
antes de carregar o código-fonte que faz referência a elas.

## Funções e callbacks

```CSharp
session.RegisterFunction(
	"host_double",
	VeroScriptNativeType.Int32,
	[VeroScriptNativeType.Int32],
	(context, result) =>
	{
		result.Set(context.GetArgument(0).GetInt32() * 2);
	});
```

O callback recebe um `VeroScriptCallContext` e um valor de retorno emprestado. Use
`GetArgument` para argumentos somente leitura e `GetMutableArgument` para uma referência
mutável declarada. `InvokeFunction` e `InvokeCallable` podem chamar destinos de script a
partir de um callback. `ArgumentCount`, `ProgramGeneration` e `GetHostThis` expõem o contexto
do callback; grave o valor de retorno na visualização fornecida e chame `context.SetError(...)`
para uma falha deliberada. Exceções gerenciadas são traduzidas em falhas de callback.

Quando um script aninhado chama `exit(code)`, `InvokeFunction` e `InvokeCallable` lançam `VeroScriptExitException` com o `ExitCode` exato, incluindo zero. A sessão externa relata a mesma saída em seu `VeroScriptRunResult`. O encerramento preserva as posições de argumentos `ref` da chamada aninhada.

Para metadados mais ricos, use `VeroScriptHostFunctionDefinition`, incluindo documentação,
nomes e documentação de parâmetros, anotações, parâmetros de tipo e sinalizadores genéricos
de objeto do host.

## Tipos e membros do host

`VeroScriptHostTypeDefinition` descreve tipos de host enum, struct e class.
`VeroScriptHostMemberDefinition` registra construtores, métodos, métodos estáticos,
propriedades, campos, constantes estáticas, membros de enum e operadores. Membros podem
descrever métodos const, receptores mutáveis, metadados de parâmetros, anotações e
documentação de retorno.

Tipos genéricos do host usam `VeroScriptGenericHostTypeContext`. Uma fábrica recebe os
argumentos de tipo concretos e pode adicionar membros ou instalar protocolos de clonagem,
igualdade, hash e subclasse. Os callbacks de protocolo são retidos pela sessão. O contexto da
fábrica expõe `ArgumentCount`, `GetArgument`, `SetType`, `AddMember`, `SetProtocol` e
`SetError`; seus argumentos emprestados são válidos apenas durante o callback da fábrica.

## Interceptação e mutação

Um interceptador de instância recebe um método resolvido e os argumentos. Instale-o com
`SetInstanceCallInterceptor`. Ele pode retornar `Unhandled`, fornecer um resultado substituto,
chamar `Proceed` ou retornar `Failed`. Use `CallMethodBypassingInterceptor` quando uma
operação do host precisar evitar o interceptador. `VeroScriptInterceptContext` expõe
`Receiver`, `ArgumentCount`, `GetTarget`, `GetArgument`, `Proceed` e `SetError`; seu receptor
e argumentos são emprestados apenas para o escopo do callback.

Manipuladores de mutação são instalados com `SetMutationHandler` e observam escritas em campos
e adições, remoções, atribuições e limpezas em contêineres. Visualizações de mutação são
valores emprestados com escopo de callback. Uma notificação não pode reverter uma mutação que
já foi concluída.

## Serialização e referências

`RegisterExternalSerializer` instala callbacks externos de persistência. `SerializeObject` e
`DeserializeObject` trocam uma carga útil arbitrária de bytes com uma versão de codificação,
enquanto `ApplyClassDefaults` aplica padrões registrados após a criação ou carregamento de
objetos. `EnumerateObjectReferences` visita referências de script e do host; valores
emprestados expiram após cada callback visitante. `RetainCallable` cria um wrapper de callable
proprietário para uma função ou closure de script. Callbacks de serialização usam `TypeName`,
`MutationVersion`, `FieldCount`, `GetField` e `SetBytes` no lado de serialização, e
`EncodedVersion`, `GetBytes`, `AddField` e `SetError` no lado de desserialização.

Esses recursos destinam-se à persistência e ao gerenciamento de grafos de objetos. Eles não
tornam confiáveis os bytes de pacotes nem as bibliotecas do host; valide separadamente a
identidade esperada do pacote e a procedência das bibliotecas nativas.

## Política de nomes de anotação

`RegisterAnnotation` usa `VeroScriptAnnotationDefinition.CaseSensitive = true` por padrão.
Defina-o como `false` para dobrar letras ASCII (case-folding) no nome de uma anotação. Nomes
de argumentos e chaves de metadados permanecem exatos, e a reflexão retém a grafia de origem.
Registros sobrepostos exatos e com dobramento de caixa falham sem alterar o catálogo;
`ExportBindingsJson()` preserva `caseSensitive`. O registro também fornece documentação para
compilação, reflexão e ferramentas; processadores são instalados separadamente. Implante o
adaptador com o SDK nativo atual correspondente, cujo descritor de anotação inclui o campo de
política de nomes.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/host-bindings.md) · [de-DE](../de-DE/host-bindings.md) · [es-ES](../es-ES/host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](../it-IT/host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
