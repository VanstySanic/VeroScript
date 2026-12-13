# 13: Laufzeitreflexion

Dieses Tutorial erstellt einen kleinen Typ-Inspektor, um die Reflexions-API von VeroScript zu erklären. Reflexion macht Metadaten des aktuellen Skript-Typsystems sowie typisierte Operationen für öffentliche Skriptfelder und -methoden zugänglich. Sie ist nützlich für Werkzeuge, Editoren und Serialisierungsadapter; sie verwandelt beliebige Member jedoch nicht in eine dynamische Zeichenketten-Aufrufschnittstelle und umgeht keine Zugriffskontrolle.

## Schritt 1: Metadaten an Deklarationen anfügen

Annotationen können an Typen, Felder, Methoden, freie Funktionen, globale Variablen und Enum-Mitglieder angefügt werden:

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

	int score;

	int add_score(int amount)
	{
		score += amount;
		return score;
	}
};
```

Die Sprache speichert Annotationsnamen, Schlüssel und Werte, interpretiert aber deren anwendungsspezifische Bedeutung nicht. Hier sind `entity`, `data` und `call` benutzerdefinierte Metadatenkonventionen, keine Schlüsselwörter, die automatisch Verhalten erzeugen.

Die folgenden Schritte setzen in derselben Datei fort. Behalten Sie diese `Record`-Deklaration bei und ersetzen oder erweitern Sie `main` im weiteren Verlauf.

## Schritt 2: Typinformationen abrufen

`type<Record>` beschreibt `Record` selbst:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	print("name={}, qualified={}", info.name, info.qualified_name);
	print("kind={}, abstract={}", info.kind(), info.is_abstract());
	print("fields={}, methods={}", info.field_count(), info.method_count());
	return 0;
}
```

`name` ist der Kurzname und `qualified_name` der qualifizierte Name. Feld- und Methodeninformationsobjekte werden mit diesem qualifizierten Namen und einem nullbasierten Index konstruiert, daher hält man üblicherweise zuerst ein `type<T>`-Objekt bereit.

## Schritt 3: Felder aufzählen

Lesen Sie jedes Feld mit `field_info<Record>(info.qualified_name, i)`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}, mutable={}",
			field.name(), field.declared_type(), field.runtime_type(),
			field.is_static(), field.is_mutable());

		for (int j = 0; j < field.metadata_count(); j++)
		{
			print("  metadata {}={}", field.metadata_key(j), field.metadata_value(j));
		}
	}

	return 0;
}
```

Feldinformationen melden zudem, ob ein Feld direkt auf dem aktuellen Typ deklariert ist und ob es den kontextuellen Modifizierer `mutable` verwendet. `declared_type()` eignet sich zur Anzeige der Quelldeklaration, während `runtime_type()` den von der Laufzeit erfassten Typ anzeigt.

## Schritt 4: Methoden und Parameter aufzählen

`method_info<T>` liefert Methodenmodifizierer und Parameterinformationen:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, static={}, virtual={}, const={}",
			method.name(), method.return_type(), method.is_static(),
			method.is_virtual(), method.is_const());

		for (int j = 0; j < method.parameter_count(); j++)
		{
			print("  param {}: name={}, type={}, ref={}, const={}",
				j, method.parameter_name(j), method.parameter_type(j),
				method.parameter_is_ref(j), method.parameter_is_const(j));
		}
	}

	return 0;
}
```

`parameter_type(j)` gibt den zugrunde liegenden Typ nach dem Entfernen von `&` bzw. `const` zurück. Prüfen Sie `parameter_is_ref(j)` und `parameter_is_const(j)` separat, wenn ein Werkzeug die vollständige Parametersemantik rekonstruieren muss.

## Schritt 5: Die Moduloberfläche prüfen

`module_info` zählt freie Funktionen, globale Top-Level-Variablen und vom Einstiegsmodul aus sichtbare Skripttypen auf. Konstruieren Sie `function_info(i)` und `global_info(i)` mit Indizes innerhalb der jeweiligen Anzahl:

```VeroScript
module_info module = module_info();
print("module={}, globals={}, types={}",
	module.path(), module.global_count(), module.type_count());

for (int i = 0; i < module.function_count(); i++)
{
	function_info function_meta = function_info(i);
	print("{} -> {}", function_meta.name(), function_meta.return_type());
}

for (int i = 0; i < module.global_count(); i++)
{
	global_info global_meta = global_info(i);
	print("global {}: declared={}, const={}",
		global_meta.name(), global_meta.declared_type(), global_meta.is_const());
}
```

Alle Deklarationsdeskriptoren bieten `has_metadata(key)`, `metadata(key)` und `has_annotation(name)`. Für Enum-Mitglied-Annotationen konstruieren Sie `enum_member_info<E>(type<E>().qualified_name, i)`.

Lesen Sie beispielsweise das erste Mitglied von `RecordState`:

```VeroScript
type<RecordState> state_type = type<RecordState>();
enum_member_info<RecordState> state =
	enum_member_info<RecordState>(state_type.qualified_name, 0);

print("{}={}, annotated={}",
	state.name(), state.value(), state.has_annotation("display"));
```

## Schritt 6: Anzahlen und Fehler behandeln

Reflexionsabfragen verwenden Anzahlen und Indizes statt ein möglicherweise leeres dynamisches Objekt zurückzugeben. Prüfen Sie Feld-, Methoden-, Funktions-, Global-, Typ- oder Enum-Mitglied-Anzahlen vor der Indizierung. Indizes außerhalb des Bereichs, fehlende Typinformationen und unanwendbare Abfragen führen zu Laufzeitfehlern.

Typisierte ausführbare Reflexion ist auf öffentliche Skript-Instanzfelder und öffentliche Skript-Instanz- oder statische Methoden beschränkt. Sie umgeht keine Zugriffskontrolle und bietet keine uneingeschränkte zeichenkettenbasierte Suche und Aufrufmöglichkeit. Namen der Form `__reflection_*` sind interne Hilfssymbole, keine Skript-API, und sollten nicht direkt verwendet werden.

## Schritt 7: Ausgewählte Member lesen, schreiben und aufrufen

Wählen Sie Deskriptoren anhand ihrer Metadaten aus und geben Sie der typisierten Operation dann den exakten Feld- oder Rückgabetyp an. Methodenargumente sind positionsgebunden:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	int score_index = -1;
	int add_index = -1;
	int identity_index = -1;
	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> candidate = field_info<Record>(info.qualified_name, i);
		if (candidate.name() == "score")
		{
			score_index = i;
		}
	}
	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> candidate = method_info<Record>(info.qualified_name, i);
		if (candidate.name() == "add_score")
		{
			add_index = i;
		}
		if (candidate.name() == "identity")
		{
			identity_index = i;
		}
	}
	if (score_index < 0 || add_index < 0 || identity_index < 0) return 1;

	field_info<Record> score = field_info<Record>(info.qualified_name, score_index);
	method_info<Record> add = method_info<Record>(info.qualified_name, add_index);
	method_info<Record> identity = method_info<Record>(info.qualified_name, identity_index);
	Record record = Record();
	score.set<int>(record, 10);
	print("score={}", score.get<int>(record));
	print("add_score={}", add.invoke<int>(record, 5));
	print("identity={}", identity.invoke_static<int>(21));
	return 0;
}
```

`get<V>` und `set<V>` arbeiten auf einem Instanzfeld; `invoke<R>` ruft eine Instanzmethode und `invoke_static<R>` eine statische Methode auf. Der Wert- oder Rückgabetyp des gewählten Members muss exakt mit `V` bzw. `R` übereinstimmen. Die vollständige Referenz dokumentiert nicht unterstützte Signaturen und backendspezifische Grenzen.

## Übungen

1. Fügen Sie `Record` eine statische Methode hinzu und finden Sie sie über `is_static()`.
2. Geben Sie die direkten Basistypen von `Record` über `base_count()` und `base_name(i)` aus.
3. Geben Sie die Mitglieder von `RecordState` über `enum_member_count()`, `enum_member_name(i)` und `enum_member_value(i)` aus.
4. Schreiben Sie ein Werkzeug, das nur Felder mit `@data`-Metadaten ausgibt.

Vollständige Regeln finden Sie unter [Reflexion](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/reflection.md). Das Inspektionsbeispiel ist [`examples/reflection.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection.vs), und die ausführbaren Operationen zeigt [`examples/reflection_executable.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection_executable.vs). Host-Schnittstellenbeschreibungen und Skriptreflexion sind getrennte Schichten; Host-Kataloge werden unter [Bindungskataloge](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md) behandelt.

Damit ist der Haupt-Tutorialpfad abgeschlossen. Nutzen Sie bei Bedarf die [Toolchain-Referenz](../../../User/de-DE/toolchain/index.md) oder die [Referenz der Standardbibliothek](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/index.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/advanced/13-reflection.md) · [de-DE](13-reflection.md) · [es-ES](../../es-ES/advanced/13-reflection.md) · [fr-FR](../../fr-FR/advanced/13-reflection.md) · [it-IT](../../it-IT/advanced/13-reflection.md) · [ja-JP](../../ja-JP/advanced/13-reflection.md) · [ko-KR](../../ko-KR/advanced/13-reflection.md) · [pt-BR](../../pt-BR/advanced/13-reflection.md) · [ru-RU](../../ru-RU/advanced/13-reflection.md) · [zh-CN](../../zh-CN/advanced/13-reflection.md) · [zh-TW](../../zh-TW/advanced/13-reflection.md)
