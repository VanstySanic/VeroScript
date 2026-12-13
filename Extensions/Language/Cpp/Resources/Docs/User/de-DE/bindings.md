# Host-Bindungen und Binding Catalogs

Host-Bindungen stellen Funktionen, Typen, Member und Metadaten eines C++-Hosts für VeroScript bereit. Ein Binding Catalog ist eine JSON-Beschreibung dieser öffentlichen Schnittstelle. Die CLI kann ihn validieren und formatieren sowie beim Prüfen oder Ausführen eines Skripts einen oder mehrere Kataloge laden.

Ein Katalog ist ein Schnittstellenvertrag. Er ersetzt nicht den C++-Registrierungscode und stellt von sich aus keine Laufzeitimplementierung bereit. Ein Eintrag in einem Katalog bedeutet, dass der Compiler den Eintrag sieht; der Host muss vor der Ausführung des Skripts weiterhin die passende Implementierung registrieren.

## Katalogdatei und Version

Das Objekt auf oberster Ebene enthält folgende Felder. Die Array-Felder dürfen beim Importieren eines Katalogs weggelassen werden; der Host-Export schreibt alle Felder aus. Das erforderliche Feld `version` muss die Ganzzahl `1` sein.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| `version` | Ganzzahl | Formatversion des Binding Catalog; derzeit `1`. |
| `functions` | Array | Beschreibungen von Host-Funktionen, die aus Skripten aufrufbar sind. |
| `genericTypeTemplates` | Array | Beschreibungen generischer Host-Typ-Templates. |
| `types` | Array | Host-Klassen, Structs, Enums und deren Member. |
| `typeAliases` | Array | Beschreibungen von Host-Typaliasen. |
| `annotations` | Array | Annotationsvokabular für Reflection, Werkzeuge und Dokumentation. |

Ein vollständiger leerer Katalog kann wie folgt geschrieben werden:

```json
{
	"version": 1,
	"functions": [],
	"genericTypeTemplates": [],
	"types": [],
	"typeAliases": [],
	"annotations": []
}
```

Speichern Sie die Datei als `.json`. Das Label `json` am Codeblock dient nur der Syntaxhervorhebung in der Dokumentation; es macht aus dem JSON kein `.vs`-Skript.

## Funktionsbeschreibungen

Jedes Objekt in `functions` erfordert mindestens `name`, `returnType` und `paramTypes`:

| Feld | Typ | Erforderlich | Beschreibung |
| --- | --- | --- | --- |
| `name` | String | Ja | Für Skripte sichtbarer Name. |
| `returnType` | String | Ja | Skript-Typname, z. B. `int`, `string` oder `object`. |
| `paramTypes` | String-Array | Ja | Parametertypen in derselben Reihenfolge wie bei der C++-Registrierung. |
| `documentation` | String | Nein | Funktionsdokumentation. |
| `paramNames` | String-Array | Nein | Parameternamen in Parameterreihenfolge. |
| `paramDocumentation` | String-Array | Nein | Parameterdokumentation in Parameterreihenfolge. |
| `returnDocumentation` | String | Nein | Dokumentation des Rückgabewerts. |
| `annotations` | Objekt-Array | Nein | Annotationsinstanzen an der Funktion. |
| `paramAnnotations` | Array aus Objekt-Arrays | Nein | Parameterannotationen; die äußeren Positionen entsprechen `paramTypes`. |
| `returnHostTypeName` | String | Nein | Host-Typname oder Signatur für eine `object`-, `enum`- oder `function`-Rückgabe. |
| `paramHostTypeNames` | String-Array | Nein | Host-Typnamen parallel zu `paramTypes`. |
| `returnElementTypeName` | String | Nein | Elementtyp einer unären Container-Rückgabe. |
| `paramElementTypeNames` | String-Array | Nein | Elementtypen unärer Container-Parameter. |
| `returnKeyTypeName` | String | Nein | Schlüsseltyp einer Map-Rückgabe. |
| `returnValueTypeName` | String | Nein | Werttyp einer Map-Rückgabe. |
| `paramKeyTypeNames` | String-Array | Nein | Schlüsseltypen von Map-Parametern. |
| `paramValueTypeNames` | String-Array | Nein | Werttypen von Map-Parametern. |
| `paramFlags` | Ganzzahl-Array | Nein | Parameterübergabemodi; Weglassen bedeutet Wertübergabe für alle Parameter. |
| `typeParams` | String-Array | Nein | Typparameter einer generischen Host-Funktion. |
| `scriptReturnTypeName` | String | Nein | Rückgabetyp auf der Skriptseite eines generischen Aufrufs. |
| `genericHostObjectCast` | Boolean | Nein | Aktiviert die generische Host-Objekt-Konvertierung für die zugehörige generische Registrierung. |

Jedes parallele Array verwendet dieselben Parameterpositionen: `paramHostTypeNames[1]` und `paramFlags[1]` beschreiben `paramTypes[1]`. Inkonsistente Längen oder Positionen sollten gemäß der Diagnose des CLI-Validators korrigiert werden.

### Typnamen und Container-Metadaten

`returnType` und `paramTypes` verwenden die von Host-Bindungen unterstützten Typnamen:

| Typkategorie | Akzeptierte Namen |
| --- | --- |
| Primitive und aufrufbare Typen | `void`, `bool`, `char`, `short`, `int`, `long`, `float`, `double`, `string`, `wstring`, `unsigned`, `unsigned int`, `unsigned char`, `unsigned short`, `unsigned long`, `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64`, `enum`, `function`, `fn` |
| Host-Objekt | `object`, `HostObject` |
| Unäre Container | `array`, `DynamicArray`, `set`, `DynamicSet`, `multiset`, `MultiSet`, `ordered_multiset`, `OrderedMultiSet`, `queue`, `stack`, `deque`, `channel`, `priority_queue`, `PriorityQueue` |
| Maps | `map`, `DynamicMap`, `ordered_map`, `OrderedMap`, `multimap`, `MultiMap`, `ordered_multimap`, `OrderedMultiMap` |

Element-, Schlüssel- und Werttypen von Containern werden in separaten Metadatenfeldern gespeichert:

| Typ | Rückgabefelder | Parameterfelder |
| --- | --- | --- |
| `array`, Sets, Queues, Stacks, Deques, `channel` und Priority Queues | `returnElementTypeName` | `paramElementTypeNames` |
| `map`, `ordered_map`, `multimap` und `ordered_multimap` | `returnKeyTypeName`, `returnValueTypeName` | `paramKeyTypeNames`, `paramValueTypeNames` |
| `object`, `enum` und `function` | `returnHostTypeName` | `paramHostTypeNames` |

Beispielsweise kann eine Funktion, die ein `Widget`-Host-Objekt zurückgibt und `array<int>` sowie `map<string,double>` entgegennimmt, ihre Typen wie folgt beschreiben:

```json
{
	"name": "inspect_widget",
	"returnType": "object",
	"paramTypes": ["array", "map"],
	"returnHostTypeName": "Widget",
	"paramElementTypeNames": ["int", ""],
	"paramKeyTypeNames": ["", "string"],
	"paramValueTypeNames": ["", "double"]
}
```

### Parameter-Flags

Jedes Element von `paramFlags` ist eine Bitmaske:

| Wert | Bedeutung |
| --- | --- |
| `0` | Übergabe per Wert. |
| `1` (`0x01`) | Nicht-`const`-Referenz. |
| `3` (`0x01 | 0x02`) | `const`-Referenz. |

Andere Bitkombinationen sind ungültig; das `const`-Bit ist nur zusammen mit dem Referenz-Bit gültig. Die Flags müssen zur registrierten C++-Signatur passen. Ein Katalog kann aus einer C++-Funktion mit Wertübergabe keine Referenzfunktion machen.

## Host-Typen und Member

Jedes Objekt in `types` erfordert `name` und `kind`. `kind` muss `enum`, `struct` oder `class` sein:

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| `name` | String | Für Skripte sichtbarer Name. |
| `kind` | String | `enum`, `struct` oder `class`. |
| `documentation` | String | Typdokumentation. |
| `annotations` | Objekt-Array | Annotationsinstanzen am Typ. |
| `inheritable` | Boolean | Ob der Typ Ableitung zulässt. |
| `scopedEnum` | Boolean | Ob ein Enum bereichsgebundene Zugriffssemantik verwendet. |
| `hasClone` | Boolean | Ob Kopierverhalten bereitgestellt wird. |
| `hasEquals` | Boolean | Ob Gleichheitsvergleich bereitgestellt wird. |
| `hasHash` | Boolean | Ob Hashing bereitgestellt wird. |
| `hasSubclass` | Boolean | Ob die Konstruktion von Host-Unterklassen unterstützt wird. |
| `genericTemplateName` | String | Generisches Host-Template, aus dem dieser Typ instanziiert wurde. |
| `genericTypeArguments` | String-Array | Tatsächliche Typargumente für das generische Template. |
| `members` | Objekt-Array | Konstruktoren, Methoden, Eigenschaften, Felder oder Enum-Member. |

Jeder Member erfordert `kind`; gewöhnliche Member erfordern außerdem `name`. Die unterstützten Member-Arten sind:

| `kind` | Bedeutung |
| --- | --- |
| `constructor` | Konstruktor; sein Name darf ein leerer String sein. |
| `method` | Instanzmethode. |
| `staticMethod` | Statische Methode. |
| `propertyGetter` | Eigenschafts-Getter. |
| `propertySetter` | Eigenschafts-Setter. |
| `enumMember` | Enum-Member. |
| `field` | Instanzfeld. |
| `staticConstant` | Statische Konstante. |

Member akzeptieren die Dokumentations-, Annotations-, Parameter-, Rückgabe- und Typmetadaten-Felder von Funktionen. Zusätzlich unterstützen sie:

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| `enumValue` | Ganzzahl | Enum-Wert; muss eine exakte JSON-Ganzzahl im sicheren JSON-Zahlenbereich sein. |
| `enumValueInt64` | String | Vollständiger vorzeichenbehafteter 64-Bit-Enum-Wert; außerhalb des exakten JSON-Zahlenbereichs verwenden. |
| `operator` | Boolean | Ob der Member ein Operator ist. |
| `constMethod` | Boolean | Ob die Methode `const` ist. |
| `mutableThis` | Boolean | Ob die Methode das aktuelle Objekt verändern darf. |
| `nativeName` | String | Nativer Host-Name; der im Skript sichtbare Name ist `name`. |

Member verwenden dieselben Bedeutungen für `returnType`, `paramTypes` und `paramFlags` wie Funktionen. Verwenden Sie `enumMember` für Enum-Einträge. Schreiben Sie für einen Wert außerhalb des exakten JSON-Ganzzahlbereichs keine angenäherte JSON-Zahl in `enumValue`, sondern dessen Dezimaldarstellung in `enumValueInt64`.

Nicht-Enum-Member erfordern `returnType`. Konstruktoren, Methoden, statische Methoden und Eigenschafts-Setter erfordern `paramTypes`, wobei `[]` für eine Signatur ohne Argumente steht. Enum-Member erfordern `enumValue` oder `enumValueInt64`.

## Generische Templates und Typaliase

### `genericTypeTemplates`

Jedes generische Template enthält:

| Feld | Typ | Erforderlich | Beschreibung |
| --- | --- | --- | --- |
| `name` | String | Ja | Template-Name. |
| `arity` | Ganzzahl von `1` bis `255` | Ja | Anzahl der Typparameter. |
| `documentation` | String | Nein | Template-Dokumentation. |

### `typeAliases`

Jeder Alias enthält:

| Feld | Typ | Erforderlich | Beschreibung |
| --- | --- | --- | --- |
| `name` | String | Ja | Alias-Name. |
| `typeParams` | String-Array | Ja | Typparameter des Alias; darf leer sein. |
| `targetTypeName` | String | Ja | Ziel-Typname. |
| `documentation` | String | Nein | Alias-Dokumentation. |

Beispiel:

```json
{
	"version": 1,
	"genericTypeTemplates": [
		{ "name": "Box", "arity": 1, "documentation": "A generic host box." }
	],
	"typeAliases": [
		{
			"name": "WidgetId",
			"typeParams": [],
			"targetTypeName": "int",
			"documentation": "The identifier used by the host."
		}
	]
}
```

## Annotationsvokabular und -instanzen

Das Array `annotations` auf oberster Ebene ist ein Annotationsvokabular. Jeder Eintrag unterstützt:

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| `name` | String | Annotationsname. |
| `detail` | String | Kurze Kategorie- oder Signaturbeschreibung. |
| `documentation` | String | Annotationsdokumentation. |
| `arguments` | Objekt-Array | Argumentbeschreibungen für die Annotation. |
| `caseSensitive` | Boolean | Standard `true`; `false` ignoriert ASCII-Groß-/Kleinschreibung für diese Definition. |
| `targets` | Ganzzahl | Ziel-Bitmaske, Standard `131071` (alle unterstützten Ziele); gültige Werte sind `1` bis `131071`. |

Namen behalten ihre Schreibweise aus dem Quellcode. Überlappende Registrierungen werden abgelehnt, wenn sich ihre akzeptierten Schreibweisen überschneiden. Argumentnamen und Metadatenschlüssel bleiben groß-/kleinschreibungssensitiv. Jede Argumentbeschreibung darf außerdem ein rekursives `children`-Array derselben Form enthalten; es beschreibt verschachtelte Argumente, keine ausführbaren Werte. Verwenden Sie `FHostBindingRegistry::RegisterAnnotation(..., Targets, CaseSensitive)` für die native Registrierung. Katalog-Metadaten installieren keine Prozessor-Callbacks.

Jedes Vokabularargument unterstützt `name`, `detail` und `documentation`. Ein Vokabular dokumentiert verfügbare Annotationsnamen; es wendet eine Annotation nicht automatisch auf eine Funktion oder einen Typ an.

Das Feld `annotations` an einer Funktion, einem Typ oder einem Member enthält Annotationsinstanzen:

```json
{
	"name": "HOST_FUNCTION",
	"arguments": [
		{ "name": "Category", "value": "Examples|Math" },
		{ "name": "ReadOnly" }
	]
}
```

Das Feld `value` darf weggelassen werden. Das Weglassen bedeutet ein Flag-Argument ohne Wert; `"value": ""` bedeutet, dass das Argument explizit einen leeren String als Wert hat. Diese Bedeutungen sind unterschiedlich. `paramAnnotations` ist ein zweidimensionales Array aus Parameter-Annotationsinstanzen, und seine äußeren Positionen müssen mit `paramTypes` übereinstimmen.

Beziehen Sie das [Binding-Catalog-Beispiel](../../../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) aus der integrierten Resources-Dokumentation und speichern Sie eine Kopie als `bindings.sample.json` in einem beschreibbaren Arbeitsverzeichnis. Es demonstriert benutzerdefinierte Annotations-Metadaten und Host-Typen; gehen Sie nicht davon aus, dass ein funktionales SDK-Archiv diese Datei enthält. Führen Sie die folgenden Befehle aus diesem Verzeichnis heraus aus und ersetzen Sie `app.vs` durch Ihr eigenes Skript.

## Validierung, Formatierung und Laden

Die CLI stellt Befehle zur Katalogpflege bereit:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Ohne `-o` oder `--output` überschreibt `bindings format` den Eingabekatalog. Mit einem Ausgabepfad wird stattdessen diese Datei geschrieben. Die Standardausgabe enthält eine Schreibbestätigung, nicht das formatierte JSON; lesen Sie das Ergebnis aus der Ausgabedatei.

`validate` prüft JSON-Typen, erforderliche Felder, unterstützte Enum-Werte, parallele Arrays und Zahlenbereiche. `format` gibt JSON im stabilen Format der Toolchain aus. Verwenden Sie beim Formatieren in eine neue Datei einen temporären Pfad und prüfen Sie das Ergebnis, bevor Sie das Original ersetzen.

Laden Sie beim Prüfen oder Ausführen eines Skripts einen oder mehrere Kataloge mit der wiederholbaren Option `--binding-catalog`:

```powershell
veroscript --binding-catalog bindings.sample.json app.vs
```

Ein importierter Katalog stellt Sichtbarkeit und Metadaten zur Compile-Zeit bereit. Importierte Funktions- und Memberbeschreibungen ersetzen keine Laufzeit-Callbacks; wenn der Host die passende Implementierung nicht registriert hat, kann das Skript zur Laufzeit dennoch fehlschlagen.

Der Importer setzt außerdem Ressourcengrenzen durch: maximal `128 MiB` Dateigröße, `4,194,304` JSON-Werte und eine Verschachtelungstiefe von `256`. Diese Grenzen verhindern, dass ein Katalog bei der Validierung übermäßig viele Ressourcen beansprucht.

## Bindungen in C++ registrieren

Ein eingebetteter Host verwendet üblicherweise `VeroScriptSession` zum Registrieren von Bindungen. Die öffentliche Registrierungsschnittstelle umfasst:

- `RegisterNative` für einfache native Funktionen oder strukturierte Funktionen mit Parameter-Metadaten.
- `RegisterHostType` für Host-Klassen, Structs und Enums.
- `RegisterHostMember` für Konstruktoren, Methoden, statische Member, Eigenschaften und Felder.
- `RegisterHostOperator` für Operatoren auf Host-Typen.
- `RegisterHostTypeClone` für das Kopierverhalten von Host-Typen.
- `SetHostTypeInheritable` und `SetHostEnumScoped` für Typ- und Enum-Semantik.
- `RegisterHostTypeSubclassFactory` zum Konstruieren von Instanzen ableitbarer Host-Typen.
- `RegisterGenericHostTypeTemplate` und `InstantiateGenericHostType` für generische Host-Typ-Templates.
- `GetBindingCatalog` zum Auslesen des von der aktuellen Session exportierten Katalogs.

Exportieren Sie nach der Host-Registrierung den Katalog und führen Sie den CLI-Validator aus, damit Dokumentation, statische Prüfung und Laufzeitregistrierung synchron bleiben. Auf statische Host-Member wird üblicherweise über `Type.staticMethod(...)` zugegriffen; Host-Konstanten verwenden `Type::Constant`. Für den umfassenderen Engine-Lebenszyklus sowie die Verwendung von `CheckSource`/`RunSource` oder `CheckFile`/`RunFile` siehe [Host-Integration](embedding.md).

## Nullable Host-Objekt-Argumente

Ein statischer Host-Member, dessen expliziter Parameter ein `HostObject` ist, kann im Skript `nullptr` erhalten. Der Callback erhält ein leeres Host-Objekt-Handle und muss es vor der Dereferenzierung der Nutzdaten prüfen. Ein Null-Instanzempfänger bleibt ungültig; diese Regel gilt für das explizite Argument eines nullable statischen Host-Aufrufs.

## Kompatibilitätsprinzipien

Ein Binding Catalog ist Teil der öffentlichen Schnittstelle. Das Hinzufügen einer Funktion oder eines Members ist normalerweise eine kompatible Erweiterung; das Entfernen eines Eintrags, das Ändern eines Parametertyps oder Referenz-Flags, das Ändern eines Enum-Werts, das Ändern eines Host-Typnamens oder das Ändern der Member-Sichtbarkeit kann Skripte brechen. Führen Sie beim Aktualisieren eines Katalogs oder von Host-Bindungen stets Katalogvalidierung, Skriptprüfungen und die Integrationstests des Zielprojekts gemeinsam aus.

## Host-Überladungen

<a id="host-overload-resolution"></a>

Gewöhnliche Host-Instanz-/statische Methoden und native freie Funktionen unterstützen Überladungen anhand kanonischer Parametertypen und Referenzqualifizierer. Die Registrierung lehnt doppelte Parametersignaturen sowie Unterschiede, die nur den Rückgabetyp betreffen, ab. Aufrufe nutzen Argumenttypen, numerische Konvertierungen und Variant-Fallback-Regeln; gleichrangige Kandidaten werden als mehrdeutig diagnostiziert. Benannte Host-Member tragen stabile, signaturabgeleitete native Identitäten. Konstruktoren und Operatoren behalten ihre bestehenden Protokolle. Ein rein namensbasiertes `FindFunction` liefert für eine Überladungsmenge null zurück; durchlaufen Sie `GetFunctions()`, um jede Deklaration und ihre eigene Dokumentation zu prüfen. Export und Import von Binding Catalogs bewahren jede Überladung. Bestehende Einzelsignatur-Registrierungen nutzen dieselben öffentlichen APIs.

Das Weglassen von `ref` bewahrt das native Verhalten für Werteingaben/Handles; das Ersetzen des Aufruferspeichers erfordert weiterhin explizites `ref`. Eine Wertüberladung gewinnt gegenüber einer kompatiblen impliziten Referenzeingabe. Explizite Referenzen bewahren Speichertyp und Veränderbarkeit; `const ref` akzeptiert `const`-Variablen. Kompilierungserweiterungen behalten jede Überladung bei. VM, Mixed, JIT und Core AOT teilen die Kernauswahl. Der eigenständige C++-Quellcodeexport behält seinen separaten C-Linkage-Brückenvertrag und meldet nicht unterstützte benannte Host-Überladungen mit einem Core-AOT-Hinweis.

## Metadaten in nativen Callbacks

`IScriptCallInvoker::GetActiveModule()` stellt während des aktuellen nativen Callbacks entliehene, schreibgeschützte semantische Metadaten bereit. Ein Ausführungs-Host kann `nullptr` zurückgeben, wenn sie nicht verfügbar sind. Bewahren Sie diesen Zeiger, den entliehenen Invoker oder Referenzen in die Metadaten nach Rückkehr des Callbacks nicht auf; ein vorgehaltener Wert oder Programmbesitzer verlängert diesen Callback-Entleihvertrag nicht.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/bindings.md) · [de-DE](bindings.md) · [es-ES](../es-ES/bindings.md) · [fr-FR](../fr-FR/bindings.md) · [it-IT](../it-IT/bindings.md) · [ja-JP](../ja-JP/bindings.md) · [ko-KR](../ko-KR/bindings.md) · [pt-BR](../pt-BR/bindings.md) · [ru-RU](../ru-RU/bindings.md) · [zh-CN](../zh-CN/bindings.md) · [zh-TW](../zh-TW/bindings.md)
