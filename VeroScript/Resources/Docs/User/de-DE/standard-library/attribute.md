# Attribute und Methoden-Callables

`attribute.vs` · `callable.vs` · `core.vs`

`std::attribute<T>` speichert einen festen Wert oder einen synchronen Getter. Kopien besitzen eine unabhängige Konfiguration; Callable-Captures behalten ihre reguläre Spracheigentümerschaft. Das Lesen speichert niemals ein Ergebnis zwischen.

```VeroScript
import "attribute.vs";

int read_count()
{
	return 42;
}
void main()
{
	std::attribute<int> count = 10;
	count.bind(read_count);
	int snapshot = count;
	assert(snapshot == 42 && count() == 42);
	count.reset();
	assert(!count.try_get().has_value());
}
```

`get()` und `operator()` lesen einmal; auch die Konvertierung nach `T` liest einmal. `try_get()` gibt ein `optional` zurück; `get_or(fallback)` verwendet einen sofort ausgewerteten Fallback-Wert. Leere Getter und Ausführungsfehler werden weitergereicht. Nur ein nicht gesetzter Zustand, ein leerer Optional-Leser oder ein abgelaufenes schwaches Ziel bedeuten, dass kein Wert vorhanden ist.

`set(value)`, `bind(fn()->T)`, `bind_optional(fn()->optional<T>)` und `reset()` ersetzen die vollständige Konfiguration. `is_set()` und `is_bound()` prüfen die Konfiguration, ohne den Getter auszuwerten.

`try_get(output)` (Parameter `T& output`) liest einmal in eine bestehende Variable und gibt zurück, ob ein Wert verfügbar war. Ein nicht gesetztes Attribut oder ein leerer Optional-Leser lässt `output` unverändert; Getter-Ausnahmen werden weitergereicht. Verwenden Sie diese Überladung, um in eine bestehende Variable zu schreiben; das `optional`-zurückgebende `try_get()` bleibt weiterhin verfügbar.

`has_same_configuration(other)` (Parameter `const std::attribute<T>& other`) vergleicht die Konfigurationsidentität, ohne einen der beiden Getter auszuwerten. Kopien teilen diese Identität zunächst; das Ersetzen einer der beiden Konfigurationen macht sie unterschiedlich, selbst wenn die Werte als gleich verglichen werden. Gebundene Ergebnisse können sich ändern, ohne dass sich die Konfiguration ändert, sodass dieser Vergleich das Überspringen dynamischer Getter nicht rechtfertigt.

`std::make_attribute_by_name<T>(target, "read")` bindet einen starken Getter ohne Argumente. `T` ist explizit; der Empfängertyp wird abgeleitet oder als zweites Typargument angegeben. Der Name unterscheidet Groß- und Kleinschreibung, wird bei der Erstellung aufgelöst und behält beim Aufruf die regulären Zugriffs- und virtuellen Aufrufregeln bei.

`std::make_weak_attribute<T>(weak_target, getter)` sperrt das Ziel einmal pro Lesevorgang. Der Getter hat die Signatur `fn(U)->T`. `std::make_weak_attribute_by_name<T>(weak_target, "read")` bindet eine Methode ohne Argumente. Abgelaufene schwache Bindungen bleiben konfiguriert. Verpacken Sie Structs in `shared<S>` oder `handle<S>`.

`std::bind_method<F>(target, "method")` gibt einen gewöhnlichen typisierten Funktionswert zurück. Es erfordert eine öffentliche Instanzmethode mit exakter Signatur, bewahrt virtuellen Dispatch und hält seinen starken Empfänger fest. Es kann an `attribute.bind`, `delegate.bind` oder `multicast_delegate.add` übergeben werden. Bewahren Sie das konkrete Callable zum späteren Entfernen auf. Importieren Sie `callable.vs` direkt, wenn nur diese Fabrikfunktion benötigt wird.

Eigenständiges AOT: C++ unterstützt feste Werte, Getter und schwache Ziele; C# und Python unterstützen feste Werte, benannte Getter und literale starke Methodennamen. Python-Quell-Lambdas und schwache Bindungen in C#/Python behalten ihre bestehende Unterstützungsgrenze. Dynamische Namen, Host-Namensbindungen und mehrdeutige generische Auswahlen erfordern die Laufzeitumgebung und werden beim Export abgelehnt. VM, Mixed und JIT teilen sich die Core-Implementierung.

Die C++- und C#-Quell-Exporter unterstützen `try_get()` und `try_get(output)`. Python unterstützt `try_get()`, lehnt jedoch schreibbare Referenzausgaben ab. Alle drei Exporter unterstützen den schreibgeschützten Vergleich `has_same_configuration(other)`; dieses spezielle Lowering fügt Python keine allgemeine Unterstützung für schreibbare Referenzen hinzu.

[`attribute_demo.vs`](../../../../Scripts/examples/attribute_demo.vs) · [`attribute_functions.vs`](../../../../Scripts/examples/attribute_functions.vs) · [`attribute_methods.vs`](../../../../Scripts/examples/attribute_methods.vs) · [`attribute_weak.vs`](../../../../Scripts/examples/attribute_weak.vs)

Behalten Sie pro Standardbibliotheksdeklaration eine einzige Modulidentität bei. Wenn ein Bibliothekspaket `attribute` bereits enthält und re-exportiert, verwenden Sie dessen exportierte Deklarationen oder eine gemeinsame Abhängigkeit; der Import einer weiteren Quellkopie von `core.vs` / `attribute.vs` erzeugt doppelte Exporte.

Erstellen Sie bei mehreren Bibliothekspaketen zunächst eine `shared-stdlib.vslib` aus `export import "attribute.vs";`. Jede Bibliothek importiert diese Komponente, und die Anwendung importiert die Bibliotheken zusammen mit derselben Komponente statt der Quellkopie.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/attribute.md) · [de-DE](attribute.md) · [es-ES](../../es-ES/standard-library/attribute.md) · [fr-FR](../../fr-FR/standard-library/attribute.md) · [it-IT](../../it-IT/standard-library/attribute.md) · [ja-JP](../../ja-JP/standard-library/attribute.md) · [ko-KR](../../ko-KR/standard-library/attribute.md) · [pt-BR](../../pt-BR/standard-library/attribute.md) · [ru-RU](../../ru-RU/standard-library/attribute.md) · [zh-CN](../../zh-CN/standard-library/attribute.md) · [zh-TW](../../zh-TW/standard-library/attribute.md)
