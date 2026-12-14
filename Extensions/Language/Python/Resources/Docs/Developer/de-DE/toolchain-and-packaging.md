# Python-Toolchain und Paketvertrag

## Strenger Vertrag für statische Werkzeuge

Das Frontend meldet `PYF0003`, wenn eine Klasse ein Feld, einen Enum-Wert, eine
Property oder eine Methodendeklaration wiederholt; zulässig ist nur der passende
einzelne Property-Setter. Der Transpiler akzeptiert `None` nur als Rückgabetyp
eines Callables, verlangt von jedem Konstruktor die Deklaration `-> None`,
verlangt als Instanzempfänger ein erforderliches positionales `self` und
akzeptiert ausschließlich `@staticmethod` als Methodendekorator.

Vor dem Laufzeit-Binding validiert BindGen außerdem den vollständigen Binding
Catalog und die tatsächlichen Python-Callables. Es lehnt doppelte Konstruktoren
oder sichtbare Member-Namen, nicht übereinstimmende
Feld-/Getter-/Setter-Signaturen sowie Konstruktoren, Funktionen, Methoden und
Property-Accessoren ab, deren erforderliche Positionsstruktur nicht exakt dem
Katalog entspricht. Solche Fehler führen weder zu einer Teilregistrierung von
Bindings noch zum Ersetzen generierter Artefakte.

## Native Erweiterung

`VeroScriptPython` ist eine CPython-Erweiterung, keine eingebettete
Python-Distribution. CMake erfordert einen CPython-Interpreter und
`Development.Module` für Python 3.11 bis 3.15. Die gewählte Implementierung muss
CPython sein; eine andere Python-Implementierung wird abgelehnt, statt still eine
inkompatible Erweiterung zu erzeugen.

Die Erweiterung linkt `VeroScriptInterop`, verwendet das CPython-ABI-Suffix der
Plattform und legt die Interop-Bibliothek neben dem importierbaren Paket ab. Der
Build stellt außerdem die passenden `localization/`- und `stdlib/`-Bäume neben
dem Paket bereit, sodass Tests und lokale Importe keine globalen `PATH`- oder
Bibliothekspfad-Änderungen erfordern.

## Werkzeuge und Komponenten

Die Pakete Frontend, BindGen, Transpiler und Python AOT werden als
Python-Werkzeugkomponenten installiert. Ihre CMake-Targets verwenden den
gewählten Interpreter für Tests und installieren relative Site-Packages-Pfade,
damit ein zwischengespeichertes Präfix verschiebbar bleibt. Das Laufzeit-Wheel
enthält die native Erweiterung, die Interop-Bibliothek, Python-Quellen,
Typinformationen, die Standardbibliothek und Katalog-Assets.

## Release-Verifizierung

Die Distributionsvalidierung prüft Importierbarkeit, Platzierung der nativen
Bibliothek, Versionsübereinstimmung, Paketinhalt, das Verhalten von Wheel und
Quellverteilung sowie die unterstützte Interpreter-/Plattformmatrix. Ein Paket,
das nur aus dem Repository-Quellbaum heraus funktioniert, ist kein gültiges
Release-Artefakt.

## Veröffentlichung der Wheel-Matrix

Die vollständige Python-Business-Veröffentlichung leitet ihre
Interpreter-Matrix aus `Extensions/Language/Python/pyproject.toml` ab:
`requires-python` und die `cibuildwheel`-Auswahl müssen übereinstimmen und
decken derzeit CPython 3.11–3.15 ab. Stellen Sie alle fünf nativen Interpreter
für Zielbetriebssystem und -architektur bereit; die Erkennung nutzt
versionierte Befehle und den Windows-`py`-Launcher. Die vollständige
Windows-Veröffentlichung akzeptiert `-PythonExecutables`; Unix akzeptiert
wiederholte `--python-executable`-Argumente. `VEROSCRIPT_PYTHON_EXECUTABLES` ist
eine alternative Liste, getrennt durch `;` unter Windows oder `:` unter Unix.
Fehlende Versionen, Debug-Builds, Free-Threaded-Interpreter und
Architekturabweichungen lassen die Vorabprüfung fehlschlagen; Interpreter werden
nicht automatisch installiert.

Führen Sie folgenden Befehl im Repository-Stammverzeichnis aus, um den
Windows-x64-Interpretersatz ohne Build zu prüfen. Wählen Sie das zum nativen
Host passende Ziel; der eigenständige Einstiegspunkt akzeptiert wiederholte
`--python`-Argumente für explizite Pfade.

```text
python Resources/Tools/Packaging/build-veroscript-python-wheels.py --target win-x64 --check-interpreters
```

Die Pipeline erzeugt eine Quellverteilung und baut jedes Wheel daraus in einem
eigenen Quell-/Build-Verzeichnis. Jedes Wheel wird mit dem passenden Interpreter
in einer frischen Umgebung installiert und anschließend von jeder
Installed-Package-Suite geprüft, die durch
`Extensions/Language/Python/Resources/Tools/Packaging/test-wheel.py` und
`pip check` ausgewählt wird. Eine vollständige Veröffentlichung erfordert den
kompletten Wheel-ABI-Satz, die Quellverteilung, konsistente Tags und native
Identitäten sowie paketierte Lizenzen. `pythonWheelVersions` im
Business-Manifest hält die Matrix für Audits ohne Checkout fest; eine teilweise
Komponentenveröffentlichung bleibt teilweise. Die Auswahl von Python baut und
validiert diese Matrix auch mit `-SkipBuild` oder `--skip-build`.

Die Python-sdist wird einmalig unter
`Release/Extensions/Language/Python/any/<version>/packages/` abgelegt; Wheels
werden anhand ihrer tatsächlichen Plattform-/ABI-Tags ausgewählt und dürfen ein
Manifest nur dann teilen, wenn diese Tags dies rechtfertigen. Zielindizes
referenzieren das sdist- und die Wheel-Manifeste gemeinsam. Prüfen Sie die
tatsächlichen sdist-Mitglieder auch bei sauberem Checkout auf `.cxx`-,
`.gradle`- und `.externalNativeBuild`-Caches; diese sind in `pyproject.toml`
explizit ausgeschlossen und werden von der Quellverteilungs-Verifizierung
abgelehnt. Behalten Sie die Quellen, Header, Build-Skripte, Metadaten und
rechtlichen Hinweise bei, die nach isoliertem Entpacken für den Build benötigt
werden.

Native SDK-/Installer-Module behalten die einzelne CPython-ABI des Haupt-Builds
bei. Linux-Wheels behalten ihre tatsächlichen nativen Tags; die Matrix belegt
keine `manylinux`- oder `musllinux`-Kompatibilität.

## Wartung der Lokalisierung

Jedes Python-Werkzeug besitzt seine eigenen
`Resources/Localization/<culture>/`-Kataloge; nur gemeinsame Meldungen gehören
zum Python-Bereich. Bei der Bereitstellung werden sie ohne doppelte
`python_tools.*`-IDs zusammengeführt. Dateien müssen UTF-8-JSON-Objekte mit
eindeutigen IDs und nicht leeren Zeichenkettenwerten sein. Eine fehlerhafte
Kultur wird übersprungen und die nächste passende Kultur versucht.

Englische Kataloge definieren die akzeptierten Nachrichten-IDs und den Vertrag
für Positionsargumente. Übersetzungen dürfen `{0}`, `{1}` und andere
nummerierte Argumente umordnen, müssen aber deren Indexmenge beibehalten;
benannte Felder sowie Attribut- oder Indexzugriffe werden nicht unterstützt.
Maskieren Sie literale geschweifte Klammern als `{{` und `}}`. Fehlende oder
ungültige Vorlagen fallen auf den effektiven englischen Katalog zurück und bei
einem Formatierungsfehler auf das eingebaute Englisch. Halten Sie die
Frontend-Lokalisierungs-Regressionstests und die Prüfungen der lokalisierten
Bereitstellung vor der Veröffentlichung grün.

Fehlerhaftes JSON, doppelte Nachrichten-IDs, Nicht-Zeichenketten- oder leere
Werte sowie ungültiges UTF-8 lehnen die betroffene Kultur ab. IDs, die nur in
Übersetzungen vorkommen, werden ignoriert.

<a id="python-package"></a>

Die Python-Gruppe besitzt das PEP-517-Projekt in
`Extensions/Language/Python/pyproject.toml`. Im Repository-Stammverzeichnis
erstellen und auditieren die folgenden Befehle einen lokalen
Wheel-/Quellverteilungskandidaten. Die Installation aus dem Checkout nutzt
`python -m pip install ./Extensions/Language/Python`. Die nativen Eingaben der
Quellverteilung sind eigenständig; der Build benötigt dennoch die gewählten
CPython-Entwicklungsdateien und die native Toolchain.
`VEROSCRIPT_PYTHON_INSTALL_DIR` ist ein relatives Installationsziel, damit das
CMake-Staging verschiebbar bleibt. Führen Sie `cibuildwheel` aus dem
Repository-Stammverzeichnis aus, wenn Sie die konfigurierte Wheel-Matrix
erzeugen; seine Builds und der Validator laden kein Release hoch.
Versionsmetadaten stammen aus `VeroScriptVersion.h` und müssen mit der geladenen
Laufzeit übereinstimmen.

```sh
python -m pip install build
python -m build Extensions/Language/Python --outdir .tmp/python-dist
python Extensions/Language/Python/VeroScriptPython/Resources/Tools/Packaging/validate_distribution.py .tmp/python-dist --expected-version 0.8.1
```

## Audits der Distributionsmetadaten

Die `Requires-Python`-Grenzen von Wheel und Quellverteilung müssen zur gesamten
deklarierten Matrix passen, derzeit `>=3.11,<3.16`. Jedes bereitgestellte
Artefakt wird auch bei einer Teilveröffentlichung geprüft. Windows-Erweiterungssuffixe
müssen zu `win32`, `win_amd64` oder `win_arm64` und der gewählten CPython-ABI
passen. Das Mindestversions-Tag eines macOS-Wheels muss das Mindest-OS sowohl
seiner Erweiterung als auch der gebündelten Interop-Bibliothek abdecken. Die
Cross-Erstellung bewahrt konfigurierte Compiler-, Toolchain-,
Generator-Plattform- und Deployment-Einstellungen und prüft die
Ziel-CPython-Header vor dem Kompilieren der Erweiterung.

Desktop- und Cross-Build-Wheels betten außerdem
`veroscript/interop-identity.json` (oder `.dist-info/veroscript-interop.json`,
`REL-05`) ein, das `schemaVersion`, `abiVersion`, `nativeVersion`, `target` und
`interopSha256` festhält. Die Release-Verifizierung prüft, dass exportierte ABI,
native Version, Ziel und SHA-256-Prüfsumme der gebündelten Interop-Binärdatei
exakt mit diesen Metadaten übereinstimmen.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](toolchain-and-packaging.md) · [es-ES](../es-ES/toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](../it-IT/toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](../pt-BR/toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
