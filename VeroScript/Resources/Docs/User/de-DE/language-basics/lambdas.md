# Lambdas und Funktionswerte

Ein Lambda ist ein Funktionswert, der gespeichert, übergeben und aufgerufen werden kann. Funktionstypen verwenden die Schreibweise `function`; `fn` ist ihr kompakter Alias.

## Funktionstypen

Ein Funktionstyp kombiniert seine Parameterliste und seinen Rückgabetyp. Setzen Sie in öffentlichem Code Leerzeichen um den Pfeil, damit längere Deklarationen lesbar bleiben:

```VeroScript
function(int) -> int increment = function(int value) -> int => value + 1;
function() -> string get_name = function() -> string => "VeroScript";
function(int&, int) -> void mutate = function(int& value, int amount) -> void
{
	value += amount;
};
```

Funktionswerte können Parameter, Rückgabewerte oder lokale Variablen sein:

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

function(int) -> int double_value = function(int x) -> int => x * 2;
int result = apply(double_value, 21);
```

`fn(int) -> int` und `function(int) -> int` sind gleichwertig. Öffentliche Dokumentation und längere Deklarationen verwenden im Allgemeinen die vollständige Schreibweise `function`.

## Lambda-Ausdrücke

Ein Lambda kann entweder einen Ausdrucksrumpf oder einen Blockrumpf verwenden:

```VeroScript
function(int) -> int increment = function(int x) -> int => x + 1;

function(int) -> int square = function(int x) -> int
{
	return x * x;
};
```

Rufen Sie einen Funktionswert mit derselben Klammersyntax auf wie eine gewöhnliche Funktion:

```VeroScript
int a = increment(41);
int b = square(5);
```

Wenn ein Funktionstyp einen Referenzparameter besitzt, binden Aufrufe die Referenz automatisch (oder akzeptieren zur Disambiguierung eine explizite Markierung `&expression`):

```VeroScript
void add_to(int& value, int amount)
{
	value = value + amount;
}

function(int&, int) -> void mutate = add_to;
int value = 40;
mutate(value, 2);
```

## Wert-Captures

Ein Lambda kann lokale Variablen aus einem umschließenden Gültigkeitsbereich erfassen (capture). Ein gewöhnliches Lambda und `[=]` fordern Wert-Capture an; eine explizite Liste erfasst nur die aufgeführten Namen:

```VeroScript
int base = 40;

function(int) -> int add = function(int x) -> int => x + base;
function(int) -> int add_explicit = [base](int x) -> int => x + base;
```

Wert-Captures werden beim Erzeugen der Closure initialisiert und sind standardmäßig schreibgeschützt. Setzen Sie `mutable` hinter die Parameterliste, um eigene Captures zu ändern und Änderungen über Aufrufe hinweg beizubehalten. Das Kopieren eines Funktionswerts teilt dessen Umgebung; das erneute Auswerten des Erzeugungsausdrucks erzeugt eine unabhängige Umgebung. Eine `const`-Quelle bleibt bei einem gewöhnlichen Capture konstant.

VM, Mixed, JIT und Core-gestütztes AOT nutzen dieselben Laufzeitdienste. Eigenständiger C++/C#-Quellcode-Export unterstützt Wert-Captures und skalare lokale statische Variablen; initialisierte Referenz-Captures, komplexe statische Objekte und Referenzen auf umschließende statische Variablen erfordern einen Core-Pfad. Python-Quellcode-Export lehnt Lambdas und lokale statische Variablen weiterhin ab.

Eigenständiger C++-Export erfordert außerdem Core AOT, wenn ein Lambda eine Referenz zurückgibt und Captures oder einen Empfänger besitzt: Seine native Referenz kann den Speicher der Closure nach Freigabe des Funktionswerts nicht festhalten.

Eine leere Capture-Liste `[]` erfasst keine umschließenden lokalen Variablen, während globale Namen weiterhin über normale Namenssuche verfügbar sind:

```VeroScript
function(int) -> int increment = [](int x) -> int => x + 1;
```

## Referenz-Captures

VeroScript unterstützt Referenz-Captures. `[&]` erfasst die verwendeten umschließenden lokalen Variablen per Referenz, und `[&name]` erfasst nur die benannte Variable per Referenz. Ein Standard-Capture kann mit expliziten Wert-Captures kombiniert werden:

```VeroScript
int running = 40;
function() -> int next = [&]() -> int
{
	running++;
	return running;
};

print(next());
print(running);

int step = 2;
function() -> int advance = [=, &running]() -> int
{
	running += step;
	return running;
};
```

Die verfügbaren Capture-Formen sind:

- `[&]`: verwendete umschließende lokale Variablen per Referenz erfassen.
- `[&name]`: `name` per Referenz erfassen.
- `[=]` oder ein gewöhnliches `function(...)`-Lambda: verwendete umschließende lokale Variablen per Wert erfassen.
- `[=, &name]`: standardmäßig per Wert erfassen, außer `name`.
- `[&, name]`: standardmäßig per Referenz erfassen, außer `name`.
- `[]`: keine umschließenden lokalen Variablen erfassen.

Eine per Referenz erfasste lokale Variable wird in sicheren gemeinsam genutzten Speicher angehoben. Eine Closure kann daher die Funktion überleben, die sie erzeugt hat, ohne einen hängenden Stack-Slot zu behalten; der umschließende Gültigkeitsbereich, eine weitere Closure auf derselben Bindung und die aktuelle Closure beobachten denselben veränderbaren Zustand. Ist die umschließende Bindung `const`, bewahrt das Referenz-Capture deren Schreibschutz.

Namen in einer expliziten Capture-Liste müssen auf zulässige umschließende Bindungen verweisen. Ein Capture darf nicht redundant eine Form wiederholen, die bereits durch ein Standard-Capture abgedeckt ist. Eine leere Capture-Liste kann nicht auf eine umschließende lokale Variable zugreifen; globale Variablen und Objektmember unterliegen weiterhin ihrer eigenen Namenssuche und Handle-Semantik.

## Ein Lambda aus einer Memberfunktion zurückgeben

Eine Memberfunktion kann einen Funktionswert zurückgeben, der den aktuellen Objektzustand erfasst:

```VeroScript
class Counter
{
public:
	int value;

	Counter(int initial)
	{
		value = initial;
	}

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

Counter counter = Counter(42);
function() -> int get = counter.getter();
int current = get();
```

Hier ist `value` ein Objektmember und keine gewöhnliche lokale Variable, die ihren Gültigkeitsbereich verlassen hat. Die Closure folgt weiterhin der Klassen-Handle- und Objektlebensdauer-Semantik; Referenz-Capture ändert, wie auf eine Bindung zugegriffen wird, nicht ob ein beliebiges Objekt automatisch als Wert kopiert wird.

Wenn ein Lambda den Empfänger selbst verwendet, folgt der Empfänger der Semantik des umschließenden Typs. Ein Klassenempfänger wird als gemeinsam genutztes Handle festgehalten, sodass die Closure spätere Feldänderungen beobachten kann. Ein Strukturempfänger wird als Wert-Momentaufnahme erfasst, sodass spätere Änderungen an der ursprünglichen Struktur den erfassten Empfänger nicht verändern. Verschachtelte Lambdas halten den bereits erfassten Empfänger nach derselben Regel fest oder kopieren ihn. Ein Lambda ohne Captures kann `this` nicht verwenden.

## Beziehung zu Referenzen

Die Aufrufregeln für Referenzparameter, Referenzrückgaben und sichere Referenzquellen sind unter [Referenzen und Referenzsemantik](references.md) beschrieben. Referenz-Capture ist eine Closure-Regel und kann nicht durch gewöhnliches Wert-Capture ersetzt werden.

Ein vollständiges Beispiel finden Sie im Lambda-Eintrag im [Beispielindex](../examples.md).

## Rückgabeableitung, generische Lambdas und explizite Template-Lambdas

Lambdas können das explizite `-> ReturnType` sowohl in Ausdrucks- als auch in Blockrümpfen weglassen, selbst ohne erwarteten `function`-Zieltyp:

- **Rückgabeableitung**: Ohne Ziel-Funktionstyp wird der Rückgabetyp per Wert aus dem Rumpf abgeleitet (beispielsweise `auto inc = [](int x) { return x + 1; };` oder `void`, wenn kein Wert zurückgegeben wird). Verwenden Sie explizit `-> T&` oder `-> decltype(auto)`, wenn eine Referenzrückgabe erforderlich ist; `-> auto` wird abgelehnt.
- **Typisierte variadische Lambdas**: Lambdas akzeptieren einen abschließenden homogenen variadischen Parameter wie `auto count = [](int... xs) { return len(xs); };` und lassen sich auch nach `fn(array<int>) -> int` konvertieren.
- **Generische Lambdas**: Verwenden Sie `auto`-Parameter (`[](auto x, auto y) { return x + y; }`), um bei jedem Aufruf unterschiedliche Argumenttypen anzunehmen.
- **Explizite Template-Lambdas**: Klammer-Lambdas unterstützen einen expliziten Template-Kopf `[]<typename T>(T a, T b) { return a + b; }` (sowie `[]<class T>`, `[]<T>`, Wertparameter, `requires` und Parameterpakete mit Fold-Ausdrücken). `fn(...)`- und `function(...)`-Lambdas nehmen keine `<...>`-Template-Köpfe an.

```VeroScript
int main()
{
	auto inc = [](int x) { return x + 1; };
	auto same_add = []<typename T>(T a, T b) { return a + b; };
	auto sum_all = []<typename... Ts>(Ts... xs) { return (0 + ... + xs); };
	auto count_ints = [](int... xs) { return len(xs); };

	assert(inc(2) == 3);
	assert(same_add(1, 2) == 3);
	assert(sum_all(1, 2, 3) == 6);
	assert(count_ints(4, 5) == 2);
	return 0;
}
```

## Initialisierte Captures, `mutable` und lokale statische Variablen

`mutable` erlaubt das Ändern von per Wert erfasstem Zustand über Aufrufe hinweg und funktioniert sowohl mit abgeleiteten als auch mit expliziten Rückgabetypen (beispielsweise `[count = 0]() mutable { return ++count; }` oder `[count = 0]() mutable -> int { return ++count; }`).

Bei lokalen statischen Konstanten sind `static const int value = 42;` und `const static int value = 42;` gleichwertig. Bevorzugen Sie `static const` für eine einheitliche Schreibweise.

```VeroScript
function() -> int make_counter()
{
	return [count = 0]() mutable -> int { return ++count; };
}

int remember_first(int seed)
{
	static int value = seed;
	return ++value;
}

void capture_example()
{
	auto next = make_counter();
	auto alias = next;
	assert(next() == 1 && alias() == 2);
	int total = 0;
	auto advance = [&target = total, step = 2]() -> int { target += step;
		return target; };
	assert(advance() == 2 && total == 2);
	assert(remember_first(10) == 11 && remember_first(99) == 12);
}
```

Capture-Initialisierer werden einmalig von links nach rechts im umschließenden Gültigkeitsbereich ausgewertet. Neue Namen sind nur im Rumpf sichtbar. `[&name = expression]` erfordert einen festhaltbaren L-Wert und bewahrt die Konstantheit der Quelle. Globale Variablen, statische Typfelder und lokale statische Variablen bleiben direkte Namensauflösungen; verwenden Sie ein initialisiertes Capture, um eine Momentaufnahme von ihnen zu erstellen.

Eine lokale statische Variable wird beim ersten Erreichen initialisiert und von späteren Aufrufen geteilt. Closures aus demselben Lambda-Ausdruck teilen sich dessen Funktions-Statics. Eine fehlgeschlagene Initialisierung kann nach erfolgreicher Bereinigung erneut versucht werden; rekursive Initialisierung meldet einen Fehler. Programmzustände, Sitzungen und Worker sind isoliert. Das Zurücksetzen des Zustands startet neu. Statische Referenzvariablen werden nicht unterstützt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/lambdas.md) · [de-DE](lambdas.md) · [es-ES](../../es-ES/language-basics/lambdas.md) · [fr-FR](../../fr-FR/language-basics/lambdas.md) · [it-IT](../../it-IT/language-basics/lambdas.md) · [ja-JP](../../ja-JP/language-basics/lambdas.md) · [ko-KR](../../ko-KR/language-basics/lambdas.md) · [pt-BR](../../pt-BR/language-basics/lambdas.md) · [ru-RU](../../ru-RU/language-basics/lambdas.md) · [zh-CN](../../zh-CN/language-basics/lambdas.md) · [zh-TW](../../zh-TW/language-basics/lambdas.md)
