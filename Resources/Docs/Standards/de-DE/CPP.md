# C++-Codestandards

Geltungsbereich: [Entwicklung und Beiträge zum VeroScript-Projekt](README.md).

Diese Datei ist der derzeit maßgebliche Standard für C++. Sofern nicht ausdrücklich als „Empfohlen“ oder „Nach Bedarf“ gekennzeichnet, gelten alle Regeln dieser Datei als verbindliche Format- und Strukturregeln.

## 1. Einrückung, Gültigkeitsbereiche und geschweifte Klammern

- Eine logische Ebene wird mit einem Tabulator eingerückt; Namensräume, Typen, Methoden, Bedingungen, Schleifen, Lambdas und lokale Gültigkeitsbereiche müssen jeweils eine Einrückungsebene hinzufügen.
- Die öffnende geschweifte Klammer muss in einer eigenen Zeile stehen und an der zugehörigen Deklaration oder Kontrollanweisung ausgerichtet sein:

  ```cpp
  void Process(const FRequest& Request)
  {
  	if (Request.bEnabled)
  	{
  		Execute(Request);
  	}
  }
  ```

- Nach der öffnenden oder vor der schließenden geschweiften Klammer ist keine Leerzeile vorgeschrieben; Leerzeilen trennen ausschließlich unterschiedliche logische Blöcke.
- Die schließende geschweifte Klammer ist an der zugehörigen öffnenden geschweiften Klammer ausgerichtet. `else`, `else if`, `catch` und das abschließende `while` eines `do` müssen in einer neuen Zeile stehen und an der zugehörigen schließenden geschweiften Klammer ausgerichtet sein; die öffnende geschweifte Klammer der Klausel steht ebenfalls in einer eigenen Zeile:

  ```cpp
  if (bPrimary)
  {
  	HandlePrimary();
  }
  else
  {
  	HandleFallback();
  }
  ```

- Alle Kontrollzweige mit Ausführungsrumpf müssen geschweifte Klammern und einen eigenen Gültigkeitsbereich verwenden, einschließlich `if`, `else`, `for`, `while`, `do`, Range-`for` und jedes `switch case`.
- Die einzige Ausnahme, bei der geschweifte Klammern entfallen dürfen, ist eine **einzeilige Guard-Clause, deren Zweigrumpf ausschließlich ein direktes `return` enthält**:

  ```cpp
  if (!bInitialized) return;
  ```

  Diese Ausnahme gilt ausschließlich für `return;` oder `return <Ausdruck>;` und darf nicht mit `else`-Ketten, Bereinigungen, Protokollierung, Zuweisungen, Makrobedingungen oder verschachtelter Logik kombiniert werden. `break`, `continue`, `throw`, `co_return` sowie jeder Zweig mit mehreren Anweisungen sind keine Ausnahme und müssen einen Block in geschweiften Klammern verwenden.

## 2. Gesamtaufbau von Typen

Typinhalte werden in folgender Reihenfolge angeordnet. Leere Blöcke ohne Inhalt werden nicht geschrieben.

1. Am Typanfang stehen bei Bedarf `friend`-Deklarationen, `using`, `typedef` und ähnliche Beziehungen oder Aliase;
2. danach stehen vom Typ benötigte Makros, etwa `DECLARE_XXX`;
3. Zugriffsbereiche erscheinen fest in der Reihenfolge `public`, `protected`, `private`;
4. innerhalb jedes Zugriffsbereichs stehen zuerst geerbte `override`-Methoden;
5. danach folgen innere Typen;
6. anschließend folgen die eigenen Methoden dieses Typs;
7. zuletzt stehen die Membervariablen.

Empfohlenes Grundgerüst:

```cpp
class FExample : public IBase, protected ISecondary
{
	friend class FExampleFactory;
	using FBase = IBase;

	DECLARE_EXAMPLE_TYPE(FExample)

public:
	//~ Begin IBase Interface
	virtual void Initialize() override;
	virtual void Shutdown() override;
	//~ End IBase Interface

	enum class EState
	{
		Idle,
		Running,
	};

	struct FOptions
	{
		bool bEnabled = false;
	};

	void Start(const FOptions& Options);

protected:
	//~ Begin ISecondary Interface
	virtual bool CanStart() const override;
	//~ End ISecondary Interface

	void NotifyStarted();

private:
	void ResetState();

	EState State = EState::Idle;
	FOptions Options;
};
```

### 2.1 Zugriffsbereiche

- `public`, `protected`, `private` müssen in dieser Reihenfolge angeordnet werden.
- Innerhalb eines Typs sollte dieselbe Zugriffsstufe möglichst nur einen zusammenhängenden Bereich bilden. Zugriffsspezifizierer werden nur wiederholt, wenn Sprache, Makroexpansion oder eine klare semantische Grenze dies erfordern; auch bei Wiederholung darf die Gesamtreihenfolge nicht durchbrochen werden.
- Membervariablen stehen entsprechend ihrer tatsächlichen Zugriffsstufe am Ende des jeweiligen Bereichs und werden nicht zwischen Methoden oder innere Typen gemischt.

### 2.2 Geerbte Methoden

- In jedem Zugriffsbereich stehen `override`-Methoden vor neu definierten Methoden des Typs.
- Bei mehreren Basisklassen wird von links nach rechts gemäß der Vererbungsliste gruppiert; innerhalb derselben Basisklasse gilt die Deklarationsreihenfolge der Schnittstelle dieser Basisklasse.
- Wenn eine Gruppe geerbter Methoden mehr als eine Methode umfasst, die zugehörige Basisklasse nicht unmittelbar ersichtlich ist oder eine Verwechslung mit eigenen Methoden naheliegt, werden paarige Markierungen verwendet:

  ```cpp
  //~ Begin ISerializable Interface
  virtual bool Serialize(FArchive& Archive) override;
  virtual bool Deserialize(FArchive& Archive) override;
  //~ End ISerializable Interface
  ```

- `Begin` und `End` müssen paarig auftreten, exakt denselben Namen tragen und den Namen der direkten Basisklasse bzw. Schnittstelle verwenden. Bei nur einer offensichtlichen `override`-Methode entfällt die Markierung nach Bedarf; sie darf nicht mechanisch für jede einzelne Funktion gesetzt werden.

### 2.3 Innere Typen

Innere Typen innerhalb desselben Zugriffsbereichs werden fest in dieser Prioritätsreihenfolge angeordnet:

1. `enum`, `enum class`;
2. `struct`;
3. sonstige Typdeklarationen, z. B. `union`, lokale Aliase, Funktionsobjekttypen;
4. `class`.

- Zwischen den Blöcken innerer Typen steht eine Leerzeile; gleichartige innere Typen folgen nach Abhängigkeiten und Namen einer gut lesbaren Reihenfolge.
- Gewöhnliche `using`- oder `typedef`-Deklarationen, die an den Typanfang gehören, dürfen nicht grundlos in den Bereich innerer Typen verschoben werden. Nur wenn ein Alias von vorangehenden inneren Typen abhängt, steht er unter „sonstige Typdeklarationen“.
- Steht eine Abhängigkeit auf einen vollständigen Typ im Konflikt zu dieser Reihenfolge, ist vorrangig eine Vorwärtsdeklaration zu nutzen; muss die Reihenfolge tatsächlich durchbrochen werden, ist der Grund unmittelbar daneben zu erläutern.

## 3. Header-Dateien, Vorwärtsdeklarationen und Implementierungsdateien

### 3.1 Header-Dateien und bedarfsorientierte Implementierungsdateien

- Der Dateikopf jeder eigenen C++-`.h`-Datei ist fest vorgegeben: zweizeilige SPDX-Urheberrechts- und Lizenzangabe, gefolgt von einer Leerzeile, dann `#pragma once`. Nach `#pragma once` folgt eine Leerzeile, danach beginnen Includes oder andere Deklarationen.

  ```cpp
  // SPDX-FileCopyrightText: <copyright-holder>
  // SPDX-License-Identifier: MIT

  #pragma once

  #include <cstdint>
  ```

- `.inl` ist ein eingebundenes Implementierungsfragment und nicht gleichbedeutend mit `.h`. Es muss ebenfalls mit der zweizeiligen SPDX-Urheberrechts- und Lizenzangabe und einer nachfolgenden Leerzeile beginnen, enthält standardmäßig jedoch **kein** `#pragma once` und erfordert keine zugehörige `.cpp`-Datei; nur wenn feststeht, dass die Datei pro Übersetzungseinheit nur einmal als headerartiger Inhalt eingebunden werden darf, wird `#pragma once` wie in `.h` verwendet.
- Eine `.h`-Datei erzwingt keine gleichnamige `.cpp`-Datei. Nur wenn Implementierungs- oder Build-Verantwortlichkeiten tatsächlich eine eigene Übersetzungseinheit erfordern, werden `.cpp`-Dateien nach Verantwortlichkeit angelegt; leere Implementierungsdateien werden nicht aus Gründen der Dateianzahl oder Verzeichnissymmetrie erstellt.
- Header, die ausschließlich Deklarationen, Typdefinitionen, Konstanten, Templates oder `inline`-Definitionen enthalten, können eigenständig bestehen. Definitionen, die im Header sichtbar sein müssen, verbleiben im Header und werden nicht aus Gründen der Dateiaufteilung verschoben.
- Ist eine `.cpp`-Datei erforderlich, liegt sie am Implementierungsort desselben Moduls und bindet den implementierten Header explizit ein. Ohne `Public/`-/`Private/`-Trennung liegt sie üblicherweise im selben Verzeichnis; mit Trennung liegt sie in einem sinnvollen semantischen Unterverzeichnis von `Private/`, ohne dass der relative Pfad exakt `Public/` spiegeln muss.
- Eine `.cpp`-Datei mit reiner Implementierungsverantwortung darf ohne gleichnamige `.h`-Datei bestehen.
- Beim Bereinigen vorhandener leerer `.cpp`-Dateien sind deren tatsächliche Build-, Registrierungs-, explizite Instanziierungs- und Plattformaufgaben zu prüfen und Build-Referenzen synchron anzupassen.
- Drittanbieter- und automatisch generierte Dateien behalten ihre jeweilige Dateiorganisation.

### 3.2 Deklarations- und Definitionsreihenfolge

- Methoden, die in `.h` deklariert sind und in `.cpp` implementiert werden müssen, sind in `.cpp` in derselben Reihenfolge wie in `.h` zu definieren.
- Auch die Gruppierung muss übereinstimmen: Die relative Reihenfolge von Implementierungen geerbter Schnittstellen sowie von `public`-, `protected`- und `private`-Methoden des Typs darf in `.cpp` nicht vertauscht werden.
- Hilfsfunktionen im anonymen Namensraum, dateilokale Konstanten und rein implementierungsinterne Typen einer `.cpp`-Datei dürfen vor den Methodendefinitionen stehen; sie verändern die relative Reihenfolge der zu Header-Deklarationen gehörenden Definitionen nicht.
- Beim Hinzufügen einer Deklaration ist gleichzeitig die passende Definitionsstelle in `.cpp` zu wählen, statt Implementierungen pauschal ans Dateiende anzuhängen.

### 3.3 Vorwärtsdeklarationen und mehrere Typen in einem Header

- Alle Vorwärtsdeklarationen werden in dieser Prioritätsreihenfolge angeordnet: `enum` → `struct` → sonstige Deklarationen → `class`.
- Vorwärtsdeklarierte `enum` müssen die in C++ gültige Opaque-Enum-Form verwenden: `enum class EName;` oder `enum EName : std::uint8_t;` mit explizit angegebenem zugrunde liegendem Typ. Ein ungescopetes `enum EName;` ohne zugrunde liegenden Typ ist unzulässig.
- In derselben Header-Datei dürfen mehrere Top-Level-Typen definiert werden; soweit keine Abhängigkeit auf vollständige Typen entgegensteht, gilt dieselbe Reihenfolge: `enum` → `struct` → sonstige Deklarationen → `class`.
- Zu „sonstige Typdeklarationen“ zählen `union`, `using`/`typedef`-Aliase und Funktionstyp-Aliase. Klassentemplates werden wie `class` eingeordnet, Strukturtemplates wie `struct`; es dürfen nicht mechanisch alle `template`-Deklarationen unter „sonstige“ eingeordnet werden.
- Verlangt eine Abhängigkeit auf einen vollständigen Typ eine andere Reihenfolge, ist zunächst eine Vorwärtsdeklaration zu prüfen; lässt es sich nicht vermeiden, hat die Abhängigkeit Vorrang und wird unmittelbar daneben kurz erläutert.

### 3.4 Standardwerte von Membervariablen und boolesche Bitfelder

- Benötigt eine Membervariable einen Anfangswert und lässt sich der Standardzustand direkt und klar an der Deklaration ausdrücken, ist der Standardwert an der Deklaration anzugeben.
- Werte, die von Konstruktorparametern, Laufzeitzustand oder anderen Member-Initialisierungen abhängen, gehören in die Initialisierungsliste des Konstruktors; schreiben Sie keine irreführenden festen Standardwerte, nur um dieser Regel formal zu genügen.
- Boolesche Member, die lediglich einen Schalterzustand abbilden, sich für kompakte Speicherung eignen und weder Adressbildung, Referenzierung, atomare Operationen noch ein stabiles externes Binärlayout erfordern, nutzen vorrangig ein 1-Bit-Bitfeld, z. B. `uint8 bEnabled : 1;` (oder `std::uint8_t bEnabled : 1;`). Die Bitbreite lautet `: 1`; `uint8` ist der Speichertyp, nicht die Bitbreite.
- Der aktuelle Mindeststandard dieses Projekts ist C++17. In C++17 dürfen Bitfelder keine Standard-Memberinitialisierung innerhalb der Klasse verwenden; benötigt ein Bitfeld einen von Null verschiedenen oder expliziten Anfangszustand, ist es über die Initialisierungsliste des Konstruktors zu initialisieren. Schreiben Sie kein `uint8 bEnabled : 1 = true;`, solange kein Sprachstandard verwendet wird, der diese Syntax unterstützt.

## 4. `switch` und Ausführungszweige

- Jedes `switch` muss ein `default` enthalten.
- `case` und `default` stehen auf der Inhaltsebene des `switch`; die geschweiften Klammern des Zweigrumpfs darunter sind eine Ebene weiter eingerückt, und die Anweisungen innerhalb der Klammern eine weitere Ebene:

```cpp
switch (Kind)
{
case EKind::First:
	{
		HandleFirst();
		break;
	}
case EKind::Second:
	{
		HandleSecond();
		break;
	}
default:
	{
		HandleUnknown();
		break;
	}
}
```

- Besteht der einzige Ausführungspfad einer `case`-Marke aus einem direkten `return` oder `return <Ausdruck>`, das die aktuelle Methode unmittelbar beendet, darf die einzeilige Guard-Clause-Ausnahme aus Abschnitt 1 angewendet werden; unter dieser Marke dürfen keine Protokollierung, Bereinigung, lokale Deklarationen, Bedingungen oder weiteren Anweisungen stehen. Andernfalls müssen alle `case`- und `default`-Zweige den oben gezeigten eigenen Block in geschweiften Klammern verwenden.
- Auch wenn `default` konstruktionsbedingt keine Geschäftsaktion ausführt, müssen der Block in geschweiften Klammern und ein explizites `break` erhalten bleiben. Nur wenn der Grund für das Nichtbehandeln nicht aus dem Kontext offensichtlich ist, wird ein kurzer englischer Kommentar ergänzt.
- Verlassen Sie sich nicht auf implizites Fallthrough. Ist ein Durchfallen beabsichtigt, verwenden Sie die im Projekt zulässige explizite Markierung und begründen Sie sie.
- Abgesehen von der in Abschnitt 1 streng definierten direkten `return`-Guard-Clause verwenden alle Ausführungszweige geschweifte Klammern.

## 5. Präprozessormakros

- `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` und `#endif` werden auf derselben **logischen Ebene** wie der umschlossene Code eingerückt; Präprozessorbedingungen fügen keine zusätzliche Einrückungsebene hinzu.
- Vom Makro umschlossener Code muss nach dem Entfernen des Makros seine ursprüngliche Ebene und Lesbarkeit behalten:

  ```cpp
  void Initialize()
  {
  	#if WITH_DIAGNOSTICS
  	RegisterDiagnostics();
  	#endif

  	StartRuntime();
  }
  ```

- Bedingte Makros sollen möglichst vollständige semantische Blöcke umschließen und keine einzelne Deklaration oder keinen einzelnen Ausdruck in schwer lesbare Fragmente zerschneiden.
- Zusammengehörige Makros behalten dieselbe Einrückung; `#endif` darf bei längeren Blöcken nach Bedarf einen kurzen Bedingungskommentar zur Erkennung tragen.
- Durch Makros erzeugte Deklarationen folgen weiterhin der Typlayout-Reihenfolge dieser Datei.

## 6. Kommentare und Bereiche

- Einzeilige Hinweise verwenden `//` und stehen unmittelbar über der beschriebenen Deklaration bzw. dem Block; kurze Zeilenendkommentare sind nur zulässig, wenn sie die Lesbarkeit nicht beeinträchtigen.
- Mehrzeilige API-Semantik, Eigentümerschaft, Threading, Fehlerbedingungen oder komplexe Invarianten verwenden Dokumentationskommentare `/** ... */`.
- Wiederholen Sie in Kommentaren nicht, was der Name bereits klar aussagt, etwa `// Gets the name` vor `GetName()`.
- Erläuterungsbedürftige Membervariablen dokumentieren vorrangig Einheiten, Eigentümerschaft, Lebensdauer, Thread-Einschränkungen, Cache-Invalidierungsbedingungen oder Beziehungen zu anderen Feldern.
- `//~ Begin <Name> Interface` / `//~ End <Name> Interface` werden ausschließlich für Blöcke geerbter Schnittstellen verwendet und dürfen nicht als Überschriften für gewöhnliche Methodenbereiche zweckentfremdet werden.
- Andere größere Blöcke dürfen kurze erläuternde Kommentare tragen, vorrangig soll die Struktur jedoch durch das feste Layout dieses Standards selbsterklärend sein.

## 7. Weitere empfohlene Regeln

- Derzeit wird für `.cpp` oder `.h` keine feste Include-Reihenfolge oder -Gruppierung vorgeschrieben; maßgeblich sind Lesbarkeit und Build-Anforderungen der jeweiligen Datei. Die Anordnung von Vorwärtsdeklarationen richtet sich weiterhin nach Abschnitt 3.3.
- Verwenden Sie `nullptr` für Nullzeiger und explizite Casts für potenziell verlustbehaftete Typumwandlungen.
- Ressourceneigentum, möglicherweise leere Objekte und threadübergreifende Callbacks müssen in Typ- oder Methodenkommentaren klar dokumentiert werden.
- Leere Funktionen, Standardimplementierungen und bewusst ignorierte Parameter drücken ihre Absicht möglichst kurz und lesbar aus; erzeugen Sie keine sinnlosen lokalen Variablen oder leeren Blöcke aus reiner Formalität.

## 8. Vom Maintainer noch zu ergänzen

Für die folgenden Themen bestehen noch keine verbindlichen Regeln und sie werden nach Entscheidung des Maintainers ergänzt: Benennungsdetails, Templates/Concepts, Ausnahmestrategie, Smart-Pointer-Strategie, Test-Framework, Formatierungswerkzeug und Zeilenbreite. Die Include-Reihenfolge ist derzeit ausdrücklich nicht vorgeschrieben.
