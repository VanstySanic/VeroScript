# Gültigkeitsbereich

Der Gültigkeitsbereich (Scope) bestimmt, wo ein Name im Quellcode gültig ist. Zu den üblichen Gültigkeitsbereichen in VeroScript gehören Modul-, Namensraum-, Funktions-, Block- und Member-Gültigkeitsbereiche.

## Block-Gültigkeitsbereich

Geschweifte Klammern innerhalb einer Funktion oder einer Kontrollflussanweisung bilden einen Block. Eine lokale Variable ist ab ihrer Deklaration bis zum Ende ihres umschließenden Blocks gültig:

```VeroScript
int main()
{
	int outer = 1;

	if (outer > 0)
	{
		int inner = 2;
		print(outer);
		print(inner);
	}

	// inner is out of scope here.
	print(outer);
}
```

Ein innerer Block kann auf Namen zugreifen, die bereits in einem äußeren Block deklariert wurden. Ein äußerer Block kann nicht auf lokale Variablen zugreifen, die in einem inneren Block deklariert wurden.

## Funktions-Gültigkeitsbereich

Funktionsparameter und lokale Variablen gehören zum Gültigkeitsbereich der Funktion. Verschiedene Funktionen können denselben lokalen Namen verwenden; jede Deklaration ist eigenständig:

```VeroScript
void first()
{
	int value = 1;
	print(value);
}

void second()
{
	int value = 2;
	print(value);
}
```

## Modul-Gültigkeitsbereich

Variablen, Funktionen und Typen, die auf oberster Ebene deklariert werden, gehören zum aktuellen Modul. Deklarationen, die nicht exportiert werden, stehen normalerweise nur innerhalb des Moduls zur Verfügung; exportierte Deklarationen können gemäß den Importregeln von anderen Modulen verwendet werden.

## Namensraum-Gültigkeitsbereich

Ein Namensraum fasst Deklarationen in einem eigenen Namensbereich zusammen:

```VeroScript
namespace math
{
	int add(int left, int right)
	{
		return left + right;
	}
}

int main()
{
	print(math::add(1, 2));
}
```

Auf Namensraummitglieder kann mit `.` oder `::` zugegriffen werden. Ein Namensraum ersetzt kein Modul: Module organisieren Datei- und Paketimporte, während Namensräume Deklarationsnamen strukturieren.

### Stammqualifizierte Namen

Ein führendes `::` beginnt die Namenssuche im globalen Stamm-Gültigkeitsbereich:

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

`::GlobalValue` fällt nicht auf den aktuellen Namensraum, einen lokalen Typalias oder eine `using namespace`-Direktive zurück. Verwenden Sie diese Form, wenn gezielt die Deklaration auf Stammebene gemeint ist. Dieselbe Stammqualifizierung kann verwendet werden, um einen Typ oder Namensraum auf Stammebene zu benennen, und `using namespace ::Name` ist gültig.

## Member-Gültigkeitsbereich

Felder und Methoden in einer Struktur, Klasse oder Schnittstelle gehören zum Member-Gültigkeitsbereich des Typs. Der Zugriff wird durch `public`, `protected` und `private` eingeschränkt:

```VeroScript
class Counter
{
private:
	int value = 0;

public:
	int get()
	{
		return value;
	}
};
```

Memberfunktionen können `this` verwenden, um auf das aktuelle Objekt zuzugreifen. Statische Member hängen nicht von einer bestimmten Objektinstanz ab und unterliegen anderen Zugriffsregeln.

## Namensverdeckung

Ein innerer Gültigkeitsbereich darf denselben Namen wie ein äußerer Gültigkeitsbereich deklarieren. Die innere Deklaration verdeckt dann die äußere Deklaration. Vermeiden Sie unnötige Verdeckung (Shadowing), da sie die Namenssuche schwerer lesbar macht.

## Verschachtelte und lokale Typen

Typen dürfen verschachtelte Klassen, Strukturen, Schnittstellen, Aufzählungen und Typaliase deklarieren. Verwenden Sie `Outer::Inner`; jedes generische Segment liefert seine eigenen Argumente, zum Beispiel `Outer<int>::Inner<string>`. Ein öffentlicher verschachtelter Typ ist über einen exportierten äußeren Typ zugänglich. Private/geschützte Pfade und öffentliche Aliase unterliegen den gewöhnlichen Zugriffsprüfungen.

Ausführbare Blöcke dürfen lokale Typen deklarieren. Ihre Namen sind ab der Deklaration bis zum Ende des Blocks sichtbar; ein anderer Block kann sie verdecken. Lokale Typen können sichtbare Typen, Aliase, Aufzählungskonstanten und generische Parameter verwenden. Sie erfassen (capture) keine umschließenden Variablen und kein äußeres `this`. Übergeben Sie ein Objekt explizit, um auf dessen Instanzmember zuzugreifen. Statische Member behalten einen Speicherplatz pro konkretem Typ und Ausführungsinstanz.

```VeroScript
class Outer<T>
{
public:
	struct Inner<U>
	{
		T key;
		U value;
	};
};

void main()
{
	Outer<int>::Inner<string> item = Outer<int>::Inner<string>();
	item.key = 7;
	item.value = "saved";
	struct Result
	{
		int count = 1;
	};
	Result result = Result();
	print("{} {} {}", item.key, item.value, result.count);
}
```

Nicht-lokale verschachtelte Methoden können mit `T Outer<T>::Inner<U>::read() { ... }` definiert werden, auch in einer importierten Quelldatei, die die passende Definition bereitstellt. Lokale Typen behalten ihre Methodenrümpfe innerhalb der lokalen Deklaration oder in einem prozessor-generierten Rumpf. Eigenständige Vorwärtsdeklarationen, das Wiederöffnen eines Typrumpfs sowie Definitionen lokaler Methoden aus einer anderen Datei werden nicht unterstützt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/scope.md) · [de-DE](scope.md) · [es-ES](../../es-ES/language-basics/scope.md) · [fr-FR](../../fr-FR/language-basics/scope.md) · [it-IT](../../it-IT/language-basics/scope.md) · [ja-JP](../../ja-JP/language-basics/scope.md) · [ko-KR](../../ko-KR/language-basics/scope.md) · [pt-BR](../../pt-BR/language-basics/scope.md) · [ru-RU](../../ru-RU/language-basics/scope.md) · [zh-CN](../../zh-CN/language-basics/scope.md) · [zh-TW](../../zh-TW/language-basics/scope.md)
