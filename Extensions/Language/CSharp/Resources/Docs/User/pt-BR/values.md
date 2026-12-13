# Valores e propriedade em C#

`VeroScriptValue` é proprietário de um identificador de valor Interop independente; ele não é um objeto filho da sessão.
Descarte valores proprietários após o uso; `Clone()` cria outro identificador proprietário de acordo com a semântica de clonagem do runtime, sem prometer uma cópia profunda.
`Reset()` substitui o valor atual por um valor vazio. As instâncias não são seguras para
mutação ou descarte concorrente.

## Cargas úteis dependentes de módulo

Um identificador proprietário não torna sua carga útil independente de uma sessão. Objetos e
funções de script, bem como contêineres mutáveis com posições de valor de módulo, permanecem
confinados à thread criadora da sessão e tornam-se indisponíveis quando ela é fechada, mesmo
se estiverem vazios. O armazenamento criado pelo host com essas posições vincula-se quando
usado pela primeira vez por uma sessão; aliases compartilhados existentes seguem essa
propriedade. `Clone()` não remove essas restrições. Callbacks de workers da VM podem exportar
apenas valores proprietários independentes; contêineres vazios com posições de variant/função
não podem ser clonados para armazenamento proprietário externo. Retornos emprestados privados
de callbacks ainda podem encaminhar valores dentro do worker. Descarte identificadores
proprietários após o uso, inclusive após o fechamento de sua sessão.

## Valores escalares

A API de valores mantém distintas as larguras numéricas:

| Método Set | Método Get | Tipo no script |
| --- | --- | --- |
| `Set(sbyte)` | `GetInt8()` | `int8` |
| `Set(byte)` | `GetUInt8()` | `uint8` |
| `Set(short)` | `GetInt16()` | `int16` |
| `Set(ushort)` | `GetUInt16()` | `uint16` |
| `Set(int)` | `GetInt32()` | `int32` |
| `Set(uint)` | `GetUInt32()` | `uint32` |
| `Set(long)` | `GetInt64()` | `int64` |
| `Set(ulong)` | `GetUInt64()` | `uint64` |
| `Set(float)` | `GetFloat()` | `float` |
| `Set(double)` | `GetDouble()` | `double` |
| `Set(bool)` | `GetBool()` | `bool` |
| `SetString` | `GetString` | `string` |
| `SetWideString` | `GetWideString` | `wstring` |

`SetEnum(typeName, value)` e `GetEnum()` lidam com valores de enum tipados. `Kind` e
`TypeName` descrevem a representação atual do valor.

`SetNull()` cria o valor `nullptr` do script. `IsNull` testa apenas esse valor; após
`Reset()`, `Kind` é `Invalid` e `IsNull` é `false`. Acessar um wrapper descartado lança
`ObjectDisposedException`. Chamadas nativas tipadas podem normalizar um valor nulo de objeto
do host para a referência anulável declarada do host; a API receptora ainda decide se nulo é
permitido por sua assinatura.

Use `Set(VeroScriptValue)` ao atribuir um valor completo de runtime em vez de um escalar.
Isso preserva a semântica de identidade de runtime de contêineres, objetos do host, callables
e canais. O destino deve ser gravável; valores emprestados somente leitura não podem ser
usados como destino.

## Contêineres

Use `SetArray`, `SetSequence`, `SetMap`, `SetSet` e `SetChannel` com nomes de tipo explícitos.
`VeroScriptValueKind` distingue `Array`, `Queue`, `PriorityQueue`, `Stack`, `Deque`, `Map`,
`OrderedMap`, `MultiMap`, `OrderedMultiMap`, `Set`, `MultiSet`, `OrderedMultiSet`, `Channel`,
arrays nativos e outros valores de runtime. As sobrecargas sensíveis ao tipo
`SetSequence(kind, ...)`, `SetMap(kind, ...)` e `SetSet(kind, ...)` selecionam o contêiner de
runtime exato. `SetMap(kind, ...)` aceita `Map`, `OrderedMap`, `MultiMap` ou
`OrderedMultiMap`; `SetSet(kind, ...)` aceita `Set`, `MultiSet` ou `OrderedMultiSet`.

Mapas comuns substituem uma chave repetida, enquanto multimapas preservam cada associação
chave/valor. Conjuntos comuns removem elementos repetidos, enquanto multiconjuntos preservam
sua multiplicidade. Uma fila de prioridade normaliza sua entrada de acordo com o contrato de
fila de prioridade do runtime; suas operações `top` e `pop` expõem primeiro o elemento de
maior prioridade.

`SequenceCount` e `GetSequenceElement` acessam valores de sequência. `MapCount` e
`TryGetMapValue` leem mapas. `SetCount` e `SetContains` consultam conjuntos. `EnumerateMap` e
`EnumerateSet` visitam instantâneos somente leitura quando o runtime carregado anuncia
`VeroScriptCapabilities.ContainerEnumeration`.

```CSharp
using var key = new VeroScriptValue();
key.SetString("answer");
using var number = new VeroScriptValue();
number.Set(42);
using var map = new VeroScriptValue();
map.SetMap("string", "int", [key], [number]);

map.EnumerateMap((entryKey, entryValue) =>
{
	Console.WriteLine(entryKey.GetString());
	Console.WriteLine(entryValue.GetInt32());
});
```

Os parâmetros de chave e valor de um callback de enumeração são instâncias de
`VeroScriptBorrowedValue`. Eles expiram quando essa invocação de callback retorna; chame
`Clone()` dentro do callback se um valor precisar ser retido.

Canais expõem `ChannelSend`, `ChannelTrySend`, `ChannelSendFor`, `ChannelReceive`,
`ChannelTryReceive`, `ChannelReceiveFor` e `ChannelClose`. `ChannelTrySend` retorna `bool`;
`ChannelSendFor` aceita um tempo limite em milissegundos. Os métodos de recebimento não
bloqueantes e com tempo limite retornam um valor proprietário ou `null`. `ChannelCount`,
`ChannelCapacity` e `IsChannelClosed` relatam o estado do canal. Um recebimento bloqueante
segue o contrato de canal do runtime e não deve ser usado enquanto a thread criadora precisar
permanecer responsiva. Operações de canal são sincronizadas pelo runtime e podem ser
executadas em múltiplas threads enquanto o wrapper permanecer um canal; não o redefina,
substitua ou descarte concorrentemente.

## Objetos do host

`SetHostObject(typeId, typeName, managedObject)` enraíza uma carga útil gerenciada enquanto o
valor nativo a retém. A sobrecarga que aceita `Func<string, bool> isType` pode relatar
subtipos de host compatíveis durante a validação de sobrecarga e de tipo. `GetHostObject()`
retorna `VeroScriptHostObjectInfo`; `GetHostObject<T>()` verifica o tipo gerenciado.

## Valores emprestados e callables

`VeroScriptBorrowedValue` é válido apenas para o escopo do callback atual. Ele é usado para
valores de retorno de callbacks nativos, argumentos de callbacks, eventos de mutação,
enumeração de contêineres e visitantes de referências. Nunca o armazene; clone-o quando o
valor precisar sobreviver ao callback.

`VeroScriptCallable` é uma função ou closure de script retida e proprietária. Descarte-a após
o uso. A invocação é sincronizada, mas a invocação restrita à thread criadora é o padrão; opte
pela invocação entre threads apenas quando o callable e todo o estado associado do host forem
seguros. Com `RetainCallable(..., ownerThreadOnly: false)`, o host deve serializar a invocação
com todas as outras operações na sessão associada; o bloqueio interno do callable não protege
toda a sessão.

## Propriedade de thread em callbacks

Use contextos e valores emprestados apenas na thread que executa seu callback atual. Isso inclui funções nativas, interceptadores, fábricas genéricas, serialização, mutações e visitantes de contêineres/referências. O acesso a partir de outra thread lança `VeroScriptException` com `WrongThread`; o acesso após o retorno do callback lança `InvalidOperationException`. Clone uma carga útil independente permitida na thread do callback antes de transferi-la para outra thread; a clonagem não desvincula cargas úteis dependentes de módulo.

## APIs numéricas exatas

O C# mantém os resultados `bigint`/`rational` do Core como valores de host `VeroScriptValue` opacos. `VeroScriptCapabilities.Numerics` relata o recurso nativo; ele não adiciona conversão automática para `System.Numerics.BigInteger` nem um serviço numérico gerenciado público. Use funções de script tipadas ou a ABI C nativa pública para essa integração.

<a id="managed-call-lifetime"></a>

## Ciclo de vida de chamadas gerenciadas

Operações nativas retêm os wrappers gerenciados de valor/pacote que fornecem seus identificadores até que a chamada e a cópia da visualização nativa retornada terminem. Isso inclui valores produzidos por um indexador de `IReadOnlyList<VeroScriptValue>` e receptores de operações bloqueantes de canal ou visitantes. Os wrappers retidos são instantâneos: substituir uma posição de array de argumento durante um callback não redireciona a regravação nativa de `ref`/`out` para o substituto. Essas garantias de ciclo de vida não permitem descarte explícito concorrente nem estendem escopos de callbacks emprestados.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/values.md) · [de-DE](../de-DE/values.md) · [es-ES](../es-ES/values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](../it-IT/values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
