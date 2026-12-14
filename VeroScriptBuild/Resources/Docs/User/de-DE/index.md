# Anwendungen bauen und paketieren

`--build-file <file>` wählt eine beliebige Konfigurationsdatei über einen absoluten Pfad oder einen Pfad relativ zum Startverzeichnis des Befehls aus. Ohne `--path` wird ihr übergeordnetes Verzeichnis zum Projektstamm; mit `--path` bleiben Konfigurationseingaben relativ zu diesem gewählten Stammverzeichnis. Der Standarddateiname ist `veroscript-build.json`.

Der optionale Dienst `VeroScriptBuild` führt einen strikten `veroscript-build.json`-Graphen aus. Pfade innerhalb der Konfiguration beziehen sich auf das explizit gewählte Projektstammverzeichnis. CLI-Pfade beziehen sich auf das Startverzeichnis; kein Befehl ändert das Prozessverzeichnis.

`--profile <name>` wählt ein in `profiles` deklariertes Profil aus; der Standardwert ist `release`. `--target <name>` wählt ein Ziel aus und kann mehrfach angegeben werden. Ohne explizite Zielauswahl gelten die konfigurierten `defaultTargets`.

```sh
veroscript build --path /absolute/project --plan --json
veroscript build --path /absolute/project --build-file /absolute/config/release.json --plan --json
veroscript build --path /absolute/project
veroscript build --path /absolute/project --target application --profile release
veroscript /absolute/project/dist/release/portable/application/sample.vsapp
```

`--plan` validiert Referenzen und friert Eingaben ein, ohne Prozessoren, benutzerdefinierte Schritte, Installations-Hooks oder Unterprozesse auszuführen. `--allow-process` und `--allow-script` autorisieren die entsprechenden benutzerdefinierten Schritte ausschließlich während der Ausführung. Build installiert keine Abhängigkeiten: Installieren und sperren Sie das Projekt zuerst, wenn Pakete erforderlich sind. Führen Sie eine bereitgestellte Anwendung mit ihrer expliziten Umgebung aus, statt ein fremdes aktuelles Projekt darüberzulegen.

Ziele: `library` erzeugt eine `.vslib`; `application` erzeugt eine `.vsapp` (kompiliert oder Quelle); `distribution` erzeugt eine installierbare `.vspkg` oder `.zip`; `deployment` exportiert eine bereits installierte Umgebung; `bundle` kombiniert eine Anwendung mit optionalen Komponenten; `custom` führt einen explizit registrierten Provider oder einen autorisierten Prozess/ein autorisiertes Skript aus; `group` wählt Abhängigkeiten aus. Abhängigkeitsreferenzen verwenden `{ "target": "library", "output": "main" }`; Mitglieder eines Quellbaums ergänzen `"path": "main.vs"`.

Die Anwendungsvalidierung während eines Builds verwendet das gewählte Build-Ziel samt Plattform und ABI statt der Identität der Build-Maschine. Dadurch lässt sich ein anderes Ziel vorbereiten, sofern dessen deklarierte Komponenten verfügbar sind; die erzeugten nativen Komponenten erfordern dennoch Validierung und Ausführung auf diesem Ziel.

Das eingecheckte Projekt `Resources/Examples/hello` baut eine Bibliothek, kompilierte/Quell-Apps, Verzeichnis- und ZIP-Releases sowie eine Installationsdistribution. Kopieren Sie das Projekt vor der Ausführung an einen beschreibbaren Ort. Benannte Ausgaben liegen unter `dist/<profile>/<target-identity>/<target>/`; die portable Identität lautet `portable`. Release-Verzeichnisse gehören zu ihren Build-Nachweisen. Fremde oder geänderte Dateien werden niemals überschrieben. Halten Sie die zurückgegebenen Artefakt-Leases am Leben, solange native Verbraucher sie nutzen.

Zwischengespeicherte Schritte erfordern unveränderte Konfiguration, eingefrorene Eingaben, vorgelagerte Inhalte, Provider-Identität und Ausgabe-Hashes. Caches benutzerdefinierter Schritte benötigen eine explizite deterministische Deklaration und Toolchain-Identität. Krypto-/vertrauenssensitive Kompilierungen und dynamische Kompilierungsprozessoren werden konservativ erneut ausgeführt. Ein veralteter Plan schlägt fehl; erstellen Sie nach Eingabeänderungen einen neuen Plan. Veröffentlichen Sie jedes Ziel atomar auf demselben Datenträger; ein später fehlschlagendes Ziel rollt bereits abgeschlossene unabhängige Ziele nicht zurück.

Ein Prozessschritt erhält eine ausführbare Datei und ein Argument-Array ohne Shell. Argumente dürfen auf ein benanntes Eingabe-/Ausgabeobjekt verweisen. Ein Skriptschritt verfügt über `build_read_text(input, relative)`, `build_write_text(output, relative, text)` und `build_message(text)`. Importe sind auf das Skriptverzeichnis, deklarierte Eingabeverzeichnisse und explizite Standardbibliotheks-Stammverzeichnisse beschränkt. Standardbibliotheksdienste für Dateisystem, Umgebung, Konsole, Tasks, Adressen und Nichtdeterminismus sind deaktiviert; VM-Limits für Instruktionen, Zeit, Tiefe, Speicher und Numerik gelten weiterhin. Native Provider und native Prozesse sind vertrauenswürdige Host-Fähigkeiten und keine Betriebssystem-Sandbox.

Runtime, Abhängigkeitsumgebung und Launcher sind unabhängig. Quellanwendungen benötigen die Bereitstellungsnutzung `["runtime", "compile"]`; kompilierte Apps benötigen normalerweise `["runtime"]`. `bundle.runtime` verwendet eine geprüfte `veroscript-runtime.json`-Komponente und kopiert nur deren aufgeführte Runtime-Dateien. Ein komplettes SDK wird niemals kopiert. Ein generierter Launcher verwendet eine explizite passende Bootstrap-Vorlage; es erfolgt weder eine `PATH`-Suche noch ein Compiler-Aufruf. Ein Einzeldatei-PE/ELF-Launcher enthält denselben ZIP-Inhalt und materialisiert native Komponenten in einen eigenen, geprüften Cache. Mach-O-/plattformspezifische Wrapper erfordern einen benutzerdefinierten Provider. Zielspezifische native Abhängigkeiten erfordern getrennte Anwendungsausgaben pro Plattform/ABI; portabler Skriptinhalt kann geteilt werden.

Schema: `Resources/Schemas/veroscript-build.schema.json`. Das Laden, Verschlüsseln und Prüfen von Anwendungen ist im Modul Application beschrieben. Der Build-Schutz referenziert Schlüssel über ID/Version; legen Sie keine Geheimnisse in Build-Dateien ab. `--crypto-library <absolute-library> --keyring <absolute-file>` konfigurieren den optionalen nativen Dienst. Keyring-Dateien sind Host-Geheimnisse und dürfen nicht in Releases kopiert werden. Registry-`publish` akzeptiert Installationsdistributionen, keine Anwendungscontainer.

Quellanwendungen werden vor der Veröffentlichung gegen den ausgelieferten Inhalt validiert. Portable Defines, Funktionsmakros und implizite Importe bleiben erhalten. Entwicklungsbezogene Import-/Stdlib-Suchpfade im Quellmodus werden abgelehnt: Verwenden Sie Dateien/Module plus eine explizite Laufzeitumgebung. Materialisieren Sie Editor-Overlays als generierte Quelleingaben. `Resources/Examples/generated` demonstriert einen eingeschränkten Skriptgenerator und typisierte Quellbaumreferenzen. Verzeichnis- und Einzeldatei-Anwendungen nutzen Inhaltssignaturen; native Signierung ist ein separater Schritt.

Das Neuzusammensetzen einer signierten Anwendung erfordert eine explizite Signaturrichtlinie für den neuen Inhalt.

Windows-Runtime-Inventare behalten bereitgestellte MSVC-Redistributables und deren Hinweis bei. Verzeichnis-/ZIP-Bundles mit gebündelter Runtime legen diese Bibliotheken ebenfalls neben dem Launcher ab. Einzeldatei-Launcher folgen weiterhin den nativen Loader-Anforderungen: Ein Build mit dynamischer CRT erfordert das passende VC++ Redistributable auf dem Zielsystem; nutzen Sie einen konsistenten statischen CRT-Quellbuild für die nativen Komponenten, wenn diese Voraussetzung entfallen soll.

Eingebettete Hosts, die `script`-Schritte ausführen, müssen explizit eine VM über `FServices::Compile.ScriptCompileExtensions.VmBackendFactory` oder `VmBackendPath` bereitstellen; diese Optionen schließen sich gegenseitig aus. Eine fehlende Konfiguration meldet `script-vm`. Der Desktop-Build-Befehl verwendet seine Produkt-VM unter Beibehaltung der bestehenden Berechtigungs-, Instruktions-, Frist-, Abbruch- und Speicherkontrollen. Änderungen an VM-Pfad oder -Inhalt machen Generator-Nachweise ungültig; benutzerdefinierte Fabriken benötigen eine stabile `FServices::Identity`, um Caches von Skriptschritten wiederzuverwenden.

<a id="embedding-build-service"></a>

## Einbetten des Build-Dienstes

Verwenden Sie `FBuildRequest::SourceScanExcludedDirectories`, um Verzeichnisnamen beim rekursiven Scannen auszuschließen. `AdditionalSourceExtensions` fügt einzelne Dateiendungen mit optionalem führendem Punkt hinzu. Der Abgleich folgt den Pfadidentitätsregeln des Host-Dateisystems. Explizite Einträge und ihre tatsächlichen Abhängigkeiten durchlaufen weiterhin die Build-Validierung.

Rufen Sie `FBuilder::InspectApplication` auf einem Plan für eine einzelne kompilierte Anwendung mit direktem Quelleinstieg und ohne Signatur- oder Verschlüsselungsrichtlinie auf dem Ziel oder seinen Dateien auf. Prüfen Sie bei Erfolg `Route`. `Declarations` liefert Deklarationsinformationen, ohne gewöhnliche Funktionsrümpfe zu validieren oder Build-Artefakte zu veröffentlichen. `StandardBuild` führt den normalen Build aus und kann dessen Ausgaben veröffentlichen. Behalten Sie bei `Declarations` `PlanIdentity` und `Declarations.InputSnapshot`, sofern verfügbar. `CanReuseApplicationInspection` prüft den passenden Plan sowie aktuelle Eingabe- und Importauflösungen. Quell-Overlays und dynamische Provider, die keine stabilen Eingaben nachweisen können, lassen sich inspizieren, verhindern jedoch die Wiederverwendung.

Um einen Paket-Schreiber bereitzustellen, setzen Sie `FServices::WriteModulePackage`. Schreiben Sie ein Standard-Core-Bibliotheks- oder Anwendungs-Image ausschließlich an den bereitgestellten Staging-Pfad `OutputPath`. Verwenden Sie die übergebenen `Options` und rufen Sie `TrackInput` mit einem absoluten Pfad auf, bevor Sie eine weitere Eingabe lesen. Halten Sie Callback-Zustand in `Owners`. Build prüft das Image und bereitet bereitgestellte Anwendungen vor der Veröffentlichung über die übergebenen Application-Dienste vor. Um die Wiederverwendung von Nachweisen für einen deterministischen Schreiber zu erlauben, aktivieren Sie `bModulePackageWriterDeterministic` und geben Sie `Identity` einen stabilen Wert, der Schreiber- und Provider-Konfiguration abdeckt.

## Gesperrte externe Bereitstellung für Desktop & inkrementelle Ressourcenaktualisierung

- **Gesperrte externe Bereitstellung (`bundle.environment`)**: Desktop-Builds unterstützen `"environment": {"mode": "external", "provision": "locked"}` auf einem konkreten nicht-portablen Ziel (zum Beispiel `"platform": "host"`). Das Projektstammverzeichnis muss `veroscript-project.json` und `veroscript.lock` enthalten, und alle mitgelieferten Abhängigkeitsarchive für Offline-Installationen werden während des Builds per Digest verifiziert:

```json
{
	"format": "veroscript-build",
	"formatVersion": "0.1.1",
	"platform": "host",
	"defaultTargets": ["ext_locked"],
	"targets": {
		"app": { "kind": "application", "entry": "main.vs", "packageName": "demo.locked.app", "output": "app.vsapp" },
		"ext_locked": {
			"kind": "bundle",
			"application": { "target": "app", "output": "main" },
			"runtime": { "mode": "external" },
			"environment": { "mode": "external", "provision": "locked" },
			"layout": "vsapp",
			"output": "ext-locked.vsapp"
		}
	}
}
```

- **Inkrementelle Archiv-Ressourcenaktualisierung (`BUILD-01`)**: Reine Archiv-Ressourceneinträge unter `files` aktualisieren `.vsapp`-Archive ohne Neukompilierung von `program/entry.bin` nur dann, wenn der vollständige dreiphasige Kompilierungseingabe-Nachweis (`CompileInputProofVersion = 3`, Build-Quittung `cacheRevision = 7`) unverändert ist und kein Kompilierungsprozessor mit `Cacheable = false` aktiv war. Doppelt genutzte Dateien, ungeprüfte Lesezugriffe oder nicht zwischenspeicherbare Prozessoren fallen automatisch auf einen vollständigen Neubau zurück.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
