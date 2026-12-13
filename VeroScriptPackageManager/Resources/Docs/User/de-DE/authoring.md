# Distributionen erstellen

`pack` liest `veroscript-package.json`, sofern vorhanden. Andernfalls liest es `veroscript-project.json` und bezieht die Distributionsmetadaten aus `packageManager.distribution` (ein Objekt oder ein projektrelativer JSON-Dateiname). Das Verpacken eines Projekts erzeugt eine separate `veroscript-package.json` im Archiv und schließt die Quell-Projektkonfiguration aus. Dateifilter müssen das generierte Paketmanifest und jeden deklarierten Eintrag einschließen.

## Manifest und Abhängigkeiten

Bewahren Sie `veroscript-package.json` im ZIP-Stammverzeichnis auf. Namen bestehen aus 2–64 Kleinbuchstaben/Ziffern mit einfachen Bindestrichen und schließen reservierte Gerätenamen aus. Versionen verwenden `major.minor.patch` mit optionaler Vorabversion und ohne Build-Metadaten. Anforderungen akzeptieren exakte Versionen oder durch Leerraum getrennte Vergleichsschnittmengen. Die Laufzeit validiert zusätzlich Pfade, Ziele, Identitäten und vollständige Abhängigkeitsgraphen; eine reine Schemavalidierung reicht nicht aus.

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

Abhängigkeiten deklarieren Laufzeit-, Compile- oder Entwicklungsnutzung. `--development` wählt Entwicklungsabhängigkeiten aus; optionale Abhängigkeiten erfordern `packages.<name>.enabled=true`. Vorabversionen erfordern eine explizite Vorabversionsanforderung oder `--prerelease`. Ein kanonischer Paketname hat in einer Umgebung genau eine Version und Quelle. Nur zutreffende Laufzeit-Wurzeldeklarationen gelangen ins Deployment; eine transitive Installation gewährt keine Berechtigung für eine unabhängige direkte Abhängigkeit.

## Ressourcen, Eingaben und Anzeigetexte

Stellen Sie öffentliche Importe über `entries.modules` und benannte Ressourcengruppen über `resources` bereit. Paketpfade sind portable relative Pfade ohne Pfadtraversal, Links oder Gerätealiase. Fehlende optionale Ressourcen unterscheiden sich von fehlenden oder geänderten quittungseigenen Dateien; Integritätsfehler dürfen nicht als gewöhnliche Abwesenheit behandelt werden.

Ein Lokalisierungsstamm enthält normalisierte BCP-47-Verzeichnisse und eine `en-US`-JSON-Basis. Übersetzungen dürfen Basisschlüssel auslassen, aber keine neuen hinzufügen, Schlüssel nicht über Dateien hinweg duplizieren und `formatId` nicht ändern. Einfache Zeichenketten sind wörtlich einschließlich geschweifter Klammern; formatierte Nachrichten verwenden explizit `pattern` und `formatId=vero.named`. Standard-Anzeigeschlüssel umfassen `package.displayName`, `package.description`, `install.before`/`install.after` sowie `inputs.<name>.description`. Benannte Standardnachrichten erhalten `package.name` und `package.version`. Diese Kataloge ändern keine Skript- oder Compiler-Diagnosen.

```json
{
	"package.displayName": "Demo Math",
	"install.after": {
		"pattern": "{package.name} {package.version}",
		"formatId": "vero.named"
	}
}
```

Eingaben behalten die Typen String, Boolean, Integer oder Enum bei. Verwenden Sie `--input=name=<JSON>` für gewöhnliche Eingaben und `--secret-env=name=ENV_NAME` für sensible Zeichenketten. Geheimnisse gelten nur für die jeweilige Operation und können nicht durch deklarative Vorlagen ersetzt werden. Versionsqualifizierte Schlüssel `<package>@<version>.<input>` haben Vorrang vor `<package>.<input>` und einem einfachen Namen. Die CLI arbeitet standardmäßig nicht-interaktiv.

## Installationsverarbeitung und Limits

Deklarative Kopier- und Vorlagenaktionen schreiben ausschließlich in den neuen generierten Bereich. Skript-Hooks erfordern `--allow-hooks` und eine exportierte, nicht-generische Funktion `void entry(std::package::install_context)`. Sie verwenden zulässige Ressourcen und generierte Schreibvorgänge; Datei-, Umgebungs-, Konsolen-, Task-, Adress- und Zeitdienste sowie native Paketregistrierung stehen nicht zur Verfügung. Abbruch und VM-Budgets wirken kooperativ und stellen keine Betriebssystem-Sandbox dar.

Standardwerte: 1.000.000 Hook-Instruktionen, 2.000 ms Hook-Zeit, 16 MiB pro Ressourcentext-Dienstoperation, 64 MiB Hook-Pufferkontingent und 65.536 Anzeige-Bytes. Diese begrenzen nicht den gesamten Heap. Hooks erhalten typisierte Eingaben und einen unabhängigen Anzeige-Snapshot. Eigene vertrauenswürdige Prozessoren sind Host-Dienste mit expliziten Versionen und Implementierungsidentitäten. Konfigurationsabhängige generierte Ausgaben erfordern nach Konfigurationsänderungen eine Neuinstallation. `uninstall --skip-hooks` ist eine explizite Wiederherstellungsoption, die eine Warnung meldet.

Die Hook-Kompilierung verwendet die regulären `constexpr`-, `if constexpr`-, Generics- und Quell-/`.vslib`-Importpfade des Core. Jede Kompilierung teilt sich ein Budget für die Konstantenauswertung: standardmäßig 1.000.000 Arbeitseinheiten, 64 Aufrufebenen, 256 Ausdrucksebenen, 16 MiB Auswertungsspeicher und 8 MiB Cache. Hosts konfigurieren `FLimits.HookConstantEvaluationLimits`; nur `MaxCacheBytes` darf null sein, um das Caching zu deaktivieren. Preflight- und Ausführungskompilierung, einschließlich Deinstallations-Hooks, verwenden dieselbe Richtlinie. Die Kompilierung beachtet die Gesamtfrist und Abbruchsteuerung der Paketoperation; das VM-Timeout von 2.000 ms gilt separat für die Ausführung. Numerik- und Pufferlimits bleiben Laufzeitrichtlinien.

## Registries und Veröffentlichung

Die CLI verwendet standardmäßig `https://veroscript.org/api`, wenn weder die Projektkonfiguration noch die Lock-Datei die offizielle Quelle definieren. `--registry-api` ersetzt diesen Fallback; `packageManager.registries.official` konfiguriert eine Projektquelle. Einbettende Hosts konfigurieren `FClientOptions.OfficialApi` oder eine Projektquelle weiterhin explizit. HTTPS verifiziert Zertifikate; `--allow-http` ist ausschließlich eine explizite Entwicklungsoption. `--credential-env` liest den Wert des `Authorization`-Headers, zum Beispiel `Bearer YOUR_TOKEN`, ohne den Feldnamen `Authorization:`. Ohne `--credential-scope` sind Zugangsdaten auf `--registry-api` oder die eingebaute offizielle API beschränkt; nur URLs innerhalb dieses Origin-/Pfadbereichs erhalten Zugangsdaten. Setzen Sie `--credential-scope` explizit für eine Projekt-API oder einen Mirror außerhalb dieses Bereichs. Speichern Sie Zugangsdaten niemals in Lock-Dateien oder Quellmanifesten.

Ein konfigurierter Mirror benötigt `trustedMirror=true`; `--mirror` autorisiert nur die offizielle Quelle für diesen Aufruf. `allowOriginFallback` ist standardmäßig `false`. Weiterleitungen entfernen sensible Header über Origin-/Geltungsbereichsgrenzen hinweg und stufen HTTPS niemals herab.

## Zusätzliche Plattformen veröffentlichen

Verwenden Sie `publish`, um eine Version zu erstellen oder derselben Version weitere Plattform-Artefakte hinzuzufügen. Alle angegebenen Archive müssen denselben Paketnamen, dieselbe Version sowie dieselben Abhängigkeiten und Konflikte aufweisen. Ihre Manifest-Ziele müssen zueinander und zu bereits veröffentlichten Artefakten disjunkt sein. Unterschiedliche Betriebssystem- oder Architekturbedingungen können Plattformen unterscheiden; unterschiedliche Mindestversionen oder Fähigkeiten allein reichen nicht aus. Ein portables Artefakt überschneidet sich mit jedem Ziel.

Bestehende Artefakt-IDs, Bytes und Metadaten bleiben unveränderlich. Ein identisches Artefakt wird ohne erneuten Upload wiederverwendet; geänderte Bytes für ein bestehendes Ziel erfordern eine neue Paketversion. Das bloße Ändern des Archivdateinamens erzeugt kein anderes Ziel. Behalten Sie nach einem unklaren Netzwerkergebnis die ursprünglichen Archive und den Veröffentlichungs-Cache bei und wiederholen Sie den Vorgang mit denselben Dateien. Der Client prüft die Registry, bevor er Erfolg bestätigt.

Geben Sie jedes Archiv pro Befehl nur einmal an; zwei Eingaben mit identischen Archivbytes werden auch bei unterschiedlichen Dateinamen abgelehnt.

```text
veroscript install example-math@0.1.1
veroscript publish ./library.vspkg
veroscript publish ./gui-0.1.1-windows-x64.vspkg ./gui-0.1.1-linux-x64.vspkg
veroscript publish ./gui-0.1.1-macos-arm64.vspkg
veroscript install example-math@0.1.1 --registry-api=https://your-host/api/v1
```

[Paketschema](../../../Schemas/veroscript-package.schema.json) · [Lokalisierungsschema](../../../Schemas/veroscript-package-localization.schema.json) · [Beispielmanifest](../../../Examples/Local/library/veroscript-package.json)

<a id="native-package-targets"></a>

## Native Einträge und CLI-Pakete

Ein nativer `compiler`-Eintrag kann `sourceExtensions` und `analysisImports` deklarieren. Das Setzen von `analysisSafe` auf `true` erfordert dynamische Bindung und deklarierte Quellendungen. Ein `cli`-Eintrag kann in `commandLine.compileOnly` Befehle auflisten, die kompilieren, ohne das Eingabeprogramm auszuführen. Jeder Name in dieser Liste muss auch in `commandLine.commands` vorkommen.

Native Einträge erfordern `id`, `path`, `linkage` und `roles` in `entries.native`. Das Feld `componentVersion` prüft die native Deskriptorversion; die Analyse von `bindings`-/`compiler`-Einträgen erfordert sowohl dieses Feld als auch `catalog`. Unterstützte Rollenzeichenketten sind `bindings`, `compiler`, `provider` und `cli`; die Rollenmenge im Manifest muss mit dem abgefragten Bibliotheksdeskriptor übereinstimmen.

Deklarieren Sie Betriebssystem, Architektur und Umgebung in `target.os`, `target.arch` und `target.environment`. Verwenden Sie `veroscript env --json`, um die Zielinformationen der vorgesehenen Runtime zu prüfen. Wählen Sie eines der beiden Native-Extension-ABI-Felder:

- Für ein exakt build-gebundenes Paket setzen Sie `target.abis["native-extension"]` und `target.coreBuild` passend zum Host-Build.
- Für ein kompatibles dynamisches Paket setzen Sie `target.abis["native-extension-compat"]` und eine konkrete Core-Versionsanforderung in `requires.core`. Jeder native Eintrag muss `linkage: "dynamic"` verwenden und `componentVersion` sowie `coreBuild` enthalten. Dieses eintragsspezifische `coreBuild` identifiziert den Core-Build, der die Bibliothek erzeugt hat. Um zusätzlich den konsumierenden Host auf einen exakten Build zu pinnen, setzen Sie `target.coreBuild`.

Ein `cli`-Eintrag registriert Befehle und Optionen beim CLI-Host-Dienst. Sobald das Paket in der ausgewählten Umgebung installiert und aktiviert ist, stehen die Befehle unter ihren registrierten Namen bereit; ein Bibliotheksselektor ist nicht erforderlich. Das Deaktivieren des Pakets entfernt diese Befehle aus der Erkennung. Reine CLI-Einträge werden in der Analyse und auf Hosts ohne CLI-Dienst übersprungen. Kombinierte `bindings`-/`compiler`-Rollen erfordern weiterhin den regulären Analysekatalog und die Komponenten-Version. Die Paketinstallation validiert die üblichen unveränderlichen Artefakt- und Loader-Metadaten.

[Befehlsverwendung](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md)

Offizielle installierbare VeroScript-Pakete verwenden das Präfix `vs-`, zum Beispiel `vs-asmjit`; seine JIT-Backend-ID bleibt `asmjit`. Die offizielle Registry reserviert dieses Präfix für autorisierte offizielle Veröffentlicher. Lokale Pakete oder Pakete aus privaten Quellen mit demselben Präfix sind nicht automatisch offiziell; Herkunfts- und Artefaktverifikation gelten weiterhin.

Native Eintrags-IDs verwenden ASCII-Kleinbuchstaben und Ziffern, getrennt durch einzelne Bindestriche, ohne führenden oder abschließenden Bindestrich. Das Schema akzeptiert 2–64 Zeichen; ein nativer Deskriptor speichert 64 Bytes einschließlich seines NUL-Terminators, verwenden Sie daher höchstens 63 Zeichen für ein tatsächliches natives Modul. Die deklarierte ID muss dem Deskriptor und jeder erwarteten ID entsprechen. `entries.backends[].module` verweist auf eine deklarierte native Provider-ID, nicht auf eine Host-Service-ID.

Jeder Eintrag mit der Rolle `cli` deklariert seine Befehle oder Optionen in `entries.native[].commandLine`. Verwenden Sie `commands` für registrierte Befehlsnamen und `options` für reine lange Optionsnamen, die auf einen Wahrheitswert abgebildet werden. Verwenden Sie `true` für eine Option mit einem Wert und `false` für ein Flag. Um keine CLI-Eingaben anzukündigen, deklarieren Sie `"commands": []` oder `"options": {}`. Die Basishilfe liest das Manifest. Ein angeforderter Befehl oder eine angeforderte Option aktiviert den deklarierenden Eintrag. Ein bloßer Befehlsname hat Vorrang vor einer gleichnamigen Datei. Verwenden Sie `./name` oder `-- name`, um die Datei explizit auszuwählen.

Ein nativer Eintrag, der `cli` mit `bindings` oder einer anderen erforderlichen Rolle kombiniert, kann während `Create` über `Packages::IDeferredCommandLineExtensionService` aus `VeroScriptPackageCommandLine.h` einen verzögerten Registrar veröffentlichen. Fordern Sie `veroscript.cli.deferred` in Version `0.3.1` an und übergeben Sie eine Funktion sowie einen Zustand im Besitz der nativen Instanz. Der Paket-Host ruft die Funktion einmal auf, wenn er die angekündigte CLI-Rolle auswählt, selbst wenn die Bindings bereits aktiv sind. Belassen Sie CLI-spezifische Dienstsuche und Deskriptorregistrierung in dieser Funktion. Eine explizit geladene Erweiterung kann auf den bestehenden Dienst `veroscript.cli` zurückfallen, wenn der verzögerte Dienst nicht vorhanden ist.

### Offizielle Backend- und GUI-Distributionen

JIT- und skriptfähige Foundation-Releases stellen installierbare `.vspkg`-Dateien neben den bestehenden portablen ZIP-/tar-Archiven mit einem Produktverzeichnis bereit. Nur ein Archiv mit einer `veroscript-package.json` im Stammverzeichnis ist installierbar. Die Installation zielt standardmäßig auf das aktuelle Projekt; `--path` akzeptiert einen relativen oder absoluten Projektpfad und `--root` wählt eine Runtime-/SDK-Umgebung aus.

```text
veroscript install ./vs-asmjit-0.7.1-win-x64.vspkg --path ./MyProject
veroscript --path ./MyProject --jit-backend asmjit --backend jit ./MyProject/main.vs
```

Der GUI-Adapter nutzt den bestehenden Host-Dienst `veroscript.gui.tools`. Verwenden Sie eine passende GUI-fähige CLI/Runtime oder einen einbettenden Host, der explizit mit `GuiScript` zusammengesetzt wurde. Die Installation bettet keine GUI in den reinen Core ein. SDL3, RmlUi, Stb und FontBackend bleiben unabhängig installierte und ausgewählte Provider. Offline-Abhängigkeiten erfordern explizite Archivquellen in den Projektabhängigkeiten oder Befehlseingaben.

## Backend-Einträge und reservierte Auswahlen

`entries.backends[]` erfordert `service` und `id` gemäß der Paket-ID-Grammatik (2–64 ASCII-Kleinbuchstaben/Ziffern mit einzelnen Bindestrichen als Trennzeichen). `auto` und `none` sind reservierte Auswahlwerte und dürfen nicht als Backend-IDs verwendet werden. Wählen Sie genau eine Form: `module` verweist auf einen deklarierten nativen Eintrag mit der Rolle `provider` und schließt `path` und `contract` aus; oder `path` zusammen mit `contract` deklariert eine dedizierte VM-/JIT-Bibliothek, schließt `module` aus und erfordert, dass sowohl `service` als auch `contract` entweder `vm` oder beide `jit` sind. Native Ziel- und ABI-Validierung gelten weiterhin. In den Projekt-`services` erbt das Weglassen von `backend` die automatische Auswahl; ein explizit leerer Wert oder `none` deaktiviert, und `auto` fordert automatische Kandidaten an.

Anwendungs-Hosts erkennen `--<service>-backend` vor den Skriptargumenten. Pakete können in `entries.backendOptions` Langnamen-Aliase hinzufügen, indem sie jeden reinen Namen auf seine Service-ID abbilden, z. B. `{"display-engine":"graphics"}`. Runtime und Launcher lesen Aliase aus der gebündelten Anwendungsumgebung, der explizit mit `--path` gewählten Umgebung oder der Standardumgebung, die aus der externen Anwendung ermittelt wird. Der Alias und `--path` können innerhalb der Host-Argumente in beliebiger Reihenfolge stehen. Wenn eine Anwendung explizite Vertrauensoptionen erfordert, geben Sie diese vor Aliasen an, die von ihren Metadaten abhängen. Stellen Sie Skriptargumente hinter `--`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/de-DE/index.md) · [en-US](../en-US/authoring.md) · [de-DE](authoring.md) · [es-ES](../es-ES/authoring.md) · [fr-FR](../fr-FR/authoring.md) · [it-IT](../it-IT/authoring.md) · [ja-JP](../ja-JP/authoring.md) · [ko-KR](../ko-KR/authoring.md) · [pt-BR](../pt-BR/authoring.md) · [ru-RU](../ru-RU/authoring.md) · [zh-CN](../zh-CN/authoring.md) · [zh-TW](../zh-TW/authoring.md)
