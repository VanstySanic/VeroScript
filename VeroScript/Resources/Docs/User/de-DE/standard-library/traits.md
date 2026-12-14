# Kompilierzeit-Typ-Traits — `std::traits`

Moduldatei: `traits.vs`

`std::traits` (sowie wurzelqualifiziertes `::std::traits`) stellt 21 Kompilierzeit-Typabfragen und Typtransformationen bereit. Importieren Sie `traits.vs` direkt oder importieren Sie `core.vs`, um auf dieselben Deklarationen zuzugreifen. Die Sichtbarkeit folgt den regulären Modulregeln: Ein privater Import von `traits.vs` innerhalb einer Abhängigkeit wird nicht an Aufrufer re-exportiert, und eine Namensraumqualifizierung allein ersetzt keinen Import.

`std::traits` ist vollständig unabhängig von `std::i18n`: Beide Namensräume können gemeinsam importiert und verwendet werden, ohne den Zustand oder die Namensauflösung des jeweils anderen zu beeinflussen.

```VeroScript
import "traits.vs";

template<typename T>
int category(T x)
{
	if constexpr (std::traits::is_integral<T>())
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int main()
{
	int n = 3;
	using V = std::traits::remove_reference_t<decltype((n))>;
	assert(std::traits::is_same<V, int>());
	assert(category(n) == 1 && category(2.5) == 0);
	return 0;
}
```

## Abfragen und Transformationen (21 Einträge)

Alle booleschen Abfragen sind nullstellige Kompilierzeitaufrufe (`std::traits::query<...>()`), die zu einer `bool`-Konstante ausgewertet werden, ohne Konstruktoren, Konvertierungen oder Callbacks auszuführen. Typtransformationen verwenden das Suffix `*_t<T>`. Es gibt keine `_v`-Variablentemplates, `::value`-Wrapperklassen oder benutzerdefinierten Spezialisierungen.

| Eintrag | Semantik |
| --- | --- |
| `is_same<A, B>()` | Vergleicht normalisierte Typen nach Expansion von Aliasen unter Beibehaltung von Referenzen, zweistufigen `const`-Qualifizierern, Enum-Identität und geschlossenen generischen Argumenten. |
| `is_reference<T>()` | `true` nur dann, wenn `T` selbst ein Referenztyp ist. |
| `is_integral<T>()` | `true` für vorzeichenbehaftete und vorzeichenlose Core-Ganzzahltypen (einschließlich `char`); schließt `bool`, Enums und Benutzer-Structs aus. |
| `is_floating_point<T>()` | `true` für `float` und `double`. |
| `is_arithmetic<T>()` | Vereinigung von `is_integral<T>()` und `is_floating_point<T>()`. |
| `is_class<T>()` | `true` für Skriptklassen und als Klassen registrierte Host-Typen (einschließlich bloßer Klassen-Handles); schließt Schnittstellen aus. |
| `is_struct<T>()` | `true` für Skript-Structs und als Structs registrierte Host-Typen. |
| `is_enum<T>()` | `true` für Skript- und Host-Enums. |
| `is_interface<T>()` | `true` für Skript- und Host-Schnittstellen. |
| `is_shared<T>()` | `true` für Standard-Wrapper `std::shared<U>` / `std::handle<U>` (`shared` und `handle` sind derselbe Wrapper-Typ). Passt nicht auf bloße Klassen-Handles, `weak<U>` oder gleichnamige Benutzertypen. Es existiert kein `is_handle`-Alias. |
| `is_weak<T>()` | `true` für Standard-Wrapper `std::weak<U>`. |
| `is_const<T>()` | Für Nicht-Referenztypen entspricht dies Slot-`const`; für Referenztypen stets `false`. |
| `is_slot_const<T>()` | `true`, wenn der direkte Speicherplatz-Slot `const` ist (blickt durch eine Referenzschicht hindurch; blickt nicht in Wrapper-Payloads hinein). |
| `is_object_const<T>()` | `true`, wenn ein Klassen- oder Schnittstellen-Handle auf ein `const`-Objekt verweist (blickt durch eine Referenzschicht hindurch; blickt nicht in Wrapper-Payloads hinein; `false` für Typen, die weder Klasse noch Schnittstelle sind). |
| `remove_reference_t<T>` | Entfernt eine Referenzschicht (`T&` → `T`). |
| `remove_const_t<T>` | Entfernt äußeres Speicherplatz-Slot-`const` auf Nicht-Referenztypen (`const C const` → `const C`). Lässt Referenzen sowie inneres Objekt-/Payload-`const` unverändert. |
| `add_const_t<T>` | Fügt äußeres Speicherplatz-Slot-`const` auf Nicht-Referenztypen hinzu (`C` → `C const`). Lässt Referenzen unverändert. |
| `remove_cvref_t<T>` | Entfernt eine Referenzschicht und anschließend äußeres Speicherplatz-Slot-`const` (`const C const&` → `const C`). |
| `is_convertible<From, To>()` | Prüft gewöhnliche implizite Argumentkonvertierung von `From` nach `To`. `is_convertible<void, void>()` ist `true`; einseitiges `void` ist `false`. |
| `is_constructible<T, Args...>()` | Prüft direkte geklammerte Initialisierung `T(args...)` (`Args...` darf leer sein, um `T()` zu testen). `void` ist nicht konstruierbar. |
| `is_copy_constructible<T>()` | Prüft Wertkopie aus einem `const`-Quellspeicherplatz desselben Typs (Handle-Kopie bei Klassen; `false` für `void`). |

Numerische, Deklarationsart- und Wrapper-Abfragen ignorieren Top-Level-`const`, entfernen keine Referenzen und entpacken keine Wrapper-Payloads.

## `const`-Qualifizierungsmatrix

Bei einer Klasse `C` trennen bloße Handles Objekt-`const` (links von `C`) von Slot-`const` (rechts von `C`):

| Abgefragter Typ | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

Bei Wrapper-Typen wie `const shared<C>` macht äußeres `const` nur den Wrapper-Slot `const`; bei `shared<const C>` muss der Payload-Typ direkt abgefragt werden, um das innere Objekt-`const` zu prüfen. Bei gewöhnlichen Werttypen (Skalare und Structs) sind Präfix-`const T` und Postfix-`T const` äquivalent.

## Eingeschränkte Referenzoperanden und Verwendungsregeln

- **Referenzoperanden**: Erst nachdem die Namensauflösung einen `std::traits`-Eintrag bestätigt hat, darf dessen Typargumentposition Referenztypen wie `int&` oder `decltype((x))` annehmen. Allgemeine Templates, Container (`array<T>`), Felder und gewöhnliche Aliase unterliegen weiterhin den normalen Referenzeinschränkungen.
- **Verschachtelte Traits**: Ein referenzerhaltendes Transformationsergebnis (wie `remove_const_t<const int&>`) darf direkt an eine äußere `std::traits`-Abfrage übergeben werden (beispielsweise ist `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` `true`), darf aber nicht dort verwendet werden, wo Referenzen verboten sind (wie `array<std::traits::remove_const_t<const int&>>`).
- **Kompilierzeit-Auswertung**: Abfragen funktionieren in `if constexpr`, `concept`, `requires`, `constexpr`-Konstanten, expliziten Template-Lambdas und Fold-Ausdrücken. Das Abfragen von `double` oder `int&` prüft lediglich den Typ und liest weder Laufzeitwerte noch lockert es `constexpr`-Wertregeln.
- **Fähigkeitsprüfungen**: `is_convertible`, `is_constructible` und `is_copy_constructible` bewerten die Zugänglichkeit als unprivilegierter Aufrufer; gelöschte, private, mehrdeutige oder an Constraints scheiternde Kandidaten liefern `false`, ohne einen Konstruktor oder eine Konvertierung auszuführen. Ein `explicit`-Einzelargument-Konstruktor erfüllt `is_constructible`, liefert jedoch `false` für `is_convertible`.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/traits.md) · [de-DE](traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
