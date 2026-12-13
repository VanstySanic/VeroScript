# Reflexion

VeroScript bietet Laufzeit-Reflexion zum Abfragen von Modulen, Typen, Vererbung, globalen Variablen, freien Funktionen, Feldern, Methoden, Aufzählungsmitgliedern und Deklarationsmetadaten. Typisierte Operationen können außerdem auf öffentliche Skript-Instanzfelder zugreifen und öffentliche Methoden aufrufen, die auf Skriptklassen oder Schnittstellen deklariert sind. Reflexion umgeht die normale Zugriffskontrolle nicht.

## Reflexionsobjekte

Die Sprache stellt folgende öffentliche Informationstypen bereit:

- `type<T>` beschreibt den Typ `T` selbst.
- `field_info<T>` beschreibt ein einzelnes Feld von `T`.
- `method_info<T>` beschreibt eine einzelne Methode von `T`.
- `enum_member_info<T>` beschreibt einen einzelnen Enumerator des Aufzählungstyps `T`.
- `module_info` beschreibt die aktuelle Modulansicht.
- `function_info` beschreibt eine sichtbare freie Funktion.
- `global_info` beschreibt eine sichtbare globale Variable auf oberster Ebene.

Diese Typen werden vom Compiler bereitgestellt und erfordern keinen Import. Abfragen verwenden einen qualifizierten Eigentümernamen und einen nullbasierten Index. Ein ungültiger Index wird als Laufzeitfehler gemeldet.

## Typinformationen

Die öffentlichen Member von `type<T>` sind:

| Member | Zweck |
| --- | --- |
| `name` | Kurzer Typname. |
| `qualified_name` | Qualifizierter Typname, geeignet zum Konstruieren von `field_info<T>` und `method_info<T>`. |
| `kind()` | Gibt die Typkategorie zurück. |
| `is_abstract()` | Meldet, ob der Typ abstrakt ist. |
| `base_count()` / `base_name(i)` | Fragt Anzahl und Namen der direkten Basistypen ab. |
| `field_count()` | Gibt die Anzahl reflektierbarer Felder zurück. |
| `method_count()` | Gibt die Anzahl reflektierbarer Methoden zurück. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Fragt Metadaten an der Typdeklaration ab. |
| `has_metadata(key)`, `metadata(key)` | Schlägt Metadaten nach, ohne sie manuell aufzuzählen. |
| `has_annotation(name)` | Prüft einen Annotationsnamen; sowohl `name` als auch `@name` werden akzeptiert. |
| `enum_member_count()`, `enum_member_name(i)`, `enum_member_value(i)` | Fragt Aufzählungsmitglieder ab. |
| `enum_underlying_type()` | Gibt den zugrunde liegenden Aufzählungstyp zurück. |
| `is_scoped_enum()` | Meldet, ob die Aufzählung bereichsgebunden ist. |

Aufzählungsspezifische Abfragen sind nur für Aufzählungstypen sinnvoll. Prüfen Sie `kind()`, bevor Sie sie verwenden.

## Feldinformationen

Konstruieren Sie eine Feldabfrage mit `field_info<T>(owner, index)`:

```VeroScript
type<Record> info = type<Record>();
field_info<Record> field = field_info<Record>(info.qualified_name, 0);

print(field.name());
print(field.declared_type());
print(field.runtime_type());
print(field.is_static());
print(field.is_mutable());
```

Feldinformationen stellen bereit:

| Member | Zweck |
| --- | --- |
| `name()` | Feldname. |
| `declared_type()` | Feldtyp wie im Quellcode deklariert. |
| `runtime_type()` | Von der Laufzeitumgebung erfasster Typ. |
| `is_static()` | Meldet, ob das Feld statisch ist. |
| `is_mutable()` | Meldet, ob das Feld den kontextabhängigen Modifizierer `mutable` verwendet. |
| `is_declared_on_type()` | Meldet, ob das Feld direkt auf dem abgefragten Typ deklariert ist. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Fragt Metadaten an der Felddeklaration ab. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Schlägt Feldmetadaten und Annotationen nach Namen nach. |

## Methodeninformationen

Konstruieren Sie eine Methodenabfrage mit `method_info<T>(owner, index)`:

```VeroScript
method_info<Record> method = method_info<Record>(info.qualified_name, 0);

print(method.name());
print(method.return_type());
print(method.parameter_count());
print(method.parameter_type(0));
print(method.parameter_is_ref(0));
print(method.parameter_is_const(0));
```

Methodeninformationen stellen bereit:

| Member | Zweck |
| --- | --- |
| `name()` | Methodenname. |
| `return_type()` | Rückgabetyp. |
| `parameter_count()` | Anzahl der Parameter. |
| `parameter_type(i)` | Basistyp von Parameter `i`. |
| `parameter_name(i)` | Name von Parameter `i`. |
| `parameter_is_ref(i)` | Meldet, ob Parameter `i` eine Referenz ist. |
| `parameter_is_const(i)` | Meldet, ob Parameter `i` konstant oder eine schreibgeschützte Referenz ist. |
| `is_static()` | Meldet, ob die Methode statisch ist. |
| `is_virtual()` | Meldet, ob die Methode virtuell ist. |
| `is_abstract()` | Meldet, ob die Methode abstrakt ist. |
| `is_const()` | Meldet, ob die Membermethode `const` ist. |
| `is_deleted()` | Meldet, ob die Methode mit `= delete` gelöscht wurde. |
| `is_constructor()` / `is_destructor()` | Meldet, ob die Methode ein Konstruktor oder Destruktor ist. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Fragt Metadaten an der Methodendeklaration ab. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Schlägt Methodenmetadaten und Annotationen nach Namen nach. |

`parameter_type(i)` gibt den Zieltyp nach Entfernen des nachgestellten `&` zurück (zum Beispiel melden `C&`, `C const&`, `const C&` und `const C const&` für `parameter_is_ref(i)` jeweils `true`, für `parameter_type(i)` jeweils `C`, `C`, `const C`, `const C` und für `parameter_is_const(i)` jeweils `false`, `true`, `false`, `true`). Beachten Sie, dass `parameter_is_const(i)` die Konstantheit des Speicherplatzes meldet; prüfen Sie zusätzlich `parameter_type(i)`, um festzustellen, ob ein Klassenziel schreibgeschützt ist.

## Ausführbare Reflexion

`set<V>` kann ein als `const` deklariertes Feld nicht beschreiben, selbst über einen beschreibbaren Empfänger. Bei einem `const`-Empfänger darf nur ein `mutable`-Feld beschrieben werden. `get<V>` kann diese Felder weiterhin lesen.

Nachdem Deskriptoren für `Counter::value`, `Counter::add` und `Counter::twice` ausgewählt und eine Instanz namens `counter` erzeugt wurden, verwenden Sie einen expliziten Wert- oder Rückgabetyp:

```VeroScript
field.set<int>(counter, 10);
int before = field.get<int>(counter);
int after = add.invoke<int>(counter, 5);
int doubled = twice.invoke_static<int>(21);
```

`get<V>` liest ein öffentliches Instanzfeld; `set<V>` beschreibt es und aktualisiert das ursprüngliche Struktur- oder Klassenobjekt. `invoke<R>` ruft eine öffentliche Instanzmethode auf – einschließlich Methoden, die auf Schnittstellen deklariert sind – und `invoke_static<R>` ruft eine öffentliche statische Methode auf. Eine abstrakte Schnittstellenmethode wird auf die konkrete Implementierung des Empfängers aufgelöst; öffentliche Schnittstellenmethoden mit Rumpf sind ebenfalls ausführbar. `R` darf `void` sein. `V` oder `R` muss exakt dem Laufzeittyp des ausgewählten Members entsprechen. Methodenargumente sind positionsbasiert, werden einmalig ausgewertet und vor dem Aufruf gegen die feste Signatur des Deskriptors geprüft. Verwenden Sie `parameter_count()` und `parameter_type(i)`, um Überladungen zu unterscheiden. Ungültige, gefälschte, veraltete, fremde oder unzugängliche Deskriptoren schlagen zur Laufzeit fehl. Private oder geschützte Member, Host-Member, statische Felder, Konstruktoren, Destruktoren und gelöschte Methoden bleiben abfragbar, können aber über diese APIs nicht ausgeführt werden. C++-, Python- und C#-AOT lehnen ausführbare Reflexion derzeit zur Kompilierzeit ab. Bytecode-Pakete aus älteren Entwicklungsbuilds werden nicht unterstützt. Erstellen Sie sie mit dem aktuellen Compiler aus dem Quellcode neu. Siehe das [vollständige ausführbare Beispiel](../../../../Scripts/examples/reflection_executable.vs).

`invoke` und `invoke_static` unterstützen Referenzparameter und Referenzrückgaben. Übergeben Sie Referenzargumente explizit als `&value`; ihre Typen müssen exakt übereinstimmen, und beschreibbare Referenzen können keinen schreibgeschützten Speicher binden. Verwenden Sie `invoke<int&>(receiver, ...)` oder `invoke<const int&>(receiver, ...)` für Referenzrückgaben sowie dieselben Typargumente mit `invoke_static`. Zurückgegebene Referenzen bewahren Aliasing und Konstantheit; gewöhnliche Wertlesezugriffe dereferenzieren sie. Die Speicherung nutzt dieselben verwalteten Referenzzellen wie gewöhnliche Aufrufe, ohne Argumente zu kopieren, um Zurückschreiben zu simulieren. Alle Argumente werden vor dem Eintritt in die Methode validiert. Änderungen, die vor dem Auslösen einer Ausnahme durch die Methode vorgenommen werden, folgen der gewöhnlichen Aufrufsemantik.

Um eine zurückgegebene Referenz als weiteres Referenzargument zu übergeben, binden Sie sie zunächst an eine lokale Referenz und übergeben Sie anschließend `&alias`.

Objektargumente werden an der Aufrufstelle ebenfalls anhand ihrer statischen Typen validiert: Gültige Upcasts und Null-Handles werden akzeptiert, während implizite Downcasts vor dem Eintritt in den Methodenrumpf abgelehnt werden. Verwenden Sie ein explizites `cast<T>`, bevor Sie einen Downcast-Wert übergeben. `set<V>` prüft die Zuweisbarkeit des Quelltyps an `V` zur Kompilierzeit. `void`-Ausdrücke können keine Argumente sein.

`set<V>` wendet die gewöhnliche geprüfte Zuweisungskonvertierung auf seinen Wert an, sodass ein `int`-Wert mit `set<int64>` in ein `int64`-Feld geschrieben werden kann. Numerischer Überlauf wird abgelehnt, bevor das Feld geändert wird; `V` muss dennoch exakt dem deklarierten Feldtyp entsprechen.

Per Wert übergebene Struktur- und Festarray-Argumente werden bei jeder Argumentauswertung kopiert, bevor spätere Argumente die Quelle ändern können. Das Verwenden einer Referenzrückgabe zur Initialisierung einer Wertvariable, zur Übergabe eines Wertarguments oder zur Erzeugung einer Wertrückgabe kopiert den Wert ebenfalls. Klassen- und Schnittstellen-Handles behalten ihre gewöhnliche Semantik bei. Erstellen Sie ältere Bytecode-Pakete aus dem Quellcode neu, um diese Compiler-Korrekturen zu erhalten.

## Modul-, Freie-Funktions-, Global- und Aufzählungsmitglied-Informationen

`module_info()` stellt die aus dem Einstiegsmodul sichtbaren Deklarationen bereit. Verwenden Sie `function_count()`, `global_count()` und `type_count()` als Grenzen und konstruieren Sie dann `function_info(i)` oder `global_info(i)`. `type_name(i)` gibt jeden sichtbaren Skripttypnamen zurück. Importierte private Deklarationen werden nicht offengelegt; private Deklarationen des Einstiegsmoduls und exportierte importierte Deklarationen bleiben gemäß den regulären Import-/Exportregeln sichtbar.

`function_info` meldet den Namen, den stabilen Verknüpfungsnamen, den Modulpfad, die Rückgabe- und Parametersignatur, Referenz-/`const`-Flags, Gelöscht-/Exportiert-Flags sowie Deklarationsmetadaten. `global_info` meldet den Namen, den Verknüpfungsnamen, den Modulpfad, die deklarierten/Laufzeittypen, `const`-/Exportiert-Flags sowie Deklarationsmetadaten. Statische Datenmember bleiben Felder und werden nicht in `global_info` dupliziert.

Konstruieren Sie für eine Aufzählung `E` ein `enum_member_info<E>(type<E>().qualified_name, i)`, um den Namen eines Enumerators, den vollständigen `int64`-Wert und die Deklarationsmetadaten abzufragen. Dies ergänzt die kompakten Aufzählungsabfragen, die bereits auf `type<E>` verfügbar sind.

## Deklarationsmetadaten

Deklarationen können Annotationen tragen. Die Sprache speichert Annotationsnamen, Schlüssel und Werte, weist ihnen jedoch keine anwendungsspezifische Bedeutung zu:

```VeroScript
@entity(sample)
struct BaseRecord
{
	int id;
};

struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}
};
```

Ein Host, Editor oder anderes Werkzeug kann diese Informationen über `metadata_count()`, `metadata_key(i)` und `metadata_value(i)` aufzählen oder `has_metadata(key)`, `metadata(key)` und `has_annotation(name)` für den direkten Zugriff verwenden. Ein fehlender Schlüssel liefert bei `metadata(key)` eine leere Zeichenkette zurück; verwenden Sie `has_metadata(key)`, wenn zwischen einem leeren Wert und einem fehlenden Schlüssel unterschieden werden muss. In diesem Beispiel sind `@entity`, `@data` und `@call` abfragbare Metadatennamen und keine eingebauten Geschäftslogiken; ein Skript oder eine Host-Integration kann eigene Konventionen festlegen.

Annotationen in einem Host-Binding-Katalog und Laufzeit-Skriptreflexion sind zwei getrennte Ebenen. Ein Binding-Katalog beschreibt Host-APIs, während die Reflexions-Informationstypen das aktuell kompilierte Skriptmodul abfragen.

## Vollständiges Beispiel

Das folgende Beispiel fragt Vererbung, Felder, Methoden, statische Methoden, globale Variablen auf oberster Ebene, Aufzählungsmitglieder und Deklarationsmetadaten ab:

```VeroScript
@setting(primary)
export const int ReflectionVersion = 1;

@utility(sample)
export int echo_value(const int& value)
{
	return value;
}

enum class RecordState
{
	@display(primary)
	Ready,
	Archived
};

struct BaseRecord
{
	int id;

	int read_id() const
	{
		return id;
	}
};

@entity(sample)
struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}

	static int identity(int value)
	{
		return value;
	}
};

int main()
{
	type<Record> info = type<Record>();
	print("{} ({})", info.name, info.kind());
	print("bases={}, fields={}, methods={}",
		info.base_count(), info.field_count(), info.method_count());

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}",
			field.name(), field.declared_type(), field.runtime_type(), field.is_static());
	}

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, params={}, static={}, virtual={}",
			method.name(), method.return_type(), method.parameter_count(),
			method.is_static(), method.is_virtual());
	}

	module_info module = module_info();
	print("module={}, functions={}, globals={}, types={}",
		module.path(), module.function_count(), module.global_count(), module.type_count());

	for (int i = 0; i < module.function_count(); i++)
	{
		function_info function_meta = function_info(i);
		print("function {}: returns={}, exported={}",
			function_meta.name(), function_meta.return_type(), function_meta.is_exported());
	}

	for (int i = 0; i < module.global_count(); i++)
	{
		global_info global_meta = global_info(i);
		print("global {}: declared={}, runtime={}, const={}",
			global_meta.name(), global_meta.declared_type(),
			global_meta.runtime_type(), global_meta.is_const());
	}

	type<RecordState> state_type = type<RecordState>();
	enum_member_info<RecordState> state =
		enum_member_info<RecordState>(state_type.qualified_name, 0);
	print("enum member {}={} annotated={}",
		state.name(), state.value(), state.has_annotation("display"));
	return 0;
}
```

Eine ausführbare Version finden Sie im Reflexionseintrag im [Beispielindex](../examples.md). Die Reflexions-API ist unabhängig vom Rückgabetyp des Einstiegspunkts; das Beispiel verwendet `int main` und gibt einen expliziten Prozess-Statuscode zurück.

## Grenzen und Fehler

- Reflexion unterstützt Inspektion und die oben gezeigten typisierten ausführbaren Operationen; sie bietet keinen uneingeschränkten dynamischen Zugriff auf beliebige Member.
- `field_count()`, `method_count()` und die Anzahl der Aufzählungsmitglieder beschreiben die aktuellen Laufzeit-Typinformationen; prüfen Sie die Grenzen vor der Indizierung.
- Fehlende Typinformationen, ungültige Indizes und nicht anwendbare Abfragen sind Laufzeitfehler. Behandeln Sie einen ungültigen Index nicht als leeres Ergebnis.

Zu den zugrunde liegenden Typregeln siehe [Datentypen](data-types.md), [Strukturen](structs.md), [Klassen](classes.md) und [Aufzählungen](enums.md). Host-seitige Schnittstellenbeschreibungen werden unter [Binding-Kataloge](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md) behandelt.

## Strukturierte Reflexion

<a id="reflection-metadata-contract"></a>

`type<T>`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` und `enum_member_info` stellen `annotation_count`/`annotation`/`annotations`, `comment_count`/`comment`/`comments`, `documentation`, `comments_available`, `comments_retention`, `declaration` und `source_metadata` bereit. Prüfen Sie Anzahlen vor der Indizierung. `annotation_info` und `annotation_argument_info` stellen `argument_count`/`argument`/`arguments` bereit; typisierter Wertzugriff muss der Skalarart entsprechen. `definition()` gibt registrierte beschreibende Informationen zurück; verwenden Sie `is_valid()`, wenn möglicherweise keine Definition registriert ist.

Die Kommentarverfügbarkeit wird vom Host gewählt: `Full`, `Documentation` oder `NoComments`; `Unavailable` bedeutet, dass Quellinformationen fehlen. `NoComments` entfernt weder Annotationen noch separat registrierte Dokumentation. Metadatenobjekte behalten eine unveränderliche Momentaufnahme bei, sodass Hot Reload ein altes Objekt nicht stillschweigend umlenkt. Metadatenabfragen umgehen keine Zugriffsprüfungen und machen kein privates Member aufrufbar.

[Annotationen und Quellcode-Metadaten](annotations.md)

## Reflexion verschachtelter Typen

Verwenden Sie `display_name()`, `is_nested()`, `is_local()`, `declaring_type_name()`, `declaring_function_name()` und `access()` für Eigentumsbeziehungen. `access()` gibt `none` für eine Deklaration außerhalb eines Typs zurück. `qualified_name` bleibt die konkrete Laufzeitidentität; Anzeigenamen sind keine Nachschlageschlüssel.

`nested_type_count()`, `nested_type_name(i)`, `nested_type_parameter_count(i)` und `nested_type_declaration(i)` zählen direkt besessene, zugängliche Typdeklarationen auf, einschließlich nicht materialisierter Templates. Parameteranzahlen schließen erfasste äußere Parameter aus. Aliase sind keine zusätzlichen Laufzeittypen. Der Zugriffskontext wird beim Erstellen der Abfrage festgelegt. Lokale und private Namen werden nicht zur globalen Erkennung hinzugefügt.

## Template-Metadaten

`module_info.template_declaration_count()` zählt offene Deklarationen auf, ohne sie zu instanziieren. Indizierte Abfragen `template_declaration_id`/`name`/`kind`/`owner` identifizieren jeden Eintrag. `template_parameter_count`, `template_own_parameter_count` und `template_enclosing_parameter_count` trennen die Umgebungen. Parameterabfragen erwarten `(declaration_index, parameter_index)` und liefern `template_parameter_id`/`name`/`kind`/`value_type`/`default`/`is_enclosing`; die kombinierte Parameterliste stellt umschließende Parameter voran.

`type<T>`, `method_info<T>` und `function_info` stellen `template_declaration_id()`, `template_argument_count()` sowie indiziertes `template_argument_encoding`/`name`/`kind`/`value_type` bereit. Separate Abfragen `template_enclosing_argument_count`/`encoding`/`name` beschreiben umschließende Argumente. Gewöhnliche Deklarationen besitzen leere Identitäten und Null-Anzahlen. Kodierungen bewahren Ganzzahlbreite, Vorzeichenbehaftetheit und Aufzählungsidentität; Anzeigenamen sind keine Identitätsschlüssel. Offene Abfragen erzeugen keine ausführbaren Methoden. Bestehende rein typbezogene Parameteranzahlen behalten ihre Bedeutung bei.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/reflection.md) · [de-DE](reflection.md) · [es-ES](../../es-ES/language-basics/reflection.md) · [fr-FR](../../fr-FR/language-basics/reflection.md) · [it-IT](../../it-IT/language-basics/reflection.md) · [ja-JP](../../ja-JP/language-basics/reflection.md) · [ko-KR](../../ko-KR/language-basics/reflection.md) · [pt-BR](../../pt-BR/language-basics/reflection.md) · [ru-RU](../../ru-RU/language-basics/reflection.md) · [zh-CN](../../zh-CN/language-basics/reflection.md) · [zh-TW](../../zh-TW/language-basics/reflection.md)
