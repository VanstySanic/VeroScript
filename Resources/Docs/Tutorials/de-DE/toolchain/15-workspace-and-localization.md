# 15: Projektoptionen und Diagnose-Lokalisierung konfigurieren

Verwenden Sie CLI-Optionen, um Importpfade, Definitionen und Skriptargumente festzulegen. Diese Toolchain-Einstellungen ändern die Sprachsemantik von VeroScript nicht.

## Übungsdateien vorbereiten

Verwenden Sie eine passende Runtime mit der mitgelieferten VM und den Lokalisierungsressourcen. Erstellen Sie ein beschreibbares Übungsverzeichnis mit `main.vs` sowie den Unterverzeichnissen `src` und `shared`. Speichern Sie die drei folgenden Dateien und führen Sie alle Befehle in diesem Übungsverzeichnis aus. Importpfade und Definitionen gelten pro Aufruf; sie werden in jedem Befehl wiederholt, der `main.vs` prüft oder ausführt.

### main.vs

```VeroScript
import "score.vs";

int main(string[] args)
{
#ifdef FEATURE_SCORE
	print("score={}, argc={}", scoreValue(), len(args));
#else
	print("feature disabled");
#endif
	return 0;
}
```

### src/score.vs

```VeroScript
import "settings.vs";

export int scoreValue()
{
	return baseValue() + 2;
}
```

### shared/settings.vs

```VeroScript
export int baseValue()
{
	return 40;
}
```

Mit `FEATURE_SCORE=1` gibt der Lauf mit den Argumenten `demo 42` die Zeile `score=42, argc=2` aus und liefert Null zurück. Das Entfernen der Definition wählt den Zweig `feature disabled`. Eine erfolgreiche Prüfung liefert Null zurück, ohne `main` aufzurufen.

## Schritt 1: Kompilierungsoptionen konfigurieren

Übergeben Sie Importpfade mit `-I` und Definitionen mit `-D`; wiederholen Sie diese Optionen für mehrere Werte. Die CLI liest ihre Optionen direkt.

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

## Schritt 2: Ein Ausführungs-Backend wählen

Verwenden Sie für diese Übung die von der Runtime bereitgestellte VM, sodass kein optionales JIT-Paket benötigt wird. Der folgende Befehl übergibt `demo` und `42` an `main.vs` und bewahrt die normale Ausgabe und den Exit-Status des Skripts. Weitere Richtlinien und die Auswahl der Modulumgebung sind in der [CLI-Backend-Referenz](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md#cli-backend-policy) beschrieben.

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

## Schritt 3: Vor dem Ausführen prüfen

Prüfen Sie den Einstiegspunkt vor der Ausführung:

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

`main(string[] args)` erhält die Argumente hinter dem Skriptpfad; der Pfad selbst steht nicht in `args`. Der Exit-Code des CLI-Prozesses ergibt sich aus dem Endergebnis von `int main`, `void main` oder `exit(n)`.

## Schritt 4: Eine Diagnosesprache wählen

Verwenden Sie `--lang`, um eine Sprache für einen einzelnen CLI-Aufruf zu wählen:

```powershell
veroscript --lang de-DE --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript --lang en-US --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

Sie können `VERO_LANG` auch für die aktuelle PowerShell-Sitzung setzen. Das Umgebungsvariablen-Beispiel stellt das vorherige `VERO_LANG` nach der Prüfung wieder her:

```powershell
$tutorialPreviousLanguage = $env:VERO_LANG
try
{
	$env:VERO_LANG = "de-DE"
	veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
	$env:VERO_LANG = $tutorialPreviousLanguage
}
```

Sprach-Tags werden aus bereitgestellten Katalogverzeichnissen erkannt. Fehlende Übersetzungen fallen auf Englisch zurück; ein nicht unterstützter expliziter `--lang`-Wert ist ein Argumentfehler.
Parser-Deklarationsdiagnosen, einschließlich ungültiger `static class`- und `static struct`-Deklarationen, verwenden in CLI und LSP dieselben stabilen IDs und Kataloge. Nutzen Sie die Diagnose-ID für Tooling-Logik; behandeln Sie die übersetzte Nachricht als Anzeigetext.

## Schritt 5: Ein Projekt-Lokalisierungsverzeichnis bereitstellen

Kopieren Sie den vollständigen `localization/`-Baum der Distribution in das Projekt und behalten Sie die vollständige `en-US`-Basis bei. Das folgende Layout zeigt den Sprachkatalog; behalten Sie auch die übrigen kopierten Katalogdateien bei.

```text
localization/
  en-US/
    language.json
    ...
  de-DE/
    language.json
    ...
```

Wählen Sie den Projektbaum explizit mit `VERO_LOCALIZATION_DIR` aus: Kataloge neben der ausführbaren Datei haben Vorrang vor automatischer Erkennung im Arbeitsverzeichnis. Das Beispiel stellt die vorherige Einstellung nach dem Befehl wieder her.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang de-DE --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

`en-US` definiert die vollständige Basis. Andere qualifizierte kanonische BCP-47-Verzeichnisse dürfen nur Dateien und Nachrichten-IDs enthalten, die im englischen Baum vorhanden sind. Fehlende übersetzte Dateien oder Schlüssel fallen auf Englisch zurück. Dateien müssen flache UTF-8-JSON-Objekte mit Zeichenkettenwerten, ohne doppelte Schlüssel und ohne nachgestellten Inhalt sein. Um eine Sprache hinzuzufügen, ergänzen Sie deren kanonisches Verzeichnis und JSON-Dateien in diesem ausgewählten Baum.

## Übungen

1. Entfernen Sie `-D FEATURE_SCORE=1` in einem Lauf und beobachten Sie `feature disabled`; stellen Sie es wieder her und bestätigen Sie `score=42, argc=2` mit `demo 42`.
2. Übergeben Sie drei Argumente an den Einstiegspunkt und geben Sie sie in `main(string[] args)` aus.
3. Entfernen Sie bei ausgewähltem Projektbaum `diag.expected_expression` aus `de-DE/language.json`, führen Sie den folgenden Befehl aus und bestätigen Sie, dass „expected expression“ auf Englisch erscheint.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang de-DE -e 'int main() { return +; }'
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

[CLI-Referenz](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) · [Lokalisierung](../../../../../VeroScript/Resources/Docs/User/de-DE/localization.md)

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/15-workspace-and-localization.md) · [de-DE](15-workspace-and-localization.md) · [es-ES](../../es-ES/toolchain/15-workspace-and-localization.md) · [fr-FR](../../fr-FR/toolchain/15-workspace-and-localization.md) · [it-IT](../../it-IT/toolchain/15-workspace-and-localization.md) · [ja-JP](../../ja-JP/toolchain/15-workspace-and-localization.md) · [ko-KR](../../ko-KR/toolchain/15-workspace-and-localization.md) · [pt-BR](../../pt-BR/toolchain/15-workspace-and-localization.md) · [ru-RU](../../ru-RU/toolchain/15-workspace-and-localization.md) · [zh-CN](../../zh-CN/toolchain/15-workspace-and-localization.md) · [zh-TW](../../zh-TW/toolchain/15-workspace-and-localization.md)
