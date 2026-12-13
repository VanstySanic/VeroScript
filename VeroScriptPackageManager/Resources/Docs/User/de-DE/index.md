# Erweiterungspakete installieren und verwalten

Eine explizite Projekt-Wurzelquelle schränkt auch transitive Abhängigkeiten desselben Namens ein, die keine eigene Quelle angeben. Deren Versions- und Digest-Bedingungen gelten weiterhin; widersprüchliche explizite Quellen bleiben Fehler. Eine Offline-Protokollinstallation deklariert daher das lokale Archiv `vs-network` explizit, bevor `vs-http` oder `vs-websocket` installiert werden.

`veroscript-project.json` speichert Projektabhängigkeiten, Paketaktivierungen und Konfigurationen. Das Distributionsstammverzeichnis enthält `veroscript-package.json`; Build-Graphen verwenden `veroscript-build.json`. Jede Datei wird gegen ihr eigenes Format und Schema validiert.

Verwenden Sie den optionalen Paketmanager, um Skriptbibliotheken, Ressourcen und native Erweiterungen in ein explizites Projekt oder eine Runtime-/Core-SDK-Umgebung zu installieren. Eine Distribution besteht aus ZIP-Daten mit der Endung `.vspkg` oder `.zip` und einer `veroscript-package.json` im Stammverzeichnis. Sie unterscheidet sich von einer Skriptbibliothek `.vslib`, einer Anwendung `.vsapp` und einem Cache `.vsbc`.

## Umgebung auswählen

Befehle verwenden das Startverzeichnis als Projektstamm. `--path` wählt ein anderes Projekt aus; `--root` wählt die verifizierte Runtime-/Core-SDK-Umgebung der ausführenden CLI, und `--root --path` wählt eine andere verifizierte Komponente. Relative Pfade beziehen sich auf das Startverzeichnis. Der Projekt-/SDK-Speicher liegt standardmäßig unter `.veroscript/packages`; der Runtime-Speicher liegt standardmäßig unter `Packages`. Es gibt keinen benutzerweiten Installationsbereich, keine implizite Zusammenführung und keine automatische Installation beim Ausführen von Skripten.

## Befehle

```sh
veroscript env --json
veroscript install ./library.vspkg --path ./app
veroscript install --path ./app --locked --offline
veroscript list --path ./app --json
veroscript show example-math --path ./app
veroscript disable example-math --path ./app
veroscript enable example-math --path ./app
veroscript verify --path ./app
veroscript uninstall example-math --path ./app
veroscript clean --path ./app
veroscript pack ./library --output ./library.vspkg
veroscript --path ./app ./app/main.vs
veroscript deploy --path ./app --output ./deployment
```

`install` löst auf und installiert; `--locked` bewahrt die Lock-Datei und `--offline` verbietet Netzwerkzugriffe. Entfernte Artefakte erfordern ihren vollständigen Cache; lokale Archivquellen müssen weiterhin existieren. Ein bestehender gesperrter Verzeichnis-Snapshot kann das Entfernen seiner ursprünglichen Quelle überstehen. `--upgrade` wählt neue Versionen aus und lässt sich nicht mit `--locked` kombinieren. `list`/`show` inspizieren; `verify` prüft die Integrität; `disable` behält Dateien und Versionssperren bei, darf aber keine aktiven Abhängigkeiten brechen; `enable` stellt die Auswahl wieder her. `clean` entfernt nur nicht referenzierte eigene Generationen ohne aktive Leases.

`pack` überschreibt keine vorhandene Ausgabedatei. Verwenden Sie einen neuen Ausgabepfad oder verschieben Sie das alte Archiv, bevor Sie den Ersatz erzeugen.

## Upgrade, Deinstallation und erneute Installation

```sh
veroscript install example-math --path ./app --upgrade
veroscript install --path ./app --upgrade
veroscript uninstall example-math --path ./app
```

Der erste Befehl prüft die genannte Wurzelabhängigkeit neu; der zweite prüft den gesamten Abhängigkeitsgraphen neu. Es gibt keinen separaten Unterbefehl `update`. `--upgrade` beachtet die deklarierten Versionsbedingungen und Quellen und kann nicht mit `--locked` kombiniert werden. Das Hinzufügen einer unversionierten Registry-Abhängigkeit pinnt zunächst die gewählte exakte Version; ändern Sie die Anforderung oder installieren Sie explizit `name@version`, um diesen Pin zu verlassen. Eine lokale Verzeichnis- oder Archivabhängigkeit verwendet weiterhin diese lokale Quelle. Die [lokalen Beispiele](../../../Examples/README.md) demonstrieren beide Upgrade-Befehle ohne Registry.

Ohne `--upgrade` bevorzugt die Installation eine noch gültige gesperrte Version und verwendet identische Paketinhalte wieder. Geänderte Anforderungen, Quellen oder lokale Inhalte können eine andere Auflösung erfordern. Eine wiederholte Installation erzeugt dennoch eine neue Generation und führt Installationsaktionen, vertrauenswürdige Prozessoren und zulässige Hooks erneut aus; es handelt sich nicht um eine Operation, die jede Verarbeitung überspringt, sobald das Paket existiert. Hooks erfordern bei jedem Aufruf weiterhin `--allow-hooks`. `--locked` schränkt das Lock-Ergebnis ein und `--offline` verbietet Netzwerkzugriffe; keines von beiden unterdrückt die Installationsverarbeitung.

`uninstall` akzeptiert deklarierte Wurzelabhängigkeiten. Es entfernt die Wurzelanforderung und bereinigt Abhängigkeiten, die von den verbleibenden Wurzeln nicht mehr benötigt werden, während gemeinsame Abhängigkeiten erhalten bleiben. Entfernen oder aktualisieren Sie eine abhängige Wurzel, statt eine rein indirekte Abhängigkeit direkt beim Namen zu deinstallieren. Nicht referenzierte Installationsgenerationen können separat mit `clean` freigegeben werden, sobald keine aktiven Leases mehr bestehen.

Beim Auflösen einer ungesperrten Installation kann der Solver einen anderen Kandidaten probieren, der die Bedingungen erfüllt, wenn die Paketliste einer Abhängigkeit von ihrer Registry bestätigt fehlt oder im Offline-Cache nicht vorhanden ist. Bleibt keine Lösung übrig, nennt die Diagnose für die fehlende Liste Paket, Quelle und Abhängigkeitskette. Ein Transportfehler oder ein fehlendes Archiv bleibt ein Fehler. `--locked` erfordert die aufgezeichnete Paketidentität und schlägt fehl, wenn die benötigten Daten nicht verfügbar sind.

<a id="retarget-upgraded-core"></a>

Um von einem älteren Paketformat zu aktualisieren, bereiten Sie ein frisches Projektverzeichnis wie `./app-new` vor. Kopieren Sie Quellcode, benötigte Assets, `veroscript-project.json` und ggf. `veroscript-build.json`. Belassen Sie `veroscript.lock`, `.veroscript/` und erzeugte Deployments in der alten Umgebung. Aktualisieren Sie in der kopierten Projektkonfiguration alte Versions-Pins und lokale Quellen so, dass sie auf Pakete im Format `0.2.1` zeigen, die den Ziel- und Core-Build-Anforderungen der neuen Runtime entsprechen. Wenn das Projekt ein benutzerdefiniertes `packageManager.directory` setzt, verwenden Sie ein frisches Verzeichnis für die neue Kopie.

Verwenden Sie vom übergeordneten Verzeichnis aus die neue Runtime. Wenn mehrere Installationen im `PATH` liegen, verwenden Sie in den folgenden Befehlen den vollständigen Pfad der neuen ausführbaren Datei. Prüfen Sie vor dem Ausführen von `install`, dass `--version` die beabsichtigte Version meldet.

```sh
veroscript --version
veroscript install --path ./app-new
veroscript verify --path ./app-new
```

Die erste Installation erzeugt eine neue Lock-Datei und einen neuen Installationszustand. Wenn Sie einen Deployment-Snapshot verteilen, erzeugen Sie ihn mit `veroscript deploy --path ./app-new --output ./deployment-new` in einem neuen Ausgabeverzeichnis neu.

Verwenden Sie den folgenden Befehl, um eine Umgebung neu auszurichten, deren Paketdaten bereits die aktuellen Formate verwenden.

Führen Sie nach dem Wechsel der Core-Version oder des Core-Builds auf demselben Betriebssystem, derselben Architektur und derselben Umgebung `veroscript install --path ./app` mit der neuen Runtime aus. Eine erfolgreiche Installation validiert die Abhängigkeiten neu und aktualisiert die Lock-Datei für diesen Core. Kompatible Archive können mit ihren bestehenden Digests wiederverwendet werden. Lassen Sie `--locked` bei dieser Operation weg, da es das ursprüngliche Ziel erfordert. Verwenden Sie für ein anderes Ziel eine separate Lock-Datei.

## Ausführen und Bereitstellen

Run/Check/Eval/REPL/Watch, Bytecode-Packaging und unterstütztes Quell-AOT nutzen die ausgewählte installierte Umgebung. Ohne explizite Selektoren ermitteln Skriptläufe ein Projekt ausgehend von der Einstiegsdatei, Eval/REPL ausgehend vom Startverzeichnis, und fallen dann auf die ausführende Komponente zurück. Die Integration in LSP/DAP/Interop ist adapterspezifisch; diese Schnittstellen teilen die Paketselektoren der CLI nicht automatisch. DAP lehnt nicht unterstützte explizite Selektoren ab. AOT erfordert weiterhin die nativen Brücken des Ziels.

`deploy` erfordert ein neues Ausgabeverzeichnis und kopiert die aktivierte Laufzeit-Abhängigkeits-Closure, Ressourcen, Lizenzen sowie den portablen Lade-Snapshot. Reine Compile- und Entwicklungsabhängigkeiten werden ausgeschlossen. Ihre Anwendung bzw. `.vsapp` wird separat bereitgestellt. Eine zielübergreifende Installation validiert und kopiert Zieldaten ohne Ausführung von Zielbibliotheken; jede Plattform erfordert ihre eigene Abnahme.

Um ein installiertes Fremdziel zu exportieren, übergeben Sie dessen exakten Zieldeskriptor an `deploy --target <file>` oder rufen Sie `FInstalledEnvironment::DeployForTarget` auf. Der Export validiert und kopiert die Closure als Daten. Das Laden eines Deployments zur Ausführung erfordert weiterhin ein passendes Host-Ziel.

## Konfiguration, Fehler und Sprache

`recovery-conflict` bedeutet, dass eine Verwaltungsdatei von beiden in einer unterbrochenen Transaktion aufgezeichneten Werten abweicht. Sie wird zusammen mit `transaction.json` aufbewahrt; ein blockiertes Rollback kann `recovery-required` melden. Sichern Sie die betroffene Datei und lösen Sie das beibehaltene Journal auf, bevor Sie es erneut versuchen. Löschen Sie das Journal nicht einfach.

`--packages-dir`, `--cache-dir` und `--lockfile` überschreiben Speicherpfade explizit. Verschieben Sie eine bestehende Installation nicht durch Bearbeiten ihres Speicherpfads; installieren Sie sie stattdessen in einer neuen Umgebung neu oder erstellen Sie ein Deployment. `environment-changed` bewahrt gleichzeitige Änderungen: Lesen Sie neu ein und versuchen Sie es erneut. `layout-conflict` bedeutet, dass sich Zustands-, Lock- oder Eigentumspfade überschneiden. `restart-required` bedeutet, dass eine aktive native Implementierung nicht neben dem Ersatz koexistieren kann.

Paket-`--lang` und wiederholbares `--fallback-lang` wählen Paket-Anzeigetexte unabhängig von der Compiler-Diagnosesprache aus. Eingebaute Paketmanager-Diagnosen tragen derzeit englische Meldungen und stabile `code`-Felder; verzweigen Sie anhand von `code`, nicht anhand übersetzter Anzeigetexte. `--json` trennt maschinenlesbare Ergebnisse von Meldungen. Paketbefehle stehen in Builds ohne den optionalen Manager nicht zur Verfügung.

[Distributionen erstellen](authoring.md) · [Installierte Umgebungen aus C++ nutzen](embedding.md)

## Eine Abhängigkeitsliste installieren

```sh
veroscript install -r requirements.txt
veroscript install --requirement "config/dependencies.txt" --path ./app
veroscript install -r requirements.txt --root
veroscript install -r requirements.txt --locked --offline
```

`-r FILE`, `-rFILE`, `--requirement FILE` und `--requirement=FILE` sind wiederholbare, reine Installationsoptionen. Sie können zusammen mit einzelnen Paketargumenten verwendet werden. Der Dateiname ist beliebig; eine `.txt`-Endung ist nicht erforderlich. Dateipfade auf der Befehlszeile werden unabhängig von `--path` / `--root` relativ zum Startverzeichnis aufgelöst. Innerhalb einer Liste werden verschachtelte Listen und lokale Distributionen relativ zum Verzeichnis der enthaltenden Datei aufgelöst. Absolute Pfade, UTF-8-Pfade und Leerzeichen werden unterstützt; setzen Sie Pfade mit Leerzeichen oder Kommentarzeichen in Anführungszeichen. Backslashes in Windows-Pfaden in Anführungszeichen bleiben wörtlich; Schrägstriche funktionieren ebenfalls.

Beispiel einer UTF-8-Liste (LF/CRLF und ein optionales UTF-8-BOM werden akzeptiert):

```text
# Registry requirements use VeroScript versions.
gui==0.1.1
math >= 0.1.1, < 0.2.0 # both comparisons apply
widgets@0.1.1-beta.1
-r "lists/common.txt"
"../archives/local library.vspkg"
tools @ "../tools"
assets @ https://example.com/assets/download
```

Jede logische Zeile enthält eine Abhängigkeit oder ein lokales `-r`- bzw. `--requirement`-Include. Leerzeilen und `#`-Kommentare werden ignoriert; Inline-Kommentare erfordern Leerraum vor `#` außerhalb von Anführungszeichen. Ein nicht maskierter Backslash am Zeilenende verbindet die nächste physische Zeile mit einem Leerzeichen; Kommentare werden danach entfernt. Wiederholte Paketnamen bilden die Schnittmenge ihrer Versionsanforderungen; abweichende explizite Quellen oder Einstellungen schlagen fehl, statt einen früheren Eintrag stillschweigend zu überschreiben. Benannte direkte Referenzen prüfen den tatsächlichen Namen im Paketmanifest. Relative lokale Quellen werden in die `veroscript-project.json` des ausgewählten Projekts umgerechnet; aufgelöste URL-/Archiv-Hashes werden normal aufgezeichnet. Bestehende Projektabhängigkeiten bleiben erhalten, und explizite Listeneinträge aktualisieren die entsprechenden Wurzelanforderungen. Alle Einträge verwenden eine gemeinsame Abhängigkeitsauflösung und Installationstransaktion. `--locked`, `--offline`, `--upgrade` und Opt-in-Hooks behalten ihre übliche Semantik. Ein fehlgeschlagener Batch committet keine partielle Abhängigkeitsmenge. Gleichzeitige Änderungen an Eingabelisten machen den ausstehenden Commit ungültig.

Versionsoperatoren sind `==` / `=`, `<`, `<=`, `>` und `>=`; durch Komma oder Leerraum getrennte Vergleiche bedeuten UND. `name@<requirement>` akzeptiert außerdem die bestehende VeroScript-Syntax einschließlich `name@*`. Ein bloßer Name behält eine bestehende Projektanforderung bei; eine neue unversionierte Registry-Wurzel wird auf ihre ausgewählte Version gepinnt. `name @ <path-or-URL>` verwendet Leerraum um `@` und wählt eine direkte Quelle aus. Pfade ohne Schrägstriche sollten `./directory` oder Anführungszeichen verwenden, um sie von Paketnamen zu unterscheiden.

Dies ist ein von pip inspiriertes VeroScript-Abhängigkeitslistenformat mit VeroScript-Paketnamen und -Versionen. Python-spezifische Extras, Umgebungsmarker, VCS-/Editable-Installationen, Constraints-Dateien, `~=`, `!=` und pip-Optionen werden nicht akzeptiert. Includes müssen lokale Dateien sein; Listeninhalte expandieren keine Umgebungsvariablen, `~`, Shell-Escapes oder Globs. Konfigurieren Sie Registries, Mirrors, Zugangsdaten und Installationsberechtigungen über die bestehenden CLI-/Host-Optionen. Include-Zyklen, fehlerhaftes UTF-8 und ungültige Syntax erzeugen Datei-/Zeilendiagnosen. Lesevorgänge, Include-Tiefe/-Anzahl, Eintragsanzahl, aggregierte Metadaten, Abbruch und Fristen nutzen die bestehenden Client-Limits. Die Anforderungsdatei ist eine explizite Eingabe; ein gewöhnliches `install` verwendet weiterhin `veroscript-project.json` und sucht Textlisten nicht automatisch.

### Offline-Beispiel

Kopieren Sie das Verzeichnis `library` aus dem [lokalen Paketbeispiel](../../../Examples/README.md) nach `workspace/vendor/library`. Erstellen Sie die beiden folgenden Dateien und führen Sie anschließend die Befehle aus `workspace` aus. Das Ergebnis listet `example-math` auf; die Anforderungen werden in `veroscript-project.json` und der Lock-Datei der ausgewählten App gespeichert.

`workspace/requirements.txt`:

```text
# Local package list
-r lists/local.txt
```

`workspace/lists/local.txt`:

```text
"../vendor/library"
```

```sh
mkdir app
veroscript install -r requirements.txt --path ./app --offline
veroscript install --requirement=requirements.txt --path ./app --locked --offline
veroscript list --path ./app --json
```

Include-Zyklen, ungültige Kodierung und Verstöße gegen Ressourcenlimits werden abgelehnt. Diagnosen melden nach Möglichkeit die Quelldatei und die physische Startzeile. `requirements-changed` bedeutet, dass sich eine Liste vor dem Commit geändert hat; lesen Sie die Dateien erneut ein und versuchen Sie es noch einmal.

Bei einem expliziten URL-Eintrag verwenden `--locked` oder `--offline` einen Digest wieder, der bereits für dieselbe URL (und bei einer benannten Referenz denselben Paketnamen) aufgezeichnet wurde. Cache-Bytes werden weiterhin verifiziert; eine unbekannte oder geänderte URL kann nicht die gecachte Identität einer anderen URL übernehmen. Eine Offline-Wiederholung erfordert sowohl die gespeicherten Projektanforderungen als auch vollständige verifizierte Archivinhalte.

Eine unvollständige Installation liefert `recovery-required`, auch wenn die erste Transaktion abgebrochen wurde, bevor Projekt-/Zustandsdatensätze erstellt wurden; verwenden Sie eine explizite schreibende Paketoperation zur Wiederherstellung. Ein gültiges, vollständig angewendetes `committed`-Journal blockiert das Lesen nicht. `combine-processing` bedeutet, dass generierte Ausgaben oder native Loader für andere Abhängigkeiten oder Konfigurationen vorbereitet wurden: Installieren Sie den gewünschten Paketgraphen in einer Umgebung. `pack` ersetzt niemals eine vorhandene Ausgabe, auch keine gleichzeitig erstellte.

Paketspeicher und Verwaltungsdateien lehnen symbolische Links und Spezialeinträge ab. macOS erlaubt die root-eigenen Systemaliase `/tmp`, `/var` und `/etc` nur mit ihren erwarteten `/private/...`-Zielen, sodass gewöhnliche temporäre Projekte oder Caches diese übergeordneten Pfade nutzen können. Paketarchiveinträge und Links unterhalb des ausgewählten Speichers behalten ihre bestehenden Ablehnungsregeln.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/de-DE/index.md) · [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
