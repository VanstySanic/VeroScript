# Enumeraciones

Una enumeración representa un conjunto finito de valores enteros con nombre. VeroScript admite enumeraciones ordinarias y enumeraciones con ámbito (`enum class`), y permite especificar explícitamente el tipo entero subyacente.

## Declaración de una enumeración

Los miembros de una enumeración ordinaria comienzan en `0` de forma predeterminada y los miembros siguientes se incrementan en uno:

```VeroScript
enum State
{
	Stopped,
	Running,
	Paused
};
```

También pueden asignarse valores enteros explícitos a los miembros. Un miembro sin valor explícito continúa desde el miembro anterior:

```VeroScript
enum ErrorCode
{
	None = 0,
	NotFound = 404,
	Timeout = 408
};
```

Los valores de los miembros de enumeración deben ser expresiones constantes enteras representables por el tipo subyacente. Se admiten la aritmética comprobada, enumeradores anteriores y [llamadas `constexpr`](../language-reference/constexpr.md) cualificadas; las referencias hacia adelante, los ciclos y el desbordamiento son errores.

## Enumeraciones con ámbito

Usa `enum class` para mantener los miembros dentro del ámbito del tipo de enumeración:

```VeroScript
enum class RunState : uint8
{
	Stopped = 0u,
	Running = 1u
};

RunState state = RunState::Running;
```

Los miembros de una enumeración con ámbito no se introducen como nombres sin cualificar en el ámbito envolvente. Esto convierte a `enum class` en una buena opción cuando los nombres de miembros pueden colisionar o cuando distintos tipos de enumeración deben mantenerse claramente diferenciados. El acceso cualificado a miembros de enumeración requiere `Type::Member` (`Type.Member` se rechaza).

Los miembros de una enumeración ordinaria pueden usarse directamente:

```VeroScript
State state = Running;
```

## Tipos enteros subyacentes

Cuando no se especifica ningún tipo subyacente, una enumeración usa `int` de forma predeterminada. Para controlar explícitamente su rango representable, utiliza tipos enteros de ancho fijo como `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32` e `int64`:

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

Un tipo subyacente sin signo no puede representar valores negativos. Una vez especificado un tipo subyacente, cada valor de miembro debe caber dentro del rango de ese tipo.

## Uso de valores de enumeración

Los valores de enumeración pueden compararse y usarse como claves o elementos en contenedores:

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

Las enumeraciones son adecuadas para conjuntos finitos y estables de estados. En un `enum class`, conserva su semántica de tipo de enumeración en lugar de tratarlo como un entero arbitrario que pueda mezclarse libremente con valores no relacionados.

## Exportación de una enumeración

Una enumeración puede exportarse para que otros módulos la usen mediante `import`:

```VeroScript
export enum class Operation : uint8
{
	Add = 1u,
	Multiply = 2u
};
```

Después de importar el módulo, usa el nombre completo del tipo de enumeración para acceder a los miembros con ámbito:

```VeroScript
Operation operation = Operation::Add;
```

Los tipos anidados, las declaraciones locales, las reglas de acceso y los argumentos genéricos segmentados se describen en [Ámbitos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/enums.md) · [de-DE](../../de-DE/language-basics/enums.md) · [es-ES](enums.md) · [fr-FR](../../fr-FR/language-basics/enums.md) · [it-IT](../../it-IT/language-basics/enums.md) · [ja-JP](../../ja-JP/language-basics/enums.md) · [ko-KR](../../ko-KR/language-basics/enums.md) · [pt-BR](../../pt-BR/language-basics/enums.md) · [ru-RU](../../ru-RU/language-basics/enums.md) · [zh-CN](../../zh-CN/language-basics/enums.md) · [zh-TW](../../zh-TW/language-basics/enums.md)
