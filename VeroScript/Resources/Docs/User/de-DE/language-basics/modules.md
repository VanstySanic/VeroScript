# Module

Module gliedern Deklarationen entlang von Quelldateigrenzen und steuern die Sichtbarkeit. Ein Modul wird normalerweise durch eine `.vs`-Datei repräsentiert, mit `import` importiert und mit `export` für andere Module zugänglich gemacht.

## Ein Modul importieren

Verwenden Sie `import`, um ein Quellmodul oder ein Bibliothekspaket zu importieren:

```VeroScript
import "string.vs";

int main()
{
	print(std::strings::join(std::strings::split("a,b,c", ","), "-"));
}
```

Wird ein Modul mehrfach importiert, verhindert seine Modulidentität doppeltes Laden. Das Importieren eines Moduls legt nicht alle seine privaten Deklarationen offen; nur exportierte Deklarationen stehen externen Modulen zur Verfügung.

## Deklarationen exportieren

Stellen Sie `export` vor eine Deklaration, um sie für importierende Module zugänglich zu machen:

```VeroScript
export struct Box<T>
{
	T value;

	Box(T initial)
	{
		value = initial;
	}

	T get() const
	{
		return value;
	}
};

int hidden_value()
{
	return 99;
}
```

`Box` ist als Teil der öffentlichen API des Moduls verfügbar, während `hidden_value` privat bleibt, da es nicht exportiert wird. Funktionen, Variablen, Strukturen, Klassen, Schnittstellen, Aufzählungen und generische Deklarationen können exportiert werden.

## Ein Modul re-exportieren

`export import` importiert ein Modul und macht die exportierten Deklarationen dieses Moduls über das aktuelle Modul zugänglich:

```VeroScript
export import "string.vs";
```

Ein anderes Modul kann die Fassade importieren und die von ihr re-exportierten Deklarationen verwenden:

```VeroScript
import "string_facade.vs";

string text = std::strings::join(std::strings::split("a,b", ","), "-");
```

Re-Exportieren macht private Deklarationen nicht öffentlich und kopiert keinen Quellcode.

## Module und Namensräume

Module verwalten Abhängigkeiten zwischen Quelldateien und deren Sichtbarkeit. Namensräume organisieren Namen innerhalb eines Moduls. Ein Modul kann mehrere Namensräume deklarieren und öffentliche Deklarationen aus Namensräumen eines anderen Moduls importieren.

## Ein Bibliothekspaket importieren

Quellmodule und binäre Bibliothekspakete verwenden dieselbe `import`-Syntax:

```VeroScript
import "DemoLibrary.vslib";
```

Ein Bibliothekspaket kann nur Deklarationen bereitstellen, die beim Erstellen exportiert wurden. Siehe [Pakete und Verteilung](../../../../../../VeroScriptCli/Resources/Docs/User/de-DE/packages.md) für Erstellung, Prüfung und Verteilung von Paketen.

## Öffentliche Makros

Siehe [Präprozessor — Öffentliche Makros](preprocessor.md#exported-macro-contract).

Verschachtelte Typen, lokale Deklarationen, Zugriffsregeln und segmentierte generische Argumente sind unter [Typ-Gültigkeitsbereiche](scope.md) beschrieben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/modules.md) · [de-DE](modules.md) · [es-ES](../../es-ES/language-basics/modules.md) · [fr-FR](../../fr-FR/language-basics/modules.md) · [it-IT](../../it-IT/language-basics/modules.md) · [ja-JP](../../ja-JP/language-basics/modules.md) · [ko-KR](../../ko-KR/language-basics/modules.md) · [pt-BR](../../pt-BR/language-basics/modules.md) · [ru-RU](../../ru-RU/language-basics/modules.md) · [zh-CN](../../zh-CN/language-basics/modules.md) · [zh-TW](../../zh-TW/language-basics/modules.md)
