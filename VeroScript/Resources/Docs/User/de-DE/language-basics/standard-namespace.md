# Der Standard-Namensraum `std`

VeroScript stellt einen sprachreservierten Namensraum `std` für eingebaute Container, Werthilfstypen, Reflexionstypen und öffentliche Laufzeitfunktionen bereit. Neuer Code sollte die qualifizierte Schreibweise `std::` verwenden. Modul-Hilfsfunktionen nutzen zuständigkeitsbasierte Unter-Namensräume; veraltete flache Formen wie `std::contains` und `std::read_file` sind keine Aliase.

## Auflösungsregeln

Verwenden Sie `std::name` oder stammqualifiziertes `::std::name` (`std.name` ist ein Kompilierfehler). Explizites `std::` und `::std::` lösen direkt auf die Standard-Sprach- oder Standardbibliotheks-Deklaration auf und sind von benutzerdefinierten Typen oder Funktionen mit demselben Kurznamen isoliert: Beispielsweise kapert das Deklarieren einer eigenen `class pair<K, V>` oder `class handle<T>` nicht `std::pair<K, V>`, `std::handle<T>` oder `std::shared<T>`. Wenn keine Benutzerdeklaration den Kurznamen verdeckt, verweisen unqualifiziertes `pair<K, V>` und `std::pair<K, V>` auf denselben Standardtyp. Die Aliase erzeugen keine zweite Container-ABI und keinen zusätzlichen Laufzeit-Dispatch. Formatierungsfunktionen sind öffentliche, vom Compiler bereitgestellte Einstiegspunkte; andere Quell-Standardbibliotheksfunktionen folgen weiterhin den gewöhnlichen Importregeln.

```VeroScript
import "math.vs";

int main()
{
	std::array<int> values = {2, 3, 5};
	std::optional<int> selected = std::optional<int>(values[0]);

	std::print("selected={}, root={}", selected.get(), std::sqrt(81.0));
	return 0;
}
```

Kernsprachtypen und direkte Laufzeitfunktionen behalten ihre kanonischen unqualifizierten Schreibweisen bei: `array<int>` und `std::array<int>` oder `print(...)` und `std::print(...)` verweisen auf dieselbe Sprachfunktion. Modulgebundene APIs sind bewusst nur über Namensräume erreichbar; verwenden Sie Namen wie `std::algorithm::sort` und `std::strings::contains` nach dem Import ihres Moduls. Dies ist keine Kompatibilitäts-Weiterleitungsschicht für alte `std`-Namen; entfernte flache `std`-Schreibweisen werden nicht aufgelöst.

`std` ist reserviert. Ein Skript kann weder `std` noch einem seiner Unter-Namensräume Deklarationen hinzufügen. Namensraum-Aliase ändern außerdem die Modulsichtbarkeit nicht: Ein Alias auf eine Quell-Standardbibliotheksfunktion erfordert weiterhin den Import des bereitstellenden Moduls.

## Typaliase

Die folgende Tabelle listet die öffentlichen Typaliase auf. Die rechte Seite zeigt die bestehende Sprach- oder Reflexionstyp-Identität.

| `std::`-Schreibweise | Kanonischer Name |
| --- | --- |
| `string`, `wstring` | `string`, `wstring` |
| `array`, `map`, `multimap` | Gleichnamige Container |
| `ordered_map`, `ordered_multimap` | Gleichnamige geordnete Maps |
| `set`, `multiset`, `ordered_multiset` | Gleichnamige Sets |
| `queue`, `priority_queue`, `stack`, `deque` | Gleichnamige Sequenzcontainer |
| `channel`, `task`, `concurrent::task_group`, `concurrent::mutex`, `concurrent::counting_semaphore` | Channel-, Nebenläufigkeitsaufgaben-, Mutex- und Semaphor-Typen |
| `pair` | `pair` |
| `optional`, `weak` | Gleichnamige Optional- und Weak-Typen |
| `shared`, `handle` | `handle` |
| `delegate`, `multicast_delegate` | `delegate`, `multicast_delegate` |
| `type`, `field_info`, `method_info` | Reflexions-Informationstypen |
| `module_info`, `function_info`, `global_info` | Modul-, Funktions- und Global-Informationstypen |
| `enum_member_info` | Aufzählungsmitglied-Informationstyp |
| `Equatable<T>`, `Hashable<K>` | Standard-Concepts für `==`-Vergleichbarkeit und Container-Schlüssel-Eignung |

Die Aliase ändern nur die Schreibweise im Quellcode. Generische Argumente werden weiterhin nach den ursprünglichen Typregeln geprüft, sodass `std::map<string, int>` eine zweiparametrige Map bleibt.

## Konvertierungsschreibweisen

Die eingebauten Konvertierungen bleiben global: Verwenden Sie `cast<T>`, `try_cast<T>`, `const_cast<T>` und geklammertes `(T)expression` ohne `std::`-Präfix. Formen wie `std::cast<T>` und `std::try_cast<T>` sind keine dokumentierten Aliase. Siehe [Typkonvertierungen](../language-reference/type-conversions.md) für Verhalten und Fehlerregeln.

```VeroScript
const int published = 41;
double precise = cast<double>(published);
optional<int> narrowed = try_cast<int>(precise);
```

## Funktionsaliase

### Direkte Laufzeitfunktionen

Diese Namen verweisen auf eingebaute Funktionen oder Funktionen, die direkt von der Laufzeitumgebung bereitgestellt werden:

| Kategorie | Funktionen |
| --- | --- |
| Ausgabe und Formatierung | `print`, `eprint`, `printf`, `format`, `formatf`, `assert`, `std::console::{write, error, flush, clear, is_interactive}` |
| Länge und Konvertierung | `len`, `to_string`, `to_wstring`, `to_int`, `to_unsigned`, `to_int64`, `to_uint64`, `to_double`, `to_float` |
| Numerik | `abs`, `min`, `max` |
| Container-Schlüsselprotokoll | `std::hash(k)`, `std::key_equal(a, b)` |
| Laufzeit-Hilfsfunktionen | `range`, `exit` |

Zeit-, Konsolen-, Thread- und Umgebungsfunktionen verwenden zuständigkeitsbasierte Namen: `std::chrono::now`, `std::chrono::steady_now`, `std::this_thread::sleep`, `std::environment::getenv` und `std::environment::setenv`. Entsprechende flache `std`-Aliase werden nicht beibehalten:

```VeroScript
int main()
{
	std::print("elapsed={}", std::chrono::now() > 0.0);
	string mode = std::environment::getenv("MODE");
	std::this_thread::sleep(1);
	return 0;
}
```

### Modulfunktionen

Die folgenden Namen sind Standard-Namensraum-Schreibweisen exportierter Standardbibliotheksfunktionen. Sie unterliegen weiterhin den gewöhnlichen `import`-Regeln:

| Modul | Funktionen |
| --- | --- |
| `io.vs` | `std::io::{read_file, write_file, append_file, read_line, pause, read_token, read_string, read_int, read_double, read_bool}` |
| `io.vs` | `std::filesystem::{delete_file, exists, is_file, is_directory, remove_dir, list_dir, mkdir, cwd, chdir}` |
| `string.vs` | `std::strings::{substring, find, last_find, char_code, contains, starts_with, ends_with, trim_left, trim_right, trim, split, join, to_lower, to_upper, replace, repeat, remove_prefix, remove_suffix}` |
| `path.vs` | `std::filesystem::{basename, dirname, join_path, extension, change_extension}` |
| `concurrent.vs` | `std::concurrent::{channel_send, channel_recv, channel_close, send, recv, close, make_channel, try_send, send_for, try_recv, recv_for, is_closed, pending, capacity, spawn, spawn_task, join_task, cancel_task, cancel_requested, when_all, cancel_all, make_mutex, mutex_lock, mutex_try_lock, mutex_lock_for, mutex_unlock, make_semaphore, semaphore_acquire, semaphore_try_acquire, semaphore_acquire_for, semaphore_release, make_synchronized, synchronized_load, synchronized_store, synchronized_exchange, synchronized_fetch_add}` |
| `math.vs` | Flache numerische Namen: `std::{sqrt, sin, cos, tan, floor, ceil, round, trunc, pow, exp, log, log2, asin, acos, atan2, isfinite, isnan, pi, e, clamp, clamp_int}` |
| `algorithm.vs` | `std::algorithm::{sort, reverse, find_index, count, lower_bound, binary_search, fill, copy, contains, equal, is_sorted, min_index, max_index, rotate, shuffle}` |
| `numeric.vs` | `std::numeric::{accumulate, sum, average}` |
| `random.vs` | `std::random::{make_engine, seed, next_uint, next_bounded_uint, next_int, next_double, next_double_range, next_bool}` |
| `traits.vs` | Kompilierzeit-Typabfragen und -Transformationen unter `std::traits::*` (siehe [Kompilierzeit-Typ-Traits](../standard-library/traits.md)); unabhängig von `std::i18n` |

Beispielsweise ist `std::sqrt` im vorherigen Beispiel verfügbar, weil `math.vs` importiert wird. Das bloße Schreiben von `std::sqrt` lädt kein Standardbibliotheksmodul; `std::format` und `std::formatf` sind vom Compiler bereitgestellte Formatierungs-Einstiegspunkte und benötigen `string.vs` nicht allein zur Auflösung.

## Einheitliche Erweiterungsaufrufe

Eine sichtbare freie Funktion kann mit ihrem ersten Argument als Empfänger aufgerufen werden:

```VeroScript
int grow(Counter& self, int amount)
{
	/* ... */
}

counter.grow(2); // grow(counter, 2)
```

Echte Skript-, virtuelle, Host- und eingebaute Member gewinnen stets. Erst wenn kein echtes Member passt, versucht der Compiler den äquivalenten Aufruf der freien Funktion. Generische Typableitung, Überladungsauflösung, Importe, Paketsichtbarkeit, Standardwerte, Konvertierungen sowie `T&`/`const T&`-Regeln werden mit gewöhnlichen Aufrufen geteilt. Ein Referenzempfänger bindet implizit; existieren beide Formen, wird eine kompatible Überladung mit Referenzempfänger gegenüber dem Kopieren des Empfängers bevorzugt. Diese Umformung erfolgt ausschließlich zur Kompilierzeit.

`concurrent.vs` nutzt diesen Mechanismus für Channels:

```VeroScript
import "concurrent.vs";

channel<int> messages = channel<int>();
messages.send(42);
int value = messages.recv();
messages.close();
```

## Grenzen

- Ein Skript darf weder `namespace std` deklarieren noch einen benutzerdefinierten Typ oder eine Funktion unter dem Namensbaum `std` registrieren.
- `std::`-Aliase sind keine Modulimporte; Module werden weiterhin durch `import`, `export` und Paketsichtbarkeitsregeln gesteuert.
- Verlassen Sie sich nicht auf Namen, die mit `__` beginnen. Die dokumentierten `std::`-Schreibweisen und die Seiten der Standardbibliothek bilden die stabile öffentliche Schnittstelle.

Die vollständige Aliastabelle wird von der Standardbibliotheks-Registrierung der Laufzeitumgebung gepflegt. Siehe [Namensräume](namespaces.md) für allgemeine Namensraumregeln und [Standardbibliotheks-Referenz](../standard-library/index.md) für Modulsignaturen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/standard-namespace.md) · [de-DE](standard-namespace.md) · [es-ES](../../es-ES/language-basics/standard-namespace.md) · [fr-FR](../../fr-FR/language-basics/standard-namespace.md) · [it-IT](../../it-IT/language-basics/standard-namespace.md) · [ja-JP](../../ja-JP/language-basics/standard-namespace.md) · [ko-KR](../../ko-KR/language-basics/standard-namespace.md) · [pt-BR](../../pt-BR/language-basics/standard-namespace.md) · [ru-RU](../../ru-RU/language-basics/standard-namespace.md) · [zh-CN](../../zh-CN/language-basics/standard-namespace.md) · [zh-TW](../../zh-TW/language-basics/standard-namespace.md)
