# 01: Ihr erstes Skript

Dieses Tutorial hat ein Ziel: ein Skript erstellen, ausführen und eine Ausgabezeile sehen.

## Was Sie lernen

- Was ein minimales VeroScript-Programm enthält.
- Wie man ein Skript ausführt.
- Wie man ein Skript prüft, ohne es auszuführen.
- Was `main` und `print` bewirken.

## Schritt 1: Eine Datei erstellen

Erstellen Sie `hello.vs` in Ihrem Arbeitsverzeichnis:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

Es gibt zwei wichtige Bestandteile: `main` ist der Einstiegspunkt des Skripts, und `int` gibt den Exit-Status des Prozesses zurück. `print` schreibt eine Zeichenkette auf die Standardausgabe. `void main` wird weiterhin unterstützt, aber vollständige Programme verwenden in der Regel `int main` und geben bei Erfolg explizit `0` zurück.

## Schritt 2: Erst prüfen, dann ausführen

Führen Sie diese Befehle im Verzeichnis aus, das `hello.vs` enthält:

```powershell
veroscript --check hello.vs
veroscript hello.vs
```

Die Ausgabe sollte wie folgt aussehen:

```text
Hello, World!
```

`--check` kompiliert die Datei und meldet Probleme, ohne `main` auszuführen. Verwenden Sie es während der Entwicklung zuerst und führen Sie das Skript erst aus, nachdem die Prüfung erfolgreich war.

## Schritt 3: Die Ausgabe nützlich machen

Ändern Sie das Skript wie folgt:

```VeroScript
int main()
{
	string name = "Ada";
	print("Hello, " + name + "!");
	return 0;
}
```

Nun sollte Folgendes erscheinen:

```text
Hello, Ada!
```

`string name` deklariert eine Zeichenkettenvariable. Der Operator `+` verkettet die Zeichenketten.

## Falls etwas schiefgeht

- Wenn `veroscript` nicht gefunden wird, prüfen Sie, ob die CLI installiert ist und im `PATH` liegt.
- Wenn `hello.vs` nicht gefunden wird, prüfen Sie das aktuelle Verzeichnis im Terminal oder übergeben Sie einen absoluten Pfad.
- Führen Sie `veroscript --lang de-DE --check hello.vs` aus, um Diagnosen auf Deutsch anzufordern.

## Übungen

1. Ersetzen Sie den Namen durch Ihren eigenen.
2. Ergänzen Sie `string language = "VeroScript";` und geben Sie einen Satz aus, der beide Variablen verwendet.
3. Entfernen Sie ein Semikolon, führen Sie `--check` aus, lesen Sie die Diagnose und korrigieren Sie die Datei.

Weiter: [Prüfen, Ausführen und Lesen von Argumenten](02-cli-and-arguments.md).

Das vollständige Minimalbeispiel ist [`examples/hello.vs`](../../../../../VeroScript/Resources/Scripts/examples/hello.vs). Zur Syntax siehe [Grundsyntax](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/basic-syntax.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/getting-started/01-first-script.md) · [de-DE](01-first-script.md) · [es-ES](../../es-ES/getting-started/01-first-script.md) · [fr-FR](../../fr-FR/getting-started/01-first-script.md) · [it-IT](../../it-IT/getting-started/01-first-script.md) · [ja-JP](../../ja-JP/getting-started/01-first-script.md) · [ko-KR](../../ko-KR/getting-started/01-first-script.md) · [pt-BR](../../pt-BR/getting-started/01-first-script.md) · [ru-RU](../../ru-RU/getting-started/01-first-script.md) · [zh-CN](../../zh-CN/getting-started/01-first-script.md) · [zh-TW](../../zh-TW/getting-started/01-first-script.md)
