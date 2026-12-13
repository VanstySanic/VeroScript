# Diagnosen und Fehler

Probleme in VeroScript fallen im Allgemeinen in zwei Kategorien: Kompilierdiagnosen und Laufzeitfehler. Kompilierdiagnosen müssen vor der Ausführung behoben werden; Laufzeitfehler treten erst auf, wenn der betreffende Pfad ausgeführt wird.

## Kompilierdiagnosen

Die Kompilierung prüft lexikalische und syntaktische Struktur, Namenssuche, Konvertierungen, Überladungen, generische Constraints, Schnittstellenimplementierung, Modulsichtbarkeit und Deklarationsregeln. Verwenden Sie `--check`, um das Skript zu kompilieren, ohne es auszuführen:

```powershell
veroscript --check script.vs
```

Der Prüfmodus ruft `main` nicht auf und eignet sich daher für Prüfungen beim Speichern im Editor, CI-Validierung und Überprüfung vor dem Paketieren. Diagnosen enthalten Datei-, Zeilen- und Spaltenangaben, stellen saubere Quellnamen dar (unter Beibehaltung von Überladungssignaturen, Gültigkeitsbereichen, generischen Argumenten sowie Referenz-/`const`-Ebenen ohne interne Verknüpfungsmarkierungen) und weisen exakt auf ungültige `.`-/`::`-Zugriffstrennzeichen hin. Eine einzelne Ursache kann mehrere zusammenhängende Diagnosen auslösen; beheben Sie daher zuerst den frühesten Fehler.

## Laufzeitfehler

Laufzeitfehler können unter anderem entstehen durch:

- einen Array-, Zeichenketten- oder Container-Index außerhalb des gültigen Bereichs;
- ein `assert`, dessen Bedingung `false` ergibt;
- den Versuch, einen ungebundenen Delegate aufzurufen oder eine andere ungültige Laufzeitoperation auszuführen;
- eine fehlgeschlagene Datei-, Verzeichnis- oder Arbeitsverzeichnisoperation;
- eine ungültige Operation auf einem geschlossenen Kanal;
- Grenzwerte für Rekursionstiefe, Typoperationen oder Host-Bindings.

Ein Laufzeitfehler beendet die aktuelle Ausführung oder wird über das Ausführungsergebnis und den Fehlerstrom des Hosts gemeldet. Ein einbettender Host sollte `FRunResult` auswerten und bei Bedarf Fehlertext sowie Diagnosepositionen bewahren.

VM-, Mixed- und JIT-Ausführung verwenden dieselben Sprachdiagnosen. Meldet ein JIT-Kernel einen Arithmetik- oder Konvertierungsfehler, ordnet die Laufzeit ihn wieder der bestmöglichen Quellposition zu und bewahrt etwaige spezifischere Hilfsdiagnosen. Hosts sollten die strukturierte Diagnose und Position auswerten, statt den lokalisierten Anzeigetext abzugleichen.

## Skriptausnahmen

`throw` löst einen Skriptwert aus, der sich über Aufrufe hinweg ausbreiten und mit `try`/`catch` abgefangen werden kann. Ein typisierter Handler oder `catch (...)` kann Skriptausnahmen behandeln, fängt jedoch keine Engine-/Laufzeitfehler ab – einschließlich eines fehlgeschlagenen `assert`. Ein `finally`-Block wird dennoch ausgeführt, während sich eine der beiden Fehlerarten ausbreitet. Siehe [Kontrollfluss](../language-basics/control-flow.md#exceptions) für die vollständige Syntax und die Zuordnungsregeln.

## Sprache und Ausgabe

Das Befehlszeilenwerkzeug kann die Diagnosesprache auswählen:

```powershell
veroscript --lang en --check script.vs
```

Auch `VERO_LANG` kann die Standardsprache festlegen. Standardausgabe des Skripts und Diagnose-Fehlerausgabe sind getrennte Ströme und sollten in einer Host-Integration getrennt bleiben.

## Reihenfolge bei der Fehlersuche

Auf Referenzseiten sollten zuerst Deklarationen, Gültigkeitsbereiche, Typen und Modulsichtbarkeit geklärt werden. Bei einem tatsächlichen Fehler nutzen Sie `--check`, um Kompilierungsprobleme auszuschließen, reproduzieren Laufzeitfehler mit minimaler Eingabe und prüfen anschließend Host-Berechtigungen, Importpfade und Suchpfade der Standardbibliothek.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-reference/diagnostics.md) · [de-DE](diagnostics.md) · [es-ES](../../es-ES/language-reference/diagnostics.md) · [fr-FR](../../fr-FR/language-reference/diagnostics.md) · [it-IT](../../it-IT/language-reference/diagnostics.md) · [ja-JP](../../ja-JP/language-reference/diagnostics.md) · [ko-KR](../../ko-KR/language-reference/diagnostics.md) · [pt-BR](../../pt-BR/language-reference/diagnostics.md) · [ru-RU](../../ru-RU/language-reference/diagnostics.md) · [zh-CN](../../zh-CN/language-reference/diagnostics.md) · [zh-TW](../../zh-TW/language-reference/diagnostics.md)
