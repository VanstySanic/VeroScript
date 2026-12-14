# Befehlszeilenwerkzeug

Das Befehlszeilenprogramm heißt `veroscript`. Es kann Skripte ausführen, ohne Ausführung kompilieren und prüfen, Quelltext auswerten, eine REPL starten, einen DAP-Debugger starten, Pakete bauen, Binding-Kataloge validieren und AOT-Quellcode erzeugen.

## Projekt initialisieren

```sh
veroscript project init
veroscript project init --path "./MyProject"
veroscript build --path "./MyProject"
```

Die Initialisierung erstellt fehlende `veroscript-project.json` und `veroscript-build.json` mit Version `0.1.1`, leeren Abhängigkeiten und einem portablen Anwendungsziel, das `app.vsapp` erzeugt. Eine neue Build-Konfiguration legt zudem eine minimale `main.vs` an, falls sie fehlt. Vorhandene reguläre Dateien werden als `Kept` gemeldet und niemals überschrieben; eine vorhandene Build-Konfiguration behält ihre eigene Einstiegsrichtlinie. Verzeichnis- und Symlink-Konflikte an Dateizielen liefern einen Fehler. Ein erneuter Aufruf ergänzt fehlende Konfigurationsdateien. `project --help` und `project init --help` zeigen die Nutzung an, ohne Dateien zu schreiben.

Ohne `--path` ist das aktuelle Arbeitsverzeichnis das Projektverzeichnis. Relative Pfade beziehen sich auf das Startverzeichnis des Befehls; absolute Pfade und `--path=<directory>` werden unterstützt, und fehlende Verzeichnisse werden angelegt. Der Verzeichnisname wird zu einem gültigen kleingeschriebenen ASCII-Projektnamen normalisiert und fällt bei Bedarf auf `my-project` zurück; das Verzeichnis selbst wird nicht umbenannt. Die Initialisierung ist lokal und führt weder Abhängigkeitsinstallationen noch Skriptausführungen durch. `veroscript.lock` wird durch eine erfolgreiche Installation erzeugt, und `.veroscript/` wird bei Bedarf von der Paketverwaltung angelegt. Die Build-Ausführung erfordert eine CLI mit Build-Diensten. Siehe das [minimale Projektbeispiel](../../../Examples/Project/README.md).

## Befehlsformen

```powershell
# Ein Quellskript oder Anwendungspaket ausführen
veroscript [options] hello.vs [args...]
veroscript [options] DemoApp.vsapp [args...]

# Ohne Ausführung prüfen
veroscript --check hello.vs

# Quelltext ausführen
veroscript -e 'print(1 + 2);'

# REPL starten
veroscript -i

# C++17-AOT-Quellcode erzeugen (Standardziel)
veroscript aot hello.vs -o generated.cpp

# Eigenständigen Python-Quellcode erzeugen
veroscript aot --target=python hello.vs -o generated.py

# Deterministisches C#-Quell-Bundle erzeugen
veroscript aot --target=csharp hello.vs --output-dir generated --bundle-name App

# Binding-Katalog validieren oder formatieren
veroscript bindings validate catalog.json
veroscript bindings format catalog.json -o formatted.json

# Paket inspizieren
veroscript package inspect DemoApp.vsapp
```

Ein `main` mit `string[] args` erhält die Argumente nach dem Skriptpfad; der Pfad selbst ist nicht in `args` enthalten. Ein parameterloses `main` ignoriert zusätzliche Argumente. Der Rückgabewert eines `int main` wird zum Prozess-Exit-Code; ein regulär beendetes `void main` liefert Erfolg zurück.

Der Prozess-Exit-Code der CLI ist das Endergebnis des Skripts: Der Rückgabewert von `int main` wird zurückgegeben, `exit(n)` hat Vorrang, und `void main` oder ein `int main`, das seine schließende geschweifte Klammer erreicht, liefert `0`. Dies unterscheidet sich von der `FRunResult`-Semantik der Einbettungs-API; ein einbettender Host sollte anhand von `bSuccess` entscheiden, ob die Engine regulär abgeschlossen wurde, und `ExitCode` getrennt prüfen.

## Häufige Optionen

| Option | Zweck |
| --- | --- |
| `-e <source>` / `--eval <source>` | Führt Quelltext aus; nicht kombinierbar mit `-i`, `--check` oder Watch-Modus. |
| `-i` / `--interactive` | Startet die REPL. |
| `--repl-strict` | Erfordert `-i`; beendet sich mit Exit-Code ungleich Null, wenn die letzte REPL-Eingabe fehlgeschlagen ist. |
| `-I <path>` / `--import-path <path>` | Hängt einen Modulsuchpfad an; wiederholbar. |
| `--stdlib-path <path>` | Fügt ein Stammverzeichnis für die Standardbibliothek hinzu. |
| `--implicit-import <file>` | Importiert eine Datei in jede kompilierte Quelle; wiederholbar. Bearbeitet die Quelle nicht und re-exportiert Deklarationen nicht automatisch. |
| `--no-circular-imports` | Lehnt zyklische Modulabhängigkeiten ab; Zyklen sind standardmäßig zulässig. |
| `--allow-circular-imports` | Stellt explizit das Standardverhalten wieder her, zyklische Modulabhängigkeiten zu erlauben. |
| `--allow-project-wide-access` | Erlaubt projektweiten Zugriff auf nicht exportierte Deklarationen; sparsam verwenden. |
| `--binding-catalog <file>` | Lädt Host-Binding-Kataloge; wiederholbar und zusammengeführt. Verfügbar für reguläre Check-/Run-Modi, jedoch nicht mit `-e`, `-i` oder Watch-Modus. |
| `-D name[=value]` / `--define name[=value]` | Definiert ein objektähnliches Makro oder ein Symbol für bedingte Kompilierung. |
| `--macro NAME(params)=body` | Definiert ein strukturiertes Funktionsmakro im Host-Stil; `--predefined-macro` ist ein Kompatibilitätsalias. |
| `--check` | Kompiliert und meldet Diagnosen ohne Ausführung; nicht kombinierbar mit `-e`, `-i` oder Watch-Modus. |
| `--lang <tag>` | Wählt eine Diagnosesprache aus den geladenen Kulturverzeichnissen aus. Die Standardressourcen werden durch die mit der Distribution ausgelieferten Kulturverzeichnisse bestimmt; benutzerdefinierte Katalogstämme können weitere Sprachen bereitstellen. |
| `-o <path>` / `--output <path>` | Ausgabepfad für AOT oder die Formatierung von Binding-Katalogen. |
| `--output-dir <path>` | Ausgabeverzeichnis für mehrteilige C#- oder Python-AOT-Bundles. |
| `--bundle-name <name>` | Portabler Stammname für Quell-Bundles; bei Auslassung wird der Eingabename verwendet. |
| `--manifest <path>` | Pfad für das C#-Bundle-Manifest; bei Auslassung wird das Ausgabeverzeichnis verwendet. |
| `--target <name>` | AOT-Ziel: `cpp` (Standard), `csharp` oder `python`. |
| `-h` / `--help` / `-?` | Zeigt die Hilfe an. |
| `--version` | Zeigt Version, Plattform und JIT-Fähigkeiten an. |

## Ausführungs-Backends und Cache

| Option | Zweck |
| --- | --- |
| `--backend=vm` oder `--backend vm` | Verwendet ausschließlich die Bytecode-VM. |
| `--backend=mixed` oder `--backend mixed` | Verwendet JIT, sofern unterstützt, und fällt auf die VM zurück; dies ist der Standard. |
| `--backend=jit` oder `--backend jit` | Erfordert ein kompatibles JIT-Modul, das explizit oder automatisch über die Modulumgebung gewählt wird; geeigneter Code wird frühzeitig kompiliert, mit VM-Fallback vor dem Einstieg für nicht unterstützte Funktionsrümpfe. |
| `--bc-cache=off` / `--bc-cache=on` | Deaktiviert oder aktiviert `.vsbc`-Bytecode-Caching; standardmäßig aktiviert. |
| `--bc-cache-dir <path>` | Wählt ein gemeinsames Bytecode-Cache-Verzeichnis; bei Auslassung wird der Benutzer-Cache der Plattform verwendet. |
| `--vm-backend <id\|file\|directory>` / `--vm-backend=<id\|file\|directory>` | Wählt den Interpreter: mitgeliefertes `vs-bytecode`, eine kompatible Datei bzw. ein kompatibles Verzeichnis oder eine installierte Backend-ID, wenn Paketunterstützung verfügbar ist. Unabhängig von der Ausführungsrichtlinie. |

Eine vollständige Runtime liefert ihren passenden Interpreter in `Vm/` mit; behalten Sie dieses Verzeichnis bei der Bereitstellung der CLI bei. `--vm-backend=vs-bytecode` wählt dieses mitgelieferte Backend aus. Andere bloße IDs werden nur in der explizit gewählten installierten Umgebung aufgelöst, wenn Paketunterstützung aktiv ist; die Installation allein wählt sie nicht aus. Datei- und Verzeichnispfade werden relativ zum Startverzeichnis aufgelöst und müssen zur Runtime passen. `--vm-backend` wählt den Interpreter, während `--backend=vm|mixed|jit` die Ausführungsrichtlinie und `--jit-backend` eine JIT-Implementierung wählt. Eine Kompilierung, die Skriptprozessoren ausführt, benötigt ebenfalls den gewählten Interpreter; reguläres Prüfen ohne solche Prozessoren führt das Einstiegsskript nicht aus.

Die eigenständigen Werkzeuge `veroscript-dap` und `veroscript-lsp` liefern ein passendes Backend in `Vm/` neben ihrer ausführbaren Datei mit. Verwenden Sie `--vm-backend=<file-or-directory>` für ein kompatibles Backend an einem anderen Ort oder `vs-bytecode` für das mitgelieferte Backend. Mit `auto` kann ein eigenständiger lokaler DAP-Start die VM-Auswahl der installierten Umgebung übernehmen. Relative Pfade starten am Startverzeichnis des Werkzeugs. DAP lädt es beim Starten eines Debug-Ziels. LSP lädt es beim Ausführen einer Skript-Kompiliererweiterung. Verwenden Sie `--vm-backend=none`, um das Backend zu deaktivieren. Reguläre LSP-Analyse bleibt verfügbar. Verwenden Sie `./none` für eine Datei oder ein Verzeichnis dieses Namens.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

Beim Debuggen wird die VM verwendet. `--watch` startet bei jeder Änderung einer überwachten Datei einen neuen Lauf mit der gewählten Ausführungsrichtlinie.

## Wahl eines Backends für Performance-Arbeiten

Die Backends VM, Mixed und JIT-bevorzugt implementieren dieselbe Sprachsemantik. Das Mixed-Backend ermöglicht geeignetem heißem Code die optimierte Stufe bei beibehaltenem VM-Fallback; das JIT-bevorzugte Backend fordert die Kompilierung frühzeitiger an, garantiert jedoch nicht, dass jede Funktion kompiliert wird.

Verwenden Sie für Leistungsmessungen einen regulären Lauf ohne Debugging. Beim Debuggen wird die VM genutzt. Ein Bytecode-Cache beeinflusst die Kompilierzeit, nicht jedoch die Dauerlaufkosten des Skripts. Halten Sie für belastbare Vergleiche Arbeitslast, Prozesslebensdauer, Cache-Zustand und gewähltes Backend konstant und berücksichtigen Sie die Aufwärmphase vor der Messung.

## Watch-Modus

`--watch` führt das Skript erneut aus, sobald sich eine Quelldatei oder ein zugehöriges Modul ändert. `--watch-once` aktiviert den Watch-Modus und beendet sich nach dem ersten Lauf mit Exit-Code ungleich Null. Prüfmodus, Auswertung, REPL, Debugging und Paketdateien lassen sich nicht mit dem Watch-Modus kombinieren; ein gebautes Paket unterstützt `--watch` nicht.

## Debugging

DAP über Standardeingabe und Standardausgabe:

```powershell
veroscript --debug hello.vs
```

DAP über TCP:

```powershell
veroscript --debug --dap-port=4711 hello.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 hello.vs
```

`--dap-port` akzeptiert Werte von `1` bis `65535`; `--dap-bind` wählt die Empfangsadresse, nutzt standardmäßig `127.0.0.1` und erfordert `--debug --dap-port`. Im Debug-Modus liefern DAP `launch` oder `attach` das Programm und seine Argumente; ein über die Befehlszeile angegebener Skriptpfad belegt das Programm vor, und nachgestellte Befehlszeilenargumente werden zu Standard-Skriptargumenten für diese Anfrage. Verwenden Sie das eigenständige `veroscript-dap` über Standardeingabe und Standardausgabe für einen lokalen Dateistart, der installierte Projektabhängigkeiten lädt. Siehe [Debugging](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md) für die vollständige Protokollgrenze.

## Pakete, AOT und Kataloge

Bauen Sie Anwendungs- und Bibliothekspakete mit `--emit-package`. `--package-file` kann wiederholt Quellmodule hinzufügen, `--package-version` setzt eine vorzeichenlose Paketversion und `--strip-package-debug` entfernt Quelldatei- und Zeilentabelleninformationen. Diese Optionen sind nicht mit `-e`, `-i`, `--check`, Watch-Modus oder Debugging kombinierbar. Siehe [Pakete und Distribution](packages.md).

Der Unterbefehl `aot` erfordert ein Quellskript. Das Standardziel ist C++17 und nutzt `-o`/`--output`, um eine Übersetzungseinheit auszugeben. Verwenden Sie `--target=python`, um eigenständigen Python-3.11–3.15-Quellcode zu erzeugen, oder `--target=csharp`, um C#-Quellcode für .NET 8/9 zu erzeugen. Python und C# unterstützen `--output-dir` und `--bundle-name` für Quell-Bundles; `--manifest` steht für C#-Bundle-Ausgaben zur Verfügung. Das Ergebnis ist Quellcode, keine gelinkte ausführbare Datei. Siehe [C++-AOT](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/aot.md), [Python-AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/aot.md) und [C#-AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/aot.md).

`bindings validate` prüft einen Katalog, während `bindings format` ihn normalisiert; letzterer kann mit `-o`/`--output` eine neue Datei schreiben. Siehe [Host-Bindings](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md).

## Diagnosen und Umgebungsvariablen

```powershell
veroscript --lang en-US --check script.vs
veroscript --version
```

Häufige Umgebungsvariablen sind:

| Variable | Zweck |
| --- | --- |
| `VERO_PATH` | Modulsuchpfade; `;` unter Windows und `:` unter Unix. |
| `VERO_STDLIB_PATH` | Stammverzeichnisse für die Standardbibliothek. |
| `VERO_CACHE_DIR` | Verzeichnis für den Bytecode-Cache. |
| `VERO_LANG` | Diagnosesprache, z. B. ein beliebiges kanonisches BCP-47-Tag aus dem aktuellen Katalogstamm. |
| `VERO_LOCALIZATION_DIR` | Stammverzeichnis für Lokalisierungskataloge. |
| `VERO_MAX_CALL_DEPTH` | Gesamtes Limit für die Rekursions-Aufruftiefe. |

Befehlszeilenoptionen überschreiben die entsprechenden Umgebungseinstellungen. Ein nicht unterstütztes System- oder `VERO_LANG`-Gebietsschema fällt auf Englisch zurück; ein explizit nicht unterstützter `--lang`-Wert wird als Argumentfehler abgelehnt. Verwenden Sie `veroscript --version`, um die installierte Version zu prüfen.

Lokalisierungsstämme verwenden die Struktur `localization/<culture>/<component>.json`. Siehe [Lokalisierung von Diagnosen](../../../../../VeroScript/Resources/Docs/User/de-DE/localization.md) für Validierung, Suchreihenfolge und Kataloge auf Modulebene.

## Unicode-Pfade und -Argumente

Unter Windows empfängt die CLI Unicode-Prozessargumente und konvertiert sie vor dem Dispatch nach UTF-8. Nicht-ASCII-Skriptpfade, importierte Modulpfade und an `main(string[] args)` übergebene Argumente behalten daher ihren Text. Quelldateien und Lokalisierungs-JSON verwenden UTF-8; Werkzeuge, die umgeleitetes stdout oder stderr lesen, sollten diese Streams als UTF-8 dekodieren.

## Backend-Auswahl

<a id="cli-backend-policy"></a>

`vm`, `mixed` und `jit` wählen die Ausführungsrichtlinie unabhängig von der Auswahl des JIT-Backends. Die Runtime bündelt kein JIT. In einer installierten Modulumgebung übernimmt das Weglassen von `--jit-backend` den Wert aus `services.jit.backend`; eine nicht gesetzte Wahl fällt auf `auto` zurück, das aktivierte Kandidaten in aufsteigender Reihenfolge der Backend-ID prüft und das erste kompatible nutzbare Backend auswählt. `--jit-backend=auto` überschreibt die Konfiguration; `--jit-backend=none` deaktiviert JIT. Eine Backend-ID, Bibliotheksdatei oder ein Verzeichnis kann auch explizit gewählt werden; eine ungültige explizite Auswahl meldet einen Fehler. `auto` meldet zudem ungültige Kandidaten-IDs oder widersprüchliche aktive Provider für dieselbe Backend-ID. Die automatische Auswahl erfordert eine Modulumgebung. Ist JIT deaktiviert oder findet die automatische Auswahl kein nutzbares Backend, verwendet `mixed` die VM, während erzwungenes `jit` vor der Ausführung fehlschlägt. Platzieren Sie CLI-Optionen vor dem Skriptpfad. Beim Debuggen wird die VM verwendet. Nicht unterstützter Code kann vor dem Einstieg zurückfallen; ein Fehler nach dem Einstieg wiederholt niemals Seiteneffekte.

Einheitliche Regeln für automatische, explizite und deaktivierte Auswahl sind unter [Auswahl von Dienst-Backends](../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

```sh
veroscript --vm-backend=auto --jit-backend=auto main.vs
veroscript --jit-backend=none --backend=mixed main.vs
```

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
```

## Skript-Kompiliererweiterungen

Siehe [Skript-Kompiliererweiterungen](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/compiler.md#source-extension-activation).

<a id="cli-compiler-options"></a>

`--compiler-config <key=value>` fügt einen Zeichenketten-Konfigurationseintrag hinzu; wiederholen Sie die Option für unterschiedliche Schlüssel. Werte werden nicht als JSON geparst, und doppelte Schlüssel werden abgelehnt; `--compiler-instructions` und `--compiler-timeout` begrenzen die Arbeit von Erweiterungen; `--no-compiler-imports` deaktiviert die Quellaktivierung, während konfigurierte Erweiterungen verfügbar bleiben. Erweiterungen laufen in der Kompilier-VM mit kooperativem Abbruch und eingeschränkten Diensten; gewöhnliche Laufzeitimporte verleihen keine Kompilierberechtigung. Generierter Code unterliegt weiterhin den normalen Sprachregeln. Eigenständige Exporte führen generierten Geschäftscode aus, statt eine Erweiterungs-VM beizubehalten. Hinweise zum Schreiben von Prozessoren finden Sie im Entwicklerhandbuch.

[Skript-Kompiliererweiterungen](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/compiler.md)

Das standardmäßige Gesamtbudget für Erweiterungen beträgt 1.000.000 VM-Instruktionen und 2.000 ms. Ein Wert von Null deaktiviert das jeweilige Budget; die Limits unterbrechen keinen blockierenden nativen Callback.

`install -r <file>` / `install --requirement=<file>`: [Abhängigkeitslisten-Dateien](../../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/index.md).

## Befehle nativer Module

Befehle, die von einem installierten, aktivierten Paket mit der nativen Rolle `cli` bereitgestellt werden, sind in dessen gewählter Projekt- oder Komponentenumgebung direkt verfügbar. Verwenden Sie die tatsächlichen Befehls- und Optionsnamen dieses Pakets. Wählen Sie mit `--path <directory>` vor den Moduloptionen ein anderes Projekt aus.

Für eine lokale Bibliothek wiederholen Sie `--cli-module <file>` nach Bedarf. Relative Bibliothekspfade beziehen sich auf das Startverzeichnis; der Loader akzeptiert Bibliotheksdateien, keine Verzeichnis- oder `PATH`-Suchen. Verwenden Sie `.dll` unter Windows und passendes `.so`/`.dylib` unter Linux/macOS. Platzieren Sie Umgebungs-/Backend-Optionen und Bibliotheksselektoren vor Moduloptionen, gefolgt vom Befehl oder Skript; nachfolgende Argumente werden unverändert weitergeleitet.

Modulbefehlsnamen haben Vorrang vor gleichnamigen Dateien; verwenden Sie `./name`, um eine solche Datei auszuführen. Integrierte Befehle/Optionen sowie doppelt registrierte Namen können nicht ersetzt werden. Modulbefehle lassen sich nicht mit Check-, Eval-, REPL-, Watch-, Debug-/DAP- oder Bytecode-Ausgabemodi kombinieren. `--help` listet registrierte Befehle/Optionen auf; `<command> --help` zeigt die Nutzung ohne Konfiguration oder Ausführung an. Die Registrierung lädt das native Modul dennoch. Befehlsausgaben und Beschreibungen stammen aus dem Modul; `--lang` übermittelt seinen Callbacks die gewählte Sprache, übersetzt deren Text jedoch nicht automatisch. Die Hilfe der Core-CLI und einige Validierungsmeldungen bleiben auf Englisch.

```text
veroscript my-command arg
veroscript --path ./project --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll my-command --help
```

## Parallele Kompilierung und inkrementeller Festplatten-Cache (`CORE-09`, `CORE-11`)

Diese Flags gelten für `--check` auf Nicht-Paket-Quelldateien:

- `--compile-threads <n>`: Steuert die Mehrkern-Parallelität der Kompilierung (`0` wählt die automatische Obergrenze `<= min(75% cores, 8)`, `1` erzwingt explizit Single-Thread-Kompilierung, und WebAssembly ist stets Single-Threaded). Ein- und mehrthreadige Läufe erzeugen deterministischen, byte-identischen Bytecode sowie identische Diagnosereihenfolge.
- `--incremental-cache <dir>`: Aktiviert den lokalen inkrementellen Festplatten-Cache `VSIC v3` (`mod_<sha256_24>.vsic`, standardmäßig 64 MiB Kontingent mit mtime-Verdrängung, atomare Temp-Rename-Schreibvorgänge) für prozessübergreifende Wiederverwendung wie `veroscript --check --incremental-cache <dir> main.vs`. Ältere `VSIC v1`/`v2`-Shards sowie jede Vertrags-/Versionsabweichung, Shard-Beschädigung, Prozessoren mit `Cacheable = false`, Kompilierungswarnungen oder nicht beschreibbare Verzeichnisse invalidieren automatisch oder fallen lautlos auf In-Memory-Kompilierung zurück, ohne `VSBC`, `.vsapp`/`.vslib` oder die C-Interop-ABI `0x102` zu verändern.

```sh
veroscript --check --compile-threads 4 --incremental-cache /absolute/vsic-cache main.vs
```

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
