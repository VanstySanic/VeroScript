# 14: Den Standardnamensraum `std` verwenden

Dieses Tutorial überführt ein kleines Skript mit unqualifizierten Moduldeklarationen in die empfohlene öffentliche Schreibweise mit `std`. `std::` ist ein Alias auf Quellebene für Standardnamen; es erzeugt keinen zweiten Containertyp und ändert das Laufzeitverhalten nicht.

## Schritt 1: Ein Punkteskript vorbereiten

Erstellen Sie `scores.vs`:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	array<int> scores = {81, 92, 88};
	optional<int> selected = optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	print(format("selected={}, root={}", selected.get(), root));
	return 0;
}
```

Prüfen und starten Sie es zuerst:

```powershell
veroscript --check scores.vs
veroscript scores.vs
```

Die erste Version qualifiziert bereits die modulgebundene Mathematikfunktion. Modulgebundene Funktionen der Standardbibliothek sind ausschließlich über ihren öffentlichen `std`-Namensraum verfügbar; nur die kleine Kern-Builtin-Oberfläche bleibt global.

## Schritt 2: Auf `std::` migrieren

Ändern Sie nur die Namensqualifizierung, nicht den Algorithmus:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	std::array<int> scores = {81, 92, 88};
	std::optional<int> selected = std::optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	std::print(std::format("selected={}, root={}", selected.get(), root));
	std::print(std::strings::contains("scores", "core"));
	return 0;
}
```

Führen Sie dieselben Prüf- und Ausführungsbefehle erneut aus. `std::array<int>` und `array<int>` bezeichnen denselben Sprachtyp, und `std::print` sowie `print` bezeichnen dieselbe Laufzeitfunktion. `std::` wird zur Kompilierzeit aufgelöst und verursacht keinen Laufzeit-Dispatch.

Einstiegspunkte für Mathematik, E/A, Dateisystem, Zeichenketten, Pfade, Nebenläufigkeit, Zeit, Threads, Umgebung und typisierte Eingabe sind ausschließlich über Namensräume erreichbar. Ihre unqualifizierten Standardbibliotheksschreibweisen sowie flache Kompatibilitätsnamen wie `std::now` werden nicht bereitgestellt. Benutzercode darf weiterhin eine unabhängige Funktion mit demselben unqualifizierten Namen definieren.

## Schritt 3: Importgrenzen verstehen

Ein Standardnamensraum-Alias ist kein Modulimport. Quell-Standardbibliotheksfunktionen erfordern weiterhin das Modul, das sie bereitstellt:

- `math.vs` stellt `sqrt`, `sin`, `cos`, `tan`, `floor`, `ceil`, `round`, `trunc`, `pow`, `exp`, `log`, `log2`, `asin`, `acos`, `atan2`, `isfinite`, `isnan`, `pi`, `e`, `clamp` und `clamp_int` bereit.
- `string.vs` stellt Zeichenkettenabfragen über `std::strings` bereit, einschließlich `last_find`, `repeat`, `remove_prefix` und `remove_suffix`.
- `io.vs` stellt Stream-Operationen über `std::io` und Dateisystemoperationen über `std::filesystem` bereit.
- `path.vs` ergänzt `std::filesystem` um Pfadoperationen; `concurrent.vs` verwendet `std::concurrent`.

Konsolenfunktionen der Laufzeit erfordern keinen Modulimport. Verwenden Sie `std::console::write` und `std::console::error` für Ausgaben ohne Zeilenumbruch, `std::console::flush()` zum Ausgeben gepufferter Daten und `std::console::is_interactive()` zum Erkennen eines interaktiven Terminals.

Beispielsweise führt das Entfernen von `import "math.vs";` nicht dazu, dass `std::sqrt` das Mathematikmodul automatisch lädt. Importieren Sie zuerst das Modul und verwenden Sie dann den qualifizierten Namen, damit die Abhängigkeit explizit bleibt.

## Schritt 4: Container und Werttypen migrieren

Der Standardnamensraum umfasst auch Maps, Sets, Warteschlangen, Kanäle, Tasks und Reflexionsinformationstypen:

```VeroScript
int main()
{
	std::map<string, int> totals = {"math": 2, "io": 1};

	std::print("math={}, io={}", totals["math"], totals["io"]);
	return 0;
}
```

Verwenden Sie die gruppierte `std`-Schreibweise durchgängig. Standardbibliotheksmodule exportieren reservierte Implementierungssymbole, und die Namensraumschicht bildet öffentliche Namen ohne Laufzeit-Dispatch auf diese Symbole ab.

## Schritt 5: Wertschutz und Konvertierungen explizit halten

Das aktuelle Beispiel kombiniert außerdem `const`-Bindungen mit den globalen Konvertierungs-Builtins. `std::` steht nicht vor jedem Builtin: Lassen Sie `cast<T>`, `try_cast<T>` und `const_cast<T>` unqualifiziert.

```VeroScript
const int published_score = selected.get();
double exact_score = cast<double>(scores[1]);
std::optional<int> narrowed = try_cast<int>(exact_score);

const std::array<int> explicitly_unlocked = {13};
// Use this deliberate const escape only when the underlying storage is known writable.
const_cast<std::array<int>>(explicitly_unlocked).push(published_score);
```

`cast<T>` verlangt die Konvertierung, während `try_cast<T>` ein `optional<T>` zurückgibt, das der Aufrufer prüfen kann. `const_cast<T>` konvertiert keinen Wert und führt keine Laufzeit-Typprüfung durch; es entfernt lediglich den Kompilierzeit-`const`-Schutz und erfordert daher einen bewussten, kontrollierten Einsatz. Die vollständigen Regeln stehen unter [Typkonvertierungen](../../../../../VeroScript/Resources/Docs/User/de-DE/language-reference/type-conversions.md).

## Stammqualifizierte Namen

Ein führendes `::` beginnt die Suche im globalen Stammbereich. Es umgeht den aktuellen Namensraum, lokale Aliase und `using namespace`-Fallbacks:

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

Verwenden Sie `::Name`, wenn ausdrücklich die Stammdeklaration gemeint ist.

## Übungen

1. Ersetzen Sie das Beispiel nicht durch `std::unordered_map`; schlagen Sie in der vollständigen Aliastabelle nach und erklären Sie, welcher unterstützte Container stattdessen geeignet ist.
2. Ergänzen Sie ein `std::set<int>` und entfernen Sie damit doppelte Punktzahlen.
3. Importieren Sie `string.vs` und rufen Sie `std::strings::contains` oder `std::strings::starts_with` auf.

Siehe die vollständige Tabelle zum [Standardnamensraum `std`](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/standard-namespace.md). Das ausführbare Beispiel ist [`examples/standard_namespace.vs`](../../../../../VeroScript/Resources/Scripts/examples/standard_namespace.vs).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/advanced/14-standard-namespace.md) · [de-DE](14-standard-namespace.md) · [es-ES](../../es-ES/advanced/14-standard-namespace.md) · [fr-FR](../../fr-FR/advanced/14-standard-namespace.md) · [it-IT](../../it-IT/advanced/14-standard-namespace.md) · [ja-JP](../../ja-JP/advanced/14-standard-namespace.md) · [ko-KR](../../ko-KR/advanced/14-standard-namespace.md) · [pt-BR](../../pt-BR/advanced/14-standard-namespace.md) · [ru-RU](../../ru-RU/advanced/14-standard-namespace.md) · [zh-CN](../../zh-CN/advanced/14-standard-namespace.md) · [zh-TW](../../zh-TW/advanced/14-standard-namespace.md)
