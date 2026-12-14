# Typaliase und spezielle Deklarationen

VeroScript unterstützt Typaliase und verwendet `= default` oder `= delete`, um den Zustand von Konstruktoren, Destruktoren, Methoden, Operatoren und freien Funktionen explizit zu machen.

## Typaliase

Verwenden Sie `using`, um einem bestehenden Typ einen weiteren Namen zu geben:

```VeroScript
using Ints = array<int>;
using Scores = map<string, int>;

Ints values = Ints{1, 2, 3};
Scores scores = Scores();
```

`typedef` wird ebenfalls für Typaliase unterstützt:

```VeroScript
typedef array<string> Names;
Names names = Names();
```

Ein Typalias erzeugt keinen neuen Laufzeittyp. Ein Alias kann auf Modulebene oder in einem lokalen Block deklariert werden; ein lokaler Alias ist nur in seinem Gültigkeitsbereich sichtbar.

## Aliase exportieren

Verwenden Sie `export using` oder `export typedef` auf Modulebene, einschließlich innerhalb eines Namensraums. `export using` nutzt die Schreibweise `Alias = Type`, während `export typedef` die Schreibweise `Type Alias` nutzt. Ein gewöhnlicher Alias bleibt privat für sein Modul; ein lokaler Alias bleibt lokal. Importierende Module können einen exportierten Alias mit seiner Namensraum-Qualifizierung verwenden. `export import` leitet exportierte Aliase weiter, ohne private Aliase offenzulegen. `using namespace` beeinflusst die Namenssuche nur im enthaltenden Modul bzw. Gültigkeitsbereich; `export using namespace` wird abgelehnt.

Speichern Sie Folgendes als `aliases.vs`:

```VeroScript
namespace Measures
{
	export using Count = int;
	export typedef string Label;
	using InternalCount = int;
}
```

```VeroScript
import "aliases.vs";

int main()
{
	Measures::Count count = 42;
	Measures::Label label = "total";
	print(count);
	return 0;
}
```

Speichern Sie das aufrufende Skript als `main.vs` und führen Sie `veroscript main.vs` aus; es gibt `42` aus. Stattdessen kann auch eine Fassade mit `export import "aliases.vs";` importiert werden. Um eine Binärbibliothek zu verteilen, führen Sie `veroscript --emit-package aliases.vslib aliases.vs` aus und ändern Sie dann den Import im aufrufenden Skript auf `"aliases.vslib"`.

## Standardmäßig erzeugte Deklarationen

Ein Konstruktor oder Destruktor kann `= default` verwenden, um eine vom Compiler erzeugte Implementierung anzufordern:

```VeroScript
struct Token
{
	int value = 7;

	Token() = default;
	~Token() = default;
};
```

Die Standardkonstruktion kombiniert Feld-Standardwerte mit den normalen Standardregeln des Typs. Die Angabe von `= default` macht die Absicht einer generierten Implementierung explizit und hält die Deklaration in der Typschnittstelle sichtbar.

## Gelöschte Deklarationen

Verwenden Sie `= delete`, um eine Signatur beizubehalten, diese Aufrufform jedoch ausdrücklich zu verbieten:

```VeroScript
struct Token
{
	Token() = default;
	Token(string text) = delete;

	int read() const
	{
		return 7;
	}
	int read(string mode) const = delete;
};
```

Der Aufruf eines gelöschten Konstruktors, einer gelöschten Methode, eines gelöschten Operators oder einer gelöschten Funktion erzeugt eine Kompilierdiagnose. Gelöschte Deklarationen sind hilfreich, um unerwünschte implizite Aufrufe oder falsche Überladungen abzulehnen; sie erzeugen keine leere Laufzeitfunktion.

`= default` und `= delete` sind Teil der Deklaration und können nicht mit einem Funktionsrumpf kombiniert werden. Virtuelle Funktionen und Schnittstellen-Slots müssen weiterhin die Vererbungs- und Implementierungsregeln erfüllen.

## Generische Typaliase (0.5.1)

Ab Version 0.5.1 verwendet `typedef` die C-ähnliche Schreibweise `typedef Type Alias;` (das ältere `typedef Alias = Type;` meldet eine Migrationsdiagnose). Sowohl `using` als auch `typedef` unterstützen generische Typaliase auf Modul- und Namensraumebene (`template<typename T> using Boxed = shared<T>;` oder `template<typename T> typedef array<T> List;`), einschließlich Standard-Typargumenten, Argumentdeduktion, Rekursionsprüfung und `.vslib`-Export.

## Ausdrucks-Typspezifizierer (`decltype`)

`decltype(expr)` kann überall verwendet werden, wo ein Typname erwartet wird, einschließlich Variablendeklarationen, nachgestellter Rückgabetypen und Nicht-Referenz-Typaliasen. Sein Operand wird nicht ausgewertet (es laufen keine Nebeneffekte ab), und das Einklammern eines L-Wert-Ausdrucks (`decltype((x))`) erzeugt einen Referenztyp (`T&` oder `const T&`). Gewöhnliche Typaliase verbieten weiterhin rohe Referenztypen; verwenden Sie `std::traits::remove_reference_t<decltype((x))>`, wenn eine Referenz entfernt werden muss.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/declarations.md) · [de-DE](declarations.md) · [es-ES](../../es-ES/language-basics/declarations.md) · [fr-FR](../../fr-FR/language-basics/declarations.md) · [it-IT](../../it-IT/language-basics/declarations.md) · [ja-JP](../../ja-JP/language-basics/declarations.md) · [ko-KR](../../ko-KR/language-basics/declarations.md) · [pt-BR](../../pt-BR/language-basics/declarations.md) · [ru-RU](../../ru-RU/language-basics/declarations.md) · [zh-CN](../../zh-CN/language-basics/declarations.md) · [zh-TW](../../zh-TW/language-basics/declarations.md)
