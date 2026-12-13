# Aufzählungen

Eine Aufzählung (Enum) repräsentiert eine endliche Menge benannter Ganzzahlwerte. VeroScript unterstützt gewöhnliche Aufzählungen und bereichsgebundene Aufzählungen (`enum class`) und erlaubt die explizite Angabe des zugrunde liegenden Ganzzahltyps.

## Deklaration einer Aufzählung

Mitglieder einer gewöhnlichen Aufzählung beginnen standardmäßig bei `0`, und nachfolgende Mitglieder erhöhen sich jeweils um eins:

```VeroScript
enum State
{
	Stopped,
	Running,
	Paused
};
```

Mitgliedern können auch explizite Ganzzahlwerte zugewiesen werden. Ein Mitglied ohne expliziten Wert setzt beim vorangehenden Mitglied fort:

```VeroScript
enum ErrorCode
{
	None = 0,
	NotFound = 404,
	Timeout = 408
};
```

Werte von Aufzählungsmitgliedern müssen ganzzahlige konstante Ausdrücke sein, die vom zugrunde liegenden Typ darstellbar sind. Geprüfte Arithmetik, vorangehende Enumeratoren und qualifizierte [constexpr-Aufrufe](../language-reference/constexpr.md) werden unterstützt; Vorwärtsreferenzen, Zyklen und Überläufe sind Fehler.

## Bereichsgebundene Aufzählungen

Verwenden Sie `enum class`, um Mitglieder innerhalb des Gültigkeitsbereichs des Aufzählungstyps zu halten:

```VeroScript
enum class RunState : uint8
{
	Stopped = 0u,
	Running = 1u
};

RunState state = RunState::Running;
```

Mitglieder einer bereichsgebundenen Aufzählung werden nicht als unqualifizierte Namen im umgebenden Gültigkeitsbereich eingeführt. Dadurch ist `enum class` eine gute Wahl, wenn Mitgliedsnamen kollidieren könnten oder verschiedene Aufzählungstypen klar voneinander getrennt bleiben sollen. Der qualifizierte Zugriff auf Aufzählungsmitglieder erfordert `Type::Member` (`Type.Member` wird abgelehnt).

Mitglieder einer gewöhnlichen Aufzählung können direkt verwendet werden:

```VeroScript
State state = Running;
```

## Zugrunde liegende Ganzzahltypen

Wird kein zugrunde liegender Typ angegeben, verwendet eine Aufzählung standardmäßig `int`. Um den darstellbaren Wertebereich explizit festzulegen, verwenden Sie Ganzzahltypen fester Breite wie `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32` und `int64`:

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

Ein vorzeichenloser zugrunde liegender Typ kann keine negativen Werte darstellen. Sobald ein zugrunde liegender Typ angegeben ist, muss jeder Mitgliedswert in den Wertebereich dieses Typs passen.

## Verwendung von Aufzählungswerten

Aufzählungswerte lassen sich vergleichen und können als Schlüssel oder Elemente in Containern verwendet werden:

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

Aufzählungen eignen sich für endliche und stabile Mengen von Zuständen. Bewahren Sie bei einer `enum class` deren Aufzählungstyp-Semantik, statt sie wie eine beliebige Ganzzahl zu behandeln, die frei mit unverwandten Werten gemischt werden kann.

## Exportieren einer Aufzählung

Eine Aufzählung kann über `import` für andere Module exportiert werden:

```VeroScript
export enum class Operation : uint8
{
	Add = 1u,
	Multiply = 2u
};
```

Nach dem Import des Moduls verwenden Sie den vollständigen Namen des Aufzählungstyps, um auf bereichsgebundene Mitglieder zuzugreifen:

```VeroScript
Operation operation = Operation::Add;
```

Verschachtelte Typen, lokale Deklarationen, Zugriffsregeln und segmentierte generische Argumente sind unter [Typ-Gültigkeitsbereiche](scope.md) beschrieben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/enums.md) · [de-DE](enums.md) · [es-ES](../../es-ES/language-basics/enums.md) · [fr-FR](../../fr-FR/language-basics/enums.md) · [it-IT](../../it-IT/language-basics/enums.md) · [ja-JP](../../ja-JP/language-basics/enums.md) · [ko-KR](../../ko-KR/language-basics/enums.md) · [pt-BR](../../pt-BR/language-basics/enums.md) · [ru-RU](../../ru-RU/language-basics/enums.md) · [zh-CN](../../zh-CN/language-basics/enums.md) · [zh-TW](../../zh-TW/language-basics/enums.md)
