# Namensräume

Namensräume organisieren Namen und verhindern Namenskollisionen zwischen getrennten Bereichen eines Skripts. Ein Namensraum kann Variablen, Funktionen, Strukturen, Klassen, Schnittstellen, Aufzählungen und weitere Deklarationen enthalten.

## Namen deklarieren und qualifizieren

Deklarieren Sie einen Namensraum mit `namespace` und greifen Sie mit `::` auf seine Mitglieder zu:

```VeroScript
namespace Util
{
	int Seed = 10;

	int next_seed()
	{
		Seed = Seed + 1;
		return Seed;
	}
}

int current = Util::Seed;
int next = Util::next_seed();
```

Qualifizierte Namen machen den besitzenden Namensraum explizit. Verwenden Sie `::` für Namensraummitglieder, Typmitglieder, Aufzählungsmitglieder und statische Member (`.` ist für den Wert- bzw. Instanzzugriff reserviert):

```VeroScript
enum class State
{
	Ready,
	Running
};

State state = State::Running;
```

## Globale Qualifizierung

Ein führendes `::` startet die Namenssuche explizit im globalen Stamm-Gültigkeitsbereich:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

Der Stammqualifizierer umgeht den aktuellen Namensraum, lokale Aliase und den `using namespace`-Fallback. Verwenden Sie `::Name`, wenn eine Deklaration auf Stammebene gemeint ist statt einer durch gewöhnliche lexikalische Suche gefundenen Deklaration. Er kann auch einen Typ oder Namensraum auf Stammebene qualifizieren und wird in `using namespace ::Name` akzeptiert.

## Anonyme Namensräume

`namespace { ... }` deklariert einen anonymen Namensraum. In VeroScript ist dies eine transparente Deklarationsgruppe: Sie erzeugt keinen synthetischen Namensraum und bietet keine C++-ähnliche Übersetzungseinheits-Bindung. Ihre Mitglieder verbleiben im umgebenden Namensraum.

Im globalen Gültigkeitsbereich können Mitglieder eines anonymen Namensraums ohne zusätzliche Qualifizierung verwendet werden:

```VeroScript
namespace
{
	int transparent_helper()
	{
		return 40;
	}
}

int main()
{
	print(transparent_helper() + 2);
	return 0;
}
```

Dieselbe Regel gilt innerhalb eines benannten Namensraums. Die Mitglieder behalten die Qualifizierung des umschließenden Namensraums:

```VeroScript
namespace Outer
{
	namespace
	{
		int nested_helper()
		{
			return 9;
		}
	}
}

int main()
{
	print(Outer::nested_helper());
	return 0;
}
```

Ein anonymer Namensraum ändert weder den Export- noch den Modulsichtbarkeitsstatus. Exportieren Sie einzelne Deklarationen, wenn ein anderes Modul sie verwenden soll; nutzen Sie einen anonymen Namensraum, wenn eine transparente Gruppierung die Quellcode-Struktur verbessert.

## Der Standard-Namensraum

Eingebaute Container, Werthilfstypen und öffentliche Laufzeitfunktionen besitzen eine empfohlene Schreibweise im reservierten Namensraum `std`:

```VeroScript
import "string.vs";

std::array<int> values = {1, 2, 3};
std::optional<int> selected = std::optional<int>(values[0]);
std::print(std::format("selected: {}", selected.get()));
```

Bestehende globale Schreibweisen wie `array`, `optional`, `print` und `format` bleiben als Kompatibilitätsaliase erhalten. `std::` wird zur Kompilierzeit aufgelöst und verursacht keinen VM- oder JIT-Dispatch. Quellbibliotheksfunktionen wie `std::sqrt` erfordern weiterhin ihren regulären Modulimport; die Qualifizierung umgeht `import`/`export` nicht. Der globale Namensraum `std` ist reserviert und kann von Skripten nicht erweitert werden. Explizites `std::` und `::std::` lösen direkt auf Standarddeklarationen auf und bleiben von benutzerdefinierten Typen oder Funktionen mit demselben Kurznamen isoliert.

Ein Namensraum organisiert Namen, ändert jedoch nicht automatisch ihren Exportstatus. Ob eine Deklaration außerhalb ihres Moduls sichtbar ist, wird weiterhin durch die `export`-Regeln des Moduls gesteuert.

Siehe [Der Namensraum `std`](standard-namespace.md) für die vollständigen Typ- und Funktionsalias-Tabellen.

## Einen Namensraum verwenden

`using namespace` macht direkte Mitglieder eines Namensraums im enthaltenden Gültigkeitsbereich verfügbar:

```VeroScript
namespace MathTools
{
	int base = 2;
}

using namespace MathTools;

int value = base + 3;
```

Die Direktive gilt für ihren enthaltenden Gültigkeitsbereich und den darauf folgenden Code. Sie re-exportiert keine Namen und beeinflusst keine Geschwister-Namensräume. Behalten Sie die vollständige Qualifizierung bei, wenn Namen kollidieren könnten:

```VeroScript
int value = MathTools::base + 3;
```

Verwenden Sie Namensräume für stabile Namensgrenzen. Verwenden Sie ein Modul-`import`, wenn Deklarationen aus einer anderen Quelldatei eingebunden werden sollen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/namespaces.md) · [de-DE](namespaces.md) · [es-ES](../../es-ES/language-basics/namespaces.md) · [fr-FR](../../fr-FR/language-basics/namespaces.md) · [it-IT](../../it-IT/language-basics/namespaces.md) · [ja-JP](../../ja-JP/language-basics/namespaces.md) · [ko-KR](../../ko-KR/language-basics/namespaces.md) · [pt-BR](../../pt-BR/language-basics/namespaces.md) · [ru-RU](../../ru-RU/language-basics/namespaces.md) · [zh-CN](../../zh-CN/language-basics/namespaces.md) · [zh-TW](../../zh-TW/language-basics/namespaces.md)
