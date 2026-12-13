# Dateien und atomare Ausgabe

`VeroScriptNetworkFiles.h` stellt `FFileExecutor(context, options)` bereit – einen begrenzten gemeinsam genutzten Pool pro Kontext; spätere Executoren müssen identische Pool-Optionen verwenden. Standardwerte: 2 Worker, 32 ausstehende Aufgaben, 64-KiB-Blöcke, 2 ms Fallback-Poll. Bereiche: 1–8 Worker, 1–4096 Aufgaben, Blöcke höchstens das Kontext-Pufferlimit und 16 MiB. Überschüssige Aufgaben melden `QueueFull`; blockierte Streams belegen keinen Datei-Worker.

Pfade sind UTF-8; relative Pfade erfordern ein explizites absolutes `BaseDirectory`, niemals implizit das aktuelle Arbeitsverzeichnis. Übergeordnete Verzeichnisse werden nicht angelegt; es werden nur reguläre Dateien unterstützt. Lesevorgänge legen den Bereich anhand der Größe beim Öffnen fest; ein späteres Kürzen ist ein `Read`-Fehler, keine Momentaufnahme nebenläufiger Inhalte. Leeren Sie den `Body` eines Lesevorgangs während der Ausführung statt erst nach dem Warten. Schreibvorgänge übernehmen einen unverbrauchten Einzel-Reader-Stream und schließen ihn bei Erfolg, Fehlschlag oder Abbruch; wiederverwendete oder abgebrochene Quellen melden `State`. Lesen unterstützt `Offset`/`Length`/`MaxBytes`, Schreiben `ExpectedLength`/`MaxBytes`. Native Zähler sind `uint64` mit Prüfungen auf vorzeichenbehaftete native Offsets; im Skript wird nicht-negatives `int64` verwendet, `-1` nur für unbekannte Länge/Gesamtgröße.

Die Ausgabe verwendet eine exklusive temporäre Geschwisterdatei, flusht standardmäßig vor dem Commit und überschreibt nur bei `ReplaceExisting`. `Commit` schaltet den sichtbaren Inhalt atomar um, ohne Verzeichnis-Dauerhaftigkeitsgarantie bei Stromausfall. `PrefixPath`/`PrefixLength` kopiert ein unverändertes Präfix exakter Länge in begrenzten Blöcken, auf dasselbe Ziel jedoch nur mit autorisiertem Überschreiben. `ExpectedLength` schließt das Präfix ein. Zu kurze oder überschüssige deklarierte Längen melden `Protocol`, Überschreitungen von `MaxBytes` melden `Limit`. Ergebnisse und Kontingente werden vor dem Commit vorbereitet.

Nicht committete temporäre Dateien werden entfernt, sofern `KeepPartial` nicht gesetzt ist; in diesem Fall identifiziert `PartialPath` sie. Logischer Abbruch kann mit System-E/A oder Umbenennung konkurrieren und bereits committete Dateien nicht rückgängig machen. Der Fortschritt enthält `Bytes`/optionales `TotalBytes`/`Path`/`PartialPath`/`CleanupSystemCode`/`PhysicalComplete` sowie `Commit` (`0 Uncommitted`, `1 Committing`, `2 Committed`, `3 Failed`). Warten Sie auf `PhysicalComplete` und prüfen Sie `Commit`/Fehler; Bereinigungsfehler bewahren den nativen Code. `Executor.Close` stoppt nur seine eigenen Aufgaben, `context.Shutdown` führt alle Datei-Worker zusammen und kann auf nicht unterbrechbare Systemaufrufe warten. Worker führen keine Skripte aus. Verwaltete Kontingente schließen Betriebssystem-Caches und Aufruferkopien aus.

Im Skript konfiguriert `create_file_executor` oder `create_file_executor_with_limits` den Pool. `make_file_read_options`/`make_file_write_options` setzen Pfad/Basis, Bereiche sowie Byte-/Zeitlimits; Schreiboptionen ergänzen erwartete Länge, Präfix und Commit-Richtlinie. Leeren und pollen Sie kontinuierlich, statt `HostDriven`-Arbeit zu blockieren.

## Standardwerte

| API | Wert |
| --- | --- |
| `FFileReadOptions::MaxBytes` | `256 MiB` |
| `FFileWriteOptions::MaxBytes` | `256 MiB` |
| `bReplaceExisting / bKeepPartial / bFlushToDisk` | `false / false / true` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](files.md) · [es-ES](../../es-ES/Reference/files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](../../it-IT/Reference/files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](../../pt-BR/Reference/files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
