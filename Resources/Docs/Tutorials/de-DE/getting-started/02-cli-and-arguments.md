# 02: Prüfen, Ausführen und Lesen von Argumenten

Sobald ein Skript unterschiedliche Eingaben verarbeitet, wird fest einkodierter Text im Quellcode unpraktisch. Dieses Tutorial liest Befehlszeilenargumente und nutzt `--check`, um das Programm vor der Ausführung zu validieren.

## Schritt 1: Argumente entgegennehmen

Erstellen Sie `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	print("argc=" + to_string(len(args)));
	for (int i = 0; i < len(args); i = i + 1)
	{
		print(args[i]);
	}
	return 0;
}
```

`main(string[] args)` empfängt die Argumente hinter dem Skriptpfad. Der Dateiname des Skripts ist nicht in `args` enthalten, sodass `len(args)` die Anzahl der an das Skript übergebenen Werte angibt.

## Schritt 2: Argumente übergeben

```powershell
veroscript --check argv_echo.vs
veroscript argv_echo.vs red blue
```

Die Ausgabe sieht ähnlich aus wie:

```text
argc=2
red
blue
```

Argumente treffen als Zeichenketten ein. Numerische Konvertierungen wie `to_int` akzeptieren numerische oder boolesche Werte; sie parsen keine Zeichenketten. Wenn ein Argument eine Zahl enthalten muss, definieren und prüfen Sie dessen Textformat, bevor Sie damit rechnen. Siehe [Konvertierungsfunktionen](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/builtins.md#conversions).

## Schritt 3: Ein Begrüßungswerkzeug erstellen

Speichern Sie das folgende Programm als `greet.vs` im selben Verzeichnis wie `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	string name = "world";
	if (len(args) > 0)
	{
		name = args[0];
	}

	print("hello, " + name);
	return 0;
}
```

Prüfen Sie das Programm und führen Sie es anschließend ohne und mit Argument aus:

```powershell
veroscript --check greet.vs
veroscript greet.vs
veroscript greet.vs VeroScript
```

Der erste Lauf verwendet den Standardwert; der zweite verwendet stattdessen das erste Argument.

## Schritt 4: Ein Ausführungs-Backend wählen

Die normale Ausführung verwendet standardmäßig das Mixed-Backend. Beim Vergleichen von Ausführungsmodi können Sie ein Backend explizit auswählen:

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm argv_echo.vs one two
veroscript --jit-backend="/path/to/Jit" --backend=jit argv_echo.vs one two
```

Verwenden Sie den VM-Befehl mit dem von der Runtime bereitgestellten Interpreter. Ersetzen Sie vor dem Testen des JIT-Befehls `/path/to/Jit` durch ein kompatibles Backend; ein Ladefehler bricht vor der Skriptausführung ab. Bei Erfolg übergeben beide Befehle wie zuvor `one` und `two` an `argv_echo.vs`. Zu Projektstandards, automatischer Auswahl und dem Deaktivieren von JIT siehe die [CLI-Backend-Referenz](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md#cli-backend-policy).

Debugging verwendet den VM-Debugpfad. Merken Sie sich vorerst den Ablauf: Verwenden Sie `--check` während der Entwicklung und wählen Sie nur dann ein Backend aus, wenn Sie die Ausführung vergleichen oder eingrenzen möchten.

## Übungen

1. Wenn kein Argument angegeben wird, geben Sie `usage: greet.vs <name>` aus und geben einen Rückgabecode ungleich Null zurück.
2. Lesen Sie ein zweites Argument, prüfen Sie, ob es vorhanden ist, und geben Sie dessen Länge mit `len` aus.
3. Vergleichen Sie Diagnosen aus `--lang en-US` und `--lang de-DE`.

Weiter: [Werte, Bedingungen und Schleifen](../language/03-values-and-control-flow.md).

Das vollständige Beispiel ist [`examples/argv_echo.vs`](../../../../../VeroScript/Resources/Scripts/examples/argv_echo.vs). Siehe die [CLI-Referenz](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) für alle Optionen.

Verwenden Sie für Leistungsvergleiche einen normalen Lauf mit festen Eingaben und festem Backend und planen Sie Aufwärmzeit ein. Debugging, beibehaltene Initialisierung und begrenzte Bereinigung nutzen die VM; geeignete gewöhnliche Funktionen in persistenten Sitzungen können das gewählte JIT nutzen. Der Bytecode-Cache reduziert die Kompilierungsarbeit beim Start. Verhalten und Grenzen des Sitzungs-JIT-Caches sind im [C++-Einbettungsleitfaden](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md#threads-and-hot-reload) beschrieben.

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/getting-started/02-cli-and-arguments.md) · [de-DE](02-cli-and-arguments.md) · [es-ES](../../es-ES/getting-started/02-cli-and-arguments.md) · [fr-FR](../../fr-FR/getting-started/02-cli-and-arguments.md) · [it-IT](../../it-IT/getting-started/02-cli-and-arguments.md) · [ja-JP](../../ja-JP/getting-started/02-cli-and-arguments.md) · [ko-KR](../../ko-KR/getting-started/02-cli-and-arguments.md) · [pt-BR](../../pt-BR/getting-started/02-cli-and-arguments.md) · [ru-RU](../../ru-RU/getting-started/02-cli-and-arguments.md) · [zh-CN](../../zh-CN/getting-started/02-cli-and-arguments.md) · [zh-TW](../../zh-TW/getting-started/02-cli-and-arguments.md)
