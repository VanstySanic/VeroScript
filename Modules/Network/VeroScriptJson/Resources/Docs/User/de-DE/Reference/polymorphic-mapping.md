# Geschlossenes polymorphes Mapping

Native und Skript-Mappings verwenden eine explizit geschlossene Tabelle und ein äußeres Objekt `{"kind":"cat","value":{"lives":9}}`. Beide Schlüsselnamen sind konfigurierbar. `kind` ist eine Zeichenkette, `value` ist das nicht-null Ergebnis des abgeleiteten Konverters; die äußere Wurzel darf `null` sein. Der Umschlag vermeidet Member-Kollisionen und erlaubt benutzerdefinierte Zeichenketten- oder Array-Nutzlasten. Registrieren Sie 1–256 konkrete Varianten mit eindeutigen Typen und Tags. Unbekannte tatsächliche Typen oder Tags sowie fehlende oder `null`-Nutzlasten schlagen fehl; es gibt keinen Fallback auf eine registrierte Basisklasse.

C++: Registrieren Sie jeden abgeleiteten Konverter und anschließend `TPolymorphicMapping<Base>.Add<Derived>(tag).Register`. `Base` muss polymorph sein und darf abstrakt sein; die Ableitung muss öffentlich und eindeutig, abgeleitete Typen müssen konkret sein. `Decode` verwendet die reguläre Factory und überprüft den tatsächlichen Typ. Das vierte Argument des Tabellenkonstruktors behält den Code-Owner der Tabelle bei; das zweite Argument von `Add` behält den abgeleiteten Owner bei und deckt RTTI, Konvertierung und Zerstörung ab. Ergebnis-`shared_ptr`s behalten diese Owner nach den regulären Mapping-Regeln bei. Eine fehlgeschlagene Registrierung bewahrt die alte Tabelle; Aufrufe verwenden unveränderliche Momentaufnahmen; Dispatch-Callbacks werden vor den Ownern zerstört.

`TryDecode<T>` liefert ein `shared_ptr<T>` zurück, das ein neu konstruiertes `T` besitzt. Das direkte Dekodieren eines nicht-null `Animal` erfolgt mit `TryDecode<Animal>`; ein nullable `shared_ptr<Animal>`-Ziel erzeugt ein äußeres `shared_ptr<shared_ptr<Animal>>`. Objektfelder vom Typ `shared_ptr<Animal>` sind direkt nullable. Erzeugen Sie das Schema für den tatsächlichen Zieltyp.

Skript: `JsonPolymorphic(base, discriminator, payload, variants)` kennzeichnet eine Nicht-Template-Tabellenklasse und generiert typisierte statische `create`/`encode`/`decode`/`schema`-Methoden. Registrieren Sie Varianten mit `cat="Cat"` oder `dog=(type="Dog",tag="good-dog")`; erweiterte Tags erlauben Unicode. Tabellen können Modul-, Namensraum-, lokale oder verschachtelte Klassen sein, sofern sie keine Template-Typ-/Wertparameter deklarieren und keine umschließenden Template-Parameter erfassen. Basen und Varianten können geschlossene Generics sein und folgen regulären Zugriffsregeln. Typnamen werden im Scope der Tabelle, Aliase in ihrem deklarierenden Modul sowie über importierte/re-exportierte Sichtbarkeit aufgelöst. Verwenden Sie `custom_converter<Base,Table>`, wenn `Base` nicht geändert werden kann; `JsonConverter`/`JsonFactory` auf `Base` lässt das reguläre `converter<Base>` die Tabelle verwenden. Exportierte Tabellen und Typen können Modulgrenzen und mit dem Prozessor gebaute `.vslib`-Bibliotheken überschreiten; gewöhnliche Bibliotheken erhalten Methoden nicht automatisch.

Eingabe- und Ausgabeschema nutzen `oneOf` und das abgeleitete Schema mit `$defs` für Rekursion. Nur `ignore_unknown` bei der Eingabe kann zusätzliche Umschlagschlüssel zulassen; die Ausgabe lehnt sie immer ab. Fehler bewahren escapete JSON-Pointer für Diskriminator, Nutzlast und abgeleitete Felder. Ein Fehlschlag bewahrt die Ausgabe; Budgets, Abbruch und Zykluserkennung teilen sich den Kontext. Externe Effekte von Factories oder Konvertern werden nicht zurückgerollt. Gemeinsam genutzte Graphen werden durch wiederholte Werte serialisiert; Zyklen melden `Cycle`.

```json
{"kind":"cat","value":{"lives":9}}
```

```cpp
TObjectMapping<Cat> cat("cat");
cat.Field("lives", &Cat::Lives);
cat.Register(registry, error);
TObjectMapping<Dog> dog("dog");
dog.Field("name", &Dog::Name);
dog.Register(registry, error);
TPolymorphicMapping<Animal> animals("animal");
animals.Add<Cat>("cat").Add<Dog>("dog");
animals.Register(registry, error);
std::shared_ptr<Animal> source = std::make_shared<Cat>();
TryEncode(source, value, error, registry);
std::shared_ptr<Animal> result;
TryDecode(value, result, error, registry);
```

```VeroScript
@JsonConverter(type="AnimalJson")
@JsonFactory(type="AnimalJson")
class Animal
{
public:
	virtual string voice() = 0;
};
class Cat : public Animal
{
public:
	string voice() override
	{
		return "cat";
	}

	int lives = 9;
};
class Dog : public Animal
{
public:
	string voice() override
	{
		return "dog";
	}
};
@JsonPolymorphic(base="Animal", discriminator="kind", payload="value",
	variants=(cat="Cat", dog=(type="Dog",tag="good-dog")))
class AnimalJson
{
};

Animal source=Cat();
VS::Json::value data=VS::Json::converter<Animal>::write(source);
Animal copy=VS::Json::converter<Animal>::read(data);
```

Siehe das vollständige lauffähige Beispiel in [polymorphic.vs](../../../../Examples/polymorphic.vs).

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/polymorphic-mapping.md) · [de-DE](polymorphic-mapping.md) · [es-ES](../../es-ES/Reference/polymorphic-mapping.md) · [fr-FR](../../fr-FR/Reference/polymorphic-mapping.md) · [it-IT](../../it-IT/Reference/polymorphic-mapping.md) · [ja-JP](../../ja-JP/Reference/polymorphic-mapping.md) · [ko-KR](../../ko-KR/Reference/polymorphic-mapping.md) · [pt-BR](../../pt-BR/Reference/polymorphic-mapping.md) · [ru-RU](../../ru-RU/Reference/polymorphic-mapping.md) · [zh-CN](../../zh-CN/Reference/polymorphic-mapping.md) · [zh-TW](../../zh-TW/Reference/polymorphic-mapping.md)
