# Enum

Un enum rappresenta un insieme finito di valori interi dotati di nome. VeroScript supporta gli enum ordinari e gli enum con scope (`enum class`), e consente di specificare esplicitamente il tipo intero sottostante.

## Dichiarare un enum

I membri di un enum ordinario partono da `0` per impostazione predefinita, e i membri successivi aumentano di uno:

```VeroScript
enum State
{
	Stopped,
	Running,
	Paused
};
```

Ai membri possono anche essere assegnati valori interi espliciti. Un membro privo di valore esplicito prosegue a partire dal membro precedente:

```VeroScript
enum ErrorCode
{
	None = 0,
	NotFound = 404,
	Timeout = 408
};
```

I valori dei membri di un enum devono essere espressioni costanti intere rappresentabili dal tipo sottostante. Sono supportati l'aritmetica controllata, gli enumeratori precedenti e le [chiamate `constexpr` qualificate](../language-reference/constexpr.md); i riferimenti in avanti, i cicli e l'overflow sono errori.

## Enum con scope

Usa `enum class` per mantenere i membri all'interno dello scope del tipo enum:

```VeroScript
enum class RunState : uint8
{
	Stopped = 0u,
	Running = 1u
};

RunState state = RunState::Running;
```

I membri di un enum con scope non vengono introdotti come nomi semplici nello scope contenitore. Questo rende `enum class` una buona scelta quando i nomi dei membri possono entrare in conflitto o quando tipi enum diversi devono rimanere chiaramente distinti. L'accesso qualificato ai membri di un enum richiede `Type::Member` (`Type.Member` viene rifiutato).

I membri di un enum ordinario possono essere usati direttamente:

```VeroScript
State state = Running;
```

## Tipi interi sottostanti

Quando non viene specificato alcun tipo sottostante, un enum usa `int` per impostazione predefinita. Per controllarne esplicitamente l'intervallo rappresentabile, usa tipi interi a larghezza fissa come `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32` e `int64`:

```VeroScript
enum class ByteState : uint8
{
	Empty = 0u,
	Full = 1u
};

enum class SignedLimit : int16
{
	Minimum = -32768,
	Maximum = 32767
};
```

Un tipo sottostante senza segno non può rappresentare valori negativi. Una volta specificato un tipo sottostante, ogni valore membro deve rientrare nell'intervallo di quel tipo.

## Usare i valori enum

I valori enum possono essere confrontati e utilizzati come chiavi o elementi nei contenitori:

```VeroScript
enum class RunState : uint8
{
	Stopped = 0u,
	Running = 1u,
	Paused = 2u
};

map<RunState, string> labels = map<RunState, string>();
labels[RunState::Running] = "running";

set<RunState> states = set<RunState>();
states.add(RunState::Paused);
```

Gli enum sono adatti per insiemi finiti e stabili di stati. Per un `enum class`, preserva la sua semantica di tipo enum invece di trattarlo come un intero arbitrario da mescolare liberamente con valori non correlati.

## Esportare un enum

Un enum può essere esportato per l'uso da parte di altri moduli tramite `import`:

```VeroScript
export enum class Operation : uint8
{
	Add = 1u,
	Multiply = 2u
};
```

Dopo aver importato il modulo, usa il nome completo del tipo enum per accedere ai membri con scope:

```VeroScript
Operation operation = Operation::Add;
```

I tipi annidati, le dichiarazioni locali, le regole di accesso e gli argomenti generici segmentati sono descritti in [Scope dei tipi](scope.md).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/enums.md) · [de-DE](../../de-DE/language-basics/enums.md) · [es-ES](../../es-ES/language-basics/enums.md) · [fr-FR](../../fr-FR/language-basics/enums.md) · [it-IT](enums.md) · [ja-JP](../../ja-JP/language-basics/enums.md) · [ko-KR](../../ko-KR/language-basics/enums.md) · [pt-BR](../../pt-BR/language-basics/enums.md) · [ru-RU](../../ru-RU/language-basics/enums.md) · [zh-CN](../../zh-CN/language-basics/enums.md) · [zh-TW](../../zh-TW/language-basics/enums.md)
