# Python AOT

`veroscript aot --target=python` wandelt ein kompiliergeprüftes
VeroScript-Programm in ein lesbares Python-Programm um. Das generierte Programm
enthält seine kleine Kompatibilitäts-Laufzeit und lädt weder die VeroScript-VM
noch `VeroScriptInterop` oder die `veroscript`-Erweiterung.

## Laufzeitgrenze

Das generierte Programm erfordert ein vom Benutzer bereitgestelltes CPython
3.11–3.15. Es läuft mit dem Interpreter des Benutzers und bündelt weder ein
Python-SDK noch Host-Bindings oder eine native VeroScript-Bibliothek. Dieses
Backend eignet sich daher für die Auslieferung als Quelltext, wenn die
Zielumgebung Python ausführen darf, nicht jedoch zum Einbetten der
VeroScript-Laufzeit in einen bestehenden Python-Prozess.

Das generierte Programm bewahrt geprüfte VeroScript-Arithmetik, Konvertierungen,
Kontrollfluss, Importe, Quellmodule der Standardbibliothek, Ausnahmen und das
unterstützte Nebenläufigkeitsmodell. Generierte Worker verwenden
Betriebssystem-Threads; Skript-Globals und statische Felder werden aus
worker-eigenen Snapshots initialisiert, während Kanäle die explizite
synchronisierte Fähigkeit zum Austausch zwischen Workern bilden. Task-Kennungen
gehören zu einem Worker und können von einem anderen Worker weder gejoint noch
abgebrochen werden.

## Einzeldatei-Ausgabe

```powershell
veroscript aot --target=python app.vs -o app.py
python app.py
```

`-I`/`--import-path` kann wiederholt werden, wenn Anwendungsimporte außerhalb
des Verzeichnisses der Einstiegsdatei liegen:

```powershell
veroscript aot --target=python -I modules app.vs -o app.py
```

Der Befehl ersetzt die Ausgabedatei erst nach erfolgreicher Generierung. Eine
fehlgeschlagene Konvertierung hinterlässt kein unvollständiges Python-Programm.

## Quell-Bundle

Verwenden Sie `--output-dir`, wenn der generierte Quelltext in ein kleines
Laufzeitmodul und ein Programmmodul aufgeteilt bleiben soll:

```powershell
veroscript aot --target=python app.vs --output-dir app_python --bundle-name app
python app_python
python -m app_python
```

Das Bundle enthält `__main__.py`, `__init__.py`, `_veroscript_runtime.py`,
`_veroscript_program.py` und `python-aot.manifest.json`. Der vollständige
Importgraph wird geprüft, bevor das Bundle geschrieben wird. Bundle-Dateien
werden vor dem Ersetzen zwischengespeichert; ein Ersetzen ist nur für ein leeres
reguläres Verzeichnis oder ein Verzeichnis mit einem gültigen
VeroScript-Python-AOT-Manifest und ohne fremde Inhalte zulässig.

Abschließende symbolische Links und Windows-Junctions werden abgelehnt. Während
des Commits wird das alte Verzeichnis beiseitegeschoben, sodass der Ausgabepfad
kurzzeitig fehlen kann. Ein fehlgeschlagener Commit versucht, es wiederherzustellen.

## Unterstützte Grenze und bewusste Ausschlüsse

Das Backend unterstützt Skalar- und Zeichenkettenwerte, Arrays, Maps, geordnete
Maps, Sets, Queues, Stacks, Deques, Funktionen, Standardwerte, Variadics,
Namensräume, Importe, Enums, Klassen, Structs, Interfaces, unterstützte
Vererbung, geprüfte Casts, optionale Werte, Ausnahmen, Switches ohne
Fallthrough, die Quellmodule `algorithm`, `numeric` und deterministisches
`random` sowie die standardmäßigen nebenläufigen Task-Wrapper.

Folgendes wird abgelehnt, da die generierte Form deren Laufzeitvertrag nicht
bewahren kann: `ref`-/`out`-Parameter, offene generische Benutzertypen (abgesehen
von standardmäßigen nebenläufigen Wrappern), Überladungsmengen,
Benutzer-Destruktoren, mehrere konkrete Basisklassen, Class-Default-Blöcke,
abgeflachte doppelte private Typnamen, `goto`/Labels, Switch-Fallthrough,
Host-Bindings, Quell-Lambdas und lokale `static`-Deklarationen. Ein nicht
unterstütztes Konstrukt erzeugt eine Diagnose und keine Teilausgabe.

Deklarieren Sie Funktionswerte mit einem expliziten `fn(...) -> T`-Typ;
`auto`-Inferenz für Funktionswerte wird nicht unterstützt. Qualifizierte
Namensraum-Funktionswerte werden unterstützt. `Super`-Empfänger und variadische
Funktionswerte werden abgelehnt; direkte variadische Aufrufe bleiben
unterstützt.

`shared<T>`- / `handle<T>`-Wrapper, aufrufbare Task-Einträge und ausführbare
Reflection werden ebenfalls abgelehnt. Diese Funktionen bleiben über das
Python-SDK verfügbar.

Beim Herunterfahren werden bestehende Kanäle geschlossen und es wird auf
Worker sowie alle Generationen der von ihnen gestarteten Tasks gewartet. Kanäle,
die während des Herunterfahrens erstellt werden, starten im geschlossenen
Zustand.

Das generierte Programm verwendet `VERO_JOIN_TIMEOUT_MS` für die begrenzte
Wartezeit beim Herunterfahren; der Standardwert ist 30000 Millisekunden. Ein
Worker, der `exit(n)` aufruft, lässt diesen Task fehlschlagen, statt den
Elternprozess zu beenden.

## Wahl zwischen Python AOT und dem Python-SDK

Verwenden Sie Python AOT, wenn ein eigenständiges, inspizierbares
Python-Quellartefakt das Bereitstellungsziel ist. Verwenden Sie das
[Python-SDK](index.md), wenn der Host VM- oder JIT-Ausführung, dynamisches
Laden, Host-Bindings, Reflection, Hot Reload, beibehaltene Callables oder
Paketoperationen zur Laufzeit benötigt.

Die eigenständige Quellwerkzeugkette ist von diesem Backend getrennt: Verwenden
Sie das [Python-Frontend](frontend.md) zur Analyse typisierter
Python-Deklarationen, [Python BindGen](bindgen.md) zur Beschreibung von
Python-Host-APIs und den [Python-Transpiler](transpiler.md) zur Umwandlung von
typisiertem Python in VeroScript.

## Laufzeitspeicher-Unterstützung

Eigenständiges AOT unterstützt derzeit weder `std::memory`-Abfragen noch Puffer,
Views oder deren Typen. Tatsächliche Aufrufe oder die Verwendung dieser Typen
erzeugen einen expliziten Generierungsfehler; das Importieren von ungenutztem
`memory.vs` oder `core.vs` bleibt unterstützt.

[Laufzeit-SDK](index.md)

Eigenständiges Python AOT unterstützt `std::console`-Textausgabe, Abfragen von
Terminal-Fähigkeiten und -Größe sowie Farb-, Cursor- und Zeilensteuerung.
Umgeleitete Ausgaben melden keine Terminal-Fähigkeiten, Null-Abmessungen und
fehlgeschlagene Steueroperationen; ungültige Namen, Modi oder Koordinaten melden
weiterhin Fehler. Unbekannte Konsolen-Builtins werden mit einer Quelldiagnose
abgelehnt.

Farb-, Stil-Reset-, Lösch- und Cursorsteuerung unter Windows nutzen native
Konsolen-APIs, ohne den ANSI-Modus zu aktivieren. Abmessungen und Koordinaten
beziehen sich auf das sichtbare Fenster; beim Löschen bleibt der Scrollback
außerhalb dieses Fensters erhalten.

## Attribut-Quellexport

Der Vergleich von Attributkonfigurationen ist eine unterstützte
schreibgeschützte Builtin-Ausnahme: `has_same_configuration(other)` führt kein
beschreibbares Aliasing ein. `try_get()` wird unterstützt; `try_get(output)`
bleibt nicht unterstützt. Siehe die Attributreferenz für diese
operationsspezifischen Grenzen.

[std::attribute](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/attribute.md)

<a id="native-bundle-api"></a>

Benutzer des nativen SDK binden `VeroScriptPythonAot.h` ein.
`FPythonAotSourceBundle` trägt `Files` und `ManifestJson`; verwenden Sie
`EmitPythonSourceBundleFromSource` / `EmitPythonSourceBundleFromFile` und
anschließend `WritePythonSourceBundle` für ein zwischengespeichertes Ersetzen
des Verzeichnisses. `BuildPythonSourceBundle` paketiert bereits generiertes
Python. Die Option `veroscript_executable` des Python-Steuerungs-Wrappers wählt
eine CLI-Programmdatei oder ein SDK-Stamm-/bin-Verzeichnis; ohne Auswahl werden
`VEROSCRIPT_EXECUTABLE`, `VEROSCRIPT_SDK` und danach `PATH` verwendet. Dieser
externe CLI-Wrapper ist getrennt vom generierten eigenständigen Programm.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/aot.md) · [de-DE](aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
