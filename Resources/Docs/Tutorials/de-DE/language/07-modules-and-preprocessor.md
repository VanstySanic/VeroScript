# 07: Module, Importe und der Präprozessor

Sobald ein Programm mehr als eine Datei umfasst, strukturieren Module Abhängigkeiten und öffentliche APIs. Der Präprozessor wählt Quellcode vor der Kompilierung aus. Dieses Tutorial beginnt mit einer privaten Implementierung und exportiert nur die Funktion, die andere Dateien benötigen.

## Schritt 1: Ein Modul erstellen

Erstellen Sie `math_utils.vs`:

```VeroScript
export int square(int value)
{
	return value * value;
}

int hidden_value()
{
	return 99;
}
```

`export` macht `square` zu einem Teil der öffentlichen Deklarationen des Moduls. `hidden_value` bleibt privat für das Modul und ist keine öffentliche Bibliotheks-API.

Erstellen Sie `main.vs`:

```VeroScript
import "math_utils.vs";

int main()
{
	print(square(7));
	return 0;
}
```

Führen Sie beide Dateien aus demselben Verzeichnis aus:

```powershell
veroscript --check main.vs
veroscript main.vs
```

## Schritt 2: Ein Modul erneut exportieren

Erstellen Sie `facade.vs`:

```VeroScript
export import "math_utils.vs";
```

Der Einstiegspunkt kann nun allein die Fassade importieren:

```VeroScript
import "facade.vs";

int main()
{
	print(square(8));
	return 0;
}
```

Das erneute Exportieren stellt weiterhin nur die Deklarationen bereit, die das ursprüngliche Modul exportiert hat; `hidden_value` wird dadurch nicht öffentlich.

## Schritt 3: Eine Kompilierzeit-Bedingung hinzufügen

Der Präprozessor wählt Quellcode zur Kompilierzeit aus; verwenden Sie gewöhnliche `if`-Anweisungen für Laufzeitentscheidungen:

```VeroScript
#define MESSAGE "development"

#ifdef RELEASE
#define MESSAGE "release"
#endif

int main()
{
	print(MESSAGE);
	return 0;
}
```

Definieren Sie `RELEASE` auf der Befehlszeile:

```powershell
veroscript --check main.vs
veroscript -D RELEASE main.vs
```

Makros werden vor der Kompilierung expandiert. Vermeiden Sie es, Makros wie Funktionen zu benennen, und verwenden Sie eine echte Funktion, sobald die Logik umfangreicher wird.

## Schritt 4: Deklarationen mit einem anonymen Namensraum gruppieren

Ein anonymer Namensraum verwendet `namespace { ... }`. Er gruppiert Deklarationen, ohne eine weitere Qualifizierung hinzuzufügen. In VeroScript ist er transparent; er erzeugt keinen synthetischen Namensraum und bietet keine interne Bindung im C++-Stil.

```VeroScript
namespace
{
	int local_helper()
	{
		return 6;
	}
}

int main()
{
	print(local_helper());
	return 0;
}
```

Innerhalb eines benannten Namensraums behalten die Member den umschließenden Namensraum:

```VeroScript
namespace Diagnostics
{
	namespace
	{
		int code()
		{
			return 200;
		}
	}
}

int main()
{
	print(Diagnostics::code());
	return 0;
}
```

Verwenden Sie `export` an einzelnen Deklarationen, wenn ein anderes Modul sie sehen soll. Ein anonymer Namensraum selbst wird nicht exportiert und macht Deklarationen nicht von sich aus privat.

## Übungen

1. Exportieren Sie eine Funktion `cube` und rufen Sie sie aus dem Hauptmodul auf.
2. Erstellen Sie eine Fassade, die sowohl das Zeichenkettenmodul als auch Ihr Mathematikmodul erneut exportiert.
3. Fügen Sie einen `#if`-Zweig hinzu, der in einem Debug-Build zusätzliche Informationen ausgibt.
4. Platzieren Sie eine Hilfsfunktion in einem anonymen Namensraum innerhalb eines benannten Namensraums und rufen Sie sie über die umschließende Qualifizierung auf.

Siehe [Module](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/modules.md), [Präprozessor](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/preprocessor.md) und [Namensräume](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/namespaces.md). Die mitgelieferten Beispiele sind [`examples/reexport_main.vs`](../../../../../VeroScript/Resources/Scripts/examples/reexport_main.vs) und [`examples/preprocessor.vs`](../../../../../VeroScript/Resources/Scripts/examples/preprocessor.vs).

Weiter: [Zeichenketten, Dateien und Pfade](../standard-library/08-strings-files-and-paths.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/language/07-modules-and-preprocessor.md) · [de-DE](07-modules-and-preprocessor.md) · [es-ES](../../es-ES/language/07-modules-and-preprocessor.md) · [fr-FR](../../fr-FR/language/07-modules-and-preprocessor.md) · [it-IT](../../it-IT/language/07-modules-and-preprocessor.md) · [ja-JP](../../ja-JP/language/07-modules-and-preprocessor.md) · [ko-KR](../../ko-KR/language/07-modules-and-preprocessor.md) · [pt-BR](../../pt-BR/language/07-modules-and-preprocessor.md) · [ru-RU](../../ru-RU/language/07-modules-and-preprocessor.md) · [zh-CN](../../zh-CN/language/07-modules-and-preprocessor.md) · [zh-TW](../../zh-TW/language/07-modules-and-preprocessor.md)
