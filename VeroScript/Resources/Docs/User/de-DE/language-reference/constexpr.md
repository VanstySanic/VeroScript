# constexpr

`constexpr` erfordert einen skalaren Wert zur Kompilierzeit. Es impliziert `const` und unterstützt lokale Variablen, Modul- und Namensraumvariablen sowie explizit deklarierte `static constexpr`-Felder.

Freie Funktionen, Namensraumfunktionen und statische Methoden können `constexpr` sein, einschließlich unterstützter Templates. Parameter und der Nicht-`void`-Rückgabewert müssen `bool`, Ganzzahlen fester Breite, `char` oder Enums sein. Funktionen unterstützen initialisierte skalare lokale Variablen, Zuweisungen, Verzweigungen, Schleifen, `switch` und begrenzte Rekursion. Ein gewöhnlicher Aufruf mit Laufzeitargumenten bleibt ein gewöhnlicher Aufruf.

Alle Zweige gewöhnlicher `if`-Anweisungen werden geprüft; `if constexpr` prüft nur den ausgewählten Zweig. Die Auswertung zur Kompilierzeit kann keine nativen Callbacks aufrufen, keinen veränderlichen globalen Zustand lesen oder schreiben, keine Objekte konstruieren und keine Referenzen, Gleitkommazahlen, Zeichenketten, Container, Ausnahmen oder asynchronen Tasks verwenden. Gewöhnliche Funktionsparameter können keine explizit als `constexpr` deklarierte lokale Variable initialisieren.

Konstante Initialisierer, Wert-Template-Argumente/-Standardwerte, feste Array-Längen, Ganzzahl-/Enum-`case`-Marken und Enum-Werte verwenden denselben exakten Auswerter. Überläufe, ungültige Konvertierungen, Division durch null und erschöpfte Budgets sind Fehler; sie fallen nicht auf Laufzeitinitialisierung zurück. Kurzschlussauswertung überspringt Arithmetik in nicht ausgewählten Zweigen.

Exportierte `constexpr`-Deklarationen nutzen normale Importe. Erstellen Sie quellfreie `.vslib`-Dateien über die Kern-Kompilier-/Paketdienste, sodass der ursprüngliche Definitionskontext und private Hilfsabhängigkeiten erhalten bleiben. Beim Laden einer solchen Bibliothek werden Kompilierungsprozessoren nicht erneut ausgeführt.

Hosts konfigurieren `FCompileOptions::ConstantEvaluationLimits`; direkte Compiler-Nutzer können `SetConstantEvaluationLimits` verwenden. Die Standardwerte sind 1.000.000 Arbeitseinheiten, 64 Aufrufe, 256 Ausdrucks-/Native-Tiefe, 16 MiB temporärer Speicher und 8 MiB Cache. Es sind positive Grenzwerte erforderlich; Cache-Größe 0 deaktiviert das Caching. Analyse-Abbruch und Zeitlimits bleiben aktiv. Laufzeit-VM-Grenzwerte sind davon getrennt.

`is_constexpr()` auf Feld-, Methoden-, Funktions- und Global-Deskriptoren der Reflexion fragt den kompilierten Qualifizierer ab. Deklarationsansichten in `std::compiler` stellen `is_constexpr` bereit. Abfragen führen keine konstanten Funktionen aus. Core AOT nutzt denselben Bytecode; eigenständige Exporter senken akzeptierte Konstanten zu typisierten Literalen ab und behalten ihre bestehenden Template-Einschränkungen bei.

```VeroScript
constexpr int square(int value)
{
	return value * value;
}
constexpr int capacity = square(8);

int main()
{
	constexpr int count = capacity + 1;
	int input = 3;
	print(count);         // 65
	print(square(input)); // 9
	return 0;
}
```

[constexpr.vs](../../../../Scripts/examples/constexpr.vs)

Eigenständige Exporter behalten ihre bestehenden Funktionsgrenzen bei. C++ erhält aufgelöste geschlossene Array-Größen; feste Arrays, die von C# oder Python abgewiesen werden, sowie instanzabhängige generische Konstanten nutzen Core AOT. Funktionsstandardwerte behalten die bestehenden Beschränkungen für Literale/Template-Werte bei.

## `if constexpr`-Zweige

Die Bedingung muss eine Konstante vom Typ `bool`, Ganzzahl, `char` oder unbereichsbezogenes Enum sein; bereichsbezogene Enums erfordern eine explizite Konvertierung. `constexpr`-Aufrufe und Template-Werte werden unterstützt; gewöhnliche Laufzeitparameter sind keine konstanten Bedingungen. Jede Template-Instanz wählt unabhängig aus. Beide Zweige müssen syntaktisch gültig sein, aber nur der ausgewählte Zweig durchläuft Typprüfung, weitere Instanziierung, Rückgabepfadanalyse und Lambda-Capture-Analyse. Er behält seinen eigenen Block-Gültigkeitsbereich. Gewöhnliche Funktionen folgen derselben Regel; gewöhnliches `if` prüft weiterhin beide Zweige.

```VeroScript
template<int N>
int sum()
{
	if constexpr (N == 0)
		return 0;
	else
		return N + sum<N - 1>();
}
```

`constexpr`-Funktionen unterstützen diese Anweisung ebenfalls, gewöhnliche Parameter können jedoch selbst während eines konstanten Aufrufs nicht zu ihrer Bedingung werden. VM, JIT und Core AOT konsumieren dasselbe ausgewählte Ergebnis. Instanzabhängige generische Quellexporte behalten die bestehende Core-AOT-Anforderung bei.

Unqualifizierte Member lokaler unbereichsbezogener Enums sind ebenfalls konstante Bedingungen und folgen der normalen lexikalischen Verschattung. Ein verzögert ausgewerteter `const`-Initialisierer behält seine Deklarationsumgebung bei, unbeeinflusst von späteren Deklarationen. Lambdas können umschließende Enum-Konstanten verwenden, ohne Laufzeitspeicher zu erfassen; lokale Enums in Templates werden pro konkreter Instanz ausgewertet.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-reference/constexpr.md) · [de-DE](constexpr.md) · [es-ES](../../es-ES/language-reference/constexpr.md) · [fr-FR](../../fr-FR/language-reference/constexpr.md) · [it-IT](../../it-IT/language-reference/constexpr.md) · [ja-JP](../../ja-JP/language-reference/constexpr.md) · [ko-KR](../../ko-KR/language-reference/constexpr.md) · [pt-BR](../../pt-BR/language-reference/constexpr.md) · [ru-RU](../../ru-RU/language-reference/constexpr.md) · [zh-CN](../../zh-CN/language-reference/constexpr.md) · [zh-TW](../../zh-TW/language-reference/constexpr.md)
