# Wartung des Paketmanagers

Der Client ist für Beschaffung, ZIP-Verarbeitung, Auflösung, Quittungen, Transaktionen, Veröffentlichung und Umgebungszusammensetzung zuständig. Der Core besitzt die aufgelösten Modul-, Ressourcen- und Native-Verträge und bleibt unabhängig von HTTP, Archiven und dem Solver. Server sind für Konten, Autorisierung, unveränderliche Artefaktspeicherung, Richtlinien und Indexierung zuständig.

## Build und Zuständigkeiten

Auf Desktop-Systemen ist `VEROSCRIPT_BUILD_PACKAGE_MANAGER=ON` standardmäßig aktiv; eingebettete, mobile, Wasm- und reine Python-Builds deaktivieren diese Option standardmäßig. Halten Sie die gepinnten statischen Abhängigkeiten curl, miniz, nlohmann/json und PicoSHA2 samt Lizenzen lokal. `VEROSCRIPT_PACKAGE_MANAGER_USE_SYSTEM_CURL` oder ein vorhandenes CURL-Target erfordert CURL 7.85+ sowie passende Deployment-Abhängigkeiten. Der mitgelieferte curl-Quellcode ist per SHA-256 gepinnt.

Die Installationskomponente `VeroScriptPackageManager` exportiert Header, Bibliotheken, Schemas, Abhängigkeitsidentitäten und rechtliche Hinweise. Beispiele und README werden nicht installiert; die lokalisierte Dokumentation wird über `Resources` veröffentlicht. Bei Verwendung von gebündeltem curl muss auch dessen Build-Komponente installiert werden; das Core-SDK-Packaging führt beide Schritte aus. Das offizielle Packaging finalisiert anschließend die Abhängigkeit von der veröffentlichten Core-SDK-Version sowie die SHA-256-Prüfsumme der tatsächlich bereitgestellten Core-Bibliothek, einschließlich nach dem Stripping; das alleinige Prüfen der nativen Produktversion oder eines früheren Build-Hashes reicht nicht aus. Der externe Core-SDK-Konsument erzeugt zudem den HTTP-Transport, damit die ZIP-/HTTP-Linkabhängigkeiten des Paketmanagers geprüft werden. Bewahren Sie die englischen Diagnosemeldungen der Quell-API und den strukturierten Code-Vertrag unabhängig von Paket-Anzeige-Snapshots.

<a id="native-module-compatibility"></a>

## Kompatibilität nativer Module

Ein dynamisches natives Paket kann `target.abis["native-extension-compat"]` und `requires.core` deklarieren. Das Feld `coreBuild` des Eintrags hält den Core-Build fest, mit dem die Binärdatei erzeugt wurde. Der Loader prüft die tatsächliche Host-ABI und den verifizierten Paketeintrag. Ein deklariertes `target.coreBuild` pinnt den Host-Build. Direkte Bibliotheksaufrufe und statische Registrierungen erfordern den passenden Core-Build.

Deklarieren Sie die unterstützten Versionen jeder Abhängigkeit in `dependencies.<name>.version`. Für ein Ziel, das eine bestimmte native Abhängigkeit benötigt, wird die Archiv-SHA-256-Prüfsumme der direkten Abhängigkeit in `extensions["veroscript.native-dependencies"]` festgehalten. Installation, Umgebungszusammensetzung und Deployment validieren die ausgewählte Archividentität.

Nach einem Core-Upgrade auf derselben Plattform validiert `install` den Graphen erneut und committet eine aktualisierte Lock-Datei. Kompatible Archive behalten ihre Versionen und Digests. `--locked` erfordert das in der ursprünglichen Lock-Datei aufgezeichnete Ziel.

## Transaktionen und Lebensdauer

Bereiten Sie Quell-Snapshots und generierte Daten zunächst im Staging vor, veröffentlichen Sie anschließend unveränderliche Inhalte und committen Sie Anforderungen, Lock-Datei, Zustand und Eigentumsverhältnisse über wiederherstellbare Journale. Das Precommit validiert alle Planungseingaben und die Speicheridentität erneut; externe Änderungen bleiben erhalten und veraltete Pläne werden abgelehnt. Wiederherstellung und Rollback dürfen kein bereits abgebrochenes Token erben. Ein Leser muss eine unvollständige Transaktion ablehnen.

Jede Generation hält ein prozessübergreifendes Datei-Lease. `clean` prüft Quittungen, alle Zielkonfigurationen, Eigentumsverhältnisse, Inhalte und aktive Leases; geänderte oder fremde Dateien bleiben erhalten. Die Wiederherstellung darf veröffentlichte verwaiste Generationen nur bei vollständigen eigenen Quittungen und Lease-Metadaten einsammeln. Hosts verwalten verwaistes Staging separat. Callbacks bieten synchronen geliehenen Zugriff; vermeiden Sie Reentrancy in dieselbe Umgebung. Native Implementierungen behalten Snapshot-/Modul-Leases bis zu ihren abschließenden Destruktoren.

Das Transaktions-Replay validiert das gesamte Journal (eindeutige zulässige Ziele, String-/Null-Daten und Budgets pro Datensatz) sowie die aktuellen Dateibytes vor jedem Schreibvorgang. Jede Datei muss ihrem `old`- oder `new`-Wert aus dem Journal entsprechen; abweichender Inhalt liefert `recovery-conflict` und behält Journal sowie externe Änderung bei. Beim Replay wird vor jedem Schreibvorgang erneut geprüft, und bereits wiederhergestellte Werte werden übersprungen. Kann ein Rollback nicht fortgesetzt werden, bewahrt `recovery-required` die ausstehende Transaktion. Sichern Sie externe Änderungen, stellen Sie einen passenden aufgezeichneten Wert wieder her, schließen Sie die Wiederherstellung ab und wenden Sie die Änderungen anschließend erneut an. `JournalRecoveryTests` deckt partielle Commits, Rollbacks, fehlende Dateien, fehlerhafte Protokolle, doppelte Pfade und Änderungen während der Anwendung ab.

## Hook-Kompilierung

`PackageInstallProcessing.cpp` nutzt die öffentlichen Kompilierungs-, Analysekontroll- und VM-Dienste des Core. `FLimits.HookConstantEvaluationLimits` wird bei jeder Preflight- und Ausführungskompilierung an `FCompileOptions.ConstantEvaluationLimits` übergeben; dies ist eine Host-Richtlinie und kein Feld im Paket-JSON oder in der Lock-Datei. Arbeits-, Aufruftiefen-, Ausdruckstiefen- und Speicherlimits müssen positiv sein; ein Cache-Limit von null wird unterstützt. Halten Sie die Kompilierung innerhalb der Frist und Abbruchsteuerung der Paketoperation und bewahren Sie dabei den Analysebeobachter und die Abbruchdiagnose des Aufrufers. Laufzeit-Instruktions-, Zeit-, Speicher- und Numerikrichtlinien bleiben davon unabhängig. `ConstantHookTests` deckt Quell- und Binärbibliotheksimporte, generische verworfene Zweige, exakte `uint64`-Konstanten, Limits, einmaligen Abbruch, ungecachte Wiederholungsversuche und transaktionale Deinstallation ab.

## Verifikation

Erstellen Sie `VeroScriptPackageManagerTests` und führen Sie `VeroScriptPackageManagerCliTests` sowie `VeroScriptPackageManagerSdkTests` aus. Decken Sie unveränderliche Quellen, Offline-Caches, Zielauflösung, optionale Nutzung, Archive und Namen, bereichsgebundene Zugangsdaten, Sprach-/Formatvalidierung, typisierte/geheime Eingaben, Hook-Budgets, unterbrochene Transaktionen, gleichzeitige Änderungen, Bereinigungs-Leases, native Analyse-, statische und dynamische Registrierung, explizites JIT und bereitgestellte Closures ab. Führen Sie den installierten SDK-Konsumenten als Negativfall gegen einen nicht passenden Core aus; die Plattform-/Geräteabnahme bleibt separat.

```sh
cmake -S . -B build/package-manager -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_PACKAGE_MANAGER=ON
cmake --build build/package-manager --config Release --target VeroScriptPackageManagerTests VeroScriptCli
ctest --test-dir build/package-manager -C Release --output-on-failure -R VeroScriptPackageManager
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

[Registry-Protokoll](registry-protocol.md) · [Benutzer](../../User/de-DE/index.md) · [Schemas](../../../Schemas) · [Beispiele](../../../Examples)

## Abhängigkeitslistendateien

`PackageRequirements.cpp` expandiert positionelle Installationsargumente und `FRequest.RequirementFiles` vor jeder Umgebungsänderung. Bewahren Sie UTF-8-Validierung, Include-Zykluserkennung, Quell-/Startzeilendiagnosen sowie die Budgets `MaxManifestBytes`, `MaxMetadataBytes`, `MaxFiles`, `MaxDependencyDepth` und `MaxEdges`. Führen Sie wiederholte Einschränkungen nur bei kompatiblen Quellen und Einstellungen zusammen. Behalten Sie Eingabe-Hashes bei und prüfen Sie sie vor dem Commit erneut; eine gleichzeitige Änderung liefert `requirements-changed`. Dateiinhalte können keine Hooks aktivieren und keine Registry-Richtlinien ändern. Decken Sie kurze/lange CLI-Optionen, C++-Anfragen, verschachtelte und in Anführungszeichen gesetzte lokale Pfade, eingeschränkte Registry-Auflösung sowie gesperrte/Offline-Wiederholung ab. Protokollfelder und Diagnosecodewerte bleiben stabil; Dateieinträge sind Benutzereingaben und keine Lokalisierungskataloge.

## Abhängigkeitslistendienst

`FRequest.RequirementFiles` stellt denselben reinen Installationsdienst bereit wie CLI `-r` / `--requirement`. Relative Pfade auf oberster Ebene erfordern `Environment.WorkingDirectory`; verschachtelte Pfade beziehen sich auf die enthaltende Datei. `Private/PackageRequirements.cpp` parst Eingaben vor Verwaltungsschreibvorgängen und begrenzt UTF-8-Lesevorgänge, Includes, Einträge und aggregierte Metadaten über `FLimits` / `FWork`. Quell-Hashes werden vor dem Installations-Commit geprüft; unveränderte Listen müssen nicht mit einem gesperrten Projekt ausgeliefert werden, da kanonische Abhängigkeiten und Quellen in `veroscript-project.json` / `veroscript.lock` gespeichert sind. Eine erneute explizite Verwendung von `-r` erfordert, dass die ausgewählten Listen und lokalen Archivquellen weiterhin verfügbar sind. Es ist keine Änderung am Core, an Registry-Endpunkten oder an der Formatversion erforderlich. Nehmen Sie die [Abhängigkeitslistenfälle](../../User/de-DE/index.md) in die Bibliotheks-, CLI- und SDK-Abnahme auf.

## Umgebungs- und Ausgabeintegrität

Die schreibgeschützte Auswahl lehnt eine unterbrochene Erstinstallation selbst dann ab, wenn noch kein Projekt-/Zustandsdatensatz existiert. Ein verbliebenes `committed`-Journal ist erst lesbar, nachdem seine Identität, seine Ziele und jede aktuelle Datei gegen `new` validiert wurden; Leser entfernen es niemals. Budgetieren Sie die längste Journalphase vor dem ersten Schreibvorgang.

Online-Aktualisierungen behandeln Artefakt-`signatures` als unveränderliche Lock-Metadaten. `pack` und `deploy` veröffentlichen im Staging vorbereitete Ausgaben atomar, ohne ein vorhandenes Ziel zu ersetzen. Dateien dürfen auf einen sicheren Hardlink-Fallback zurückgreifen; Verzeichnisse erfordern native Unterstützung für Umbenennung ohne Ersetzen. Nicht unterstützte Operationen schlagen ohne Überschreibungs-Fallback fehl.

Die Zusammensetzung nutzt die verifizierten Abhängigkeitskanten des Snapshots, einschließlich Deployment-Graphen mit ausgelassenen reinen Compile-Abhängigkeiten. Verarbeitete Pakete erfordern eine übereinstimmende Konfiguration und den vollständigen ausgewählten Abhängigkeitskontext. Native Loader ohne Installationsverarbeitung erfordern übereinstimmende unveränderliche Identitäten nur für die externen Bibliotheksanbieter, die sie tatsächlich referenzieren. Andernfalls wird `combine-processing` zurückgegeben, und der gewünschte Graph muss gemeinsam installiert werden. Unabhängige Skriptabhängigkeiten machen einen Loader nicht ungültig.

Deployments bewahren die Konfiguration jedes Pakets sowohl im Paketwert als auch im Projekt-Snapshot, auch bei der Wiederverwendung als Overlay. Deployment-Ausgabeverzeichnisse akzeptieren einen abschließenden Pfadtrenner. `list` und `show` lehnen eine unterbrochene Erstinstallation selbst vor der Zustandserstellung ab. Vor dem Commit muss jeder geschriebene und beibehaltene Verwaltungsdatensatz ohne weitere Host-Callbacks und unter Beibehaltung der ursprünglichen Frist verifiziert werden. Rollback bewahrt externe Änderungen; Konflikte mit geschriebenen Datensätzen behalten das Wiederherstellungsjournal bei.

## Anwendungs- und Build-Integration

`VeroScriptPackageRuntime` exportiert das Laden eingefrorener Umgebungen, Ressourcen-/Native-Registrierung sowie den Deployment-Verbrauch ohne curl, Auflösung, Installation, Hooks oder Veröffentlichung. Der vollständige Manager linkt diese Bibliothek. Der optionale Artefakt-Decoder des Core kann über `FClientOptions.ArtifactDecoder` für Archivvertrauen und über `FCoreEnvironmentOptions.ArtifactDecoder` für geschützte Bibliotheksimporte bereitgestellt werden. Native Schlüssel und Callbacks werden niemals in Lock-Dateien serialisiert. Die Verwendung signierter Archive ohne passenden Vertrauensdienst schlägt fehl. Eine konfigurierte Richtlinie für erforderliche Signaturen lehnt zudem unsignierte Eingaben ab. Cache-Treffer unterliegen derselben Verifikation vor dem Entpacken.

Deployment exportiert standardmäßig die Laufzeitnutzung; Quellanwendungen behalten explizit Laufzeit- und Compile-Nutzung bei. Deployment-Veröffentlichung und Konsumenten kooperieren über `AcquireDeploymentDirectoryLease`; Veröffentlicher müssen für einen Austausch ein exklusives Lease halten, Konsumenten halten geteilte Leases. Native Bindings und Ressourcen behalten ihre unveränderlichen Umgebungseigentümer. `Build::FServices` stellt sowohl `Deploy`- als auch `LeaseDeployment`-Callbacks bereit und ruft niemals `install` als Fallback auf.

### Änderungen am Registry-Backend für signierte Distributionen

Bestehende Endpunkte bleiben unverändert: Suche, Paket-/Versionsdetails, Artefakt-Download, Upload-Allokation/PUT und Append-Veröffentlichung. Fügen Sie das optionale Artefaktfeld `signatures` als gemeinsames nicht-leeres Array mit höchstens 16 Datensätzen hinzu. Jeder Datensatz bindet die Art `distribution`, die endgültige Archiv-SHA-256-Prüfsumme, die kanonische dezimale Bytelänge, den Algorithmus sowie die ID/Version des öffentlichen Schlüssels. Dasselbe Array wird bei Upload-Allokation und Veröffentlichung gesendet, in Versions-Artefaktdatensätzen zurückgegeben, in Wiederherstellungs-/Lock-Datensätzen persistiert und über Mirrors hinweg beibehalten. Es werden keine privaten Schlüssel gesendet. Ausgelassene Signaturen unterscheiden sich von einem ungültigen `null`- oder leeren Array.

Der Server muss Archivlänge und Digest selbst berechnen, die Datensatzstruktur und Subjektbindung validieren, Datensätze exakt bewahren und Digest, Länge, Manifest, Ziel, Anforderungen und Signaturen eines bestehenden Artefakts unveränderlich halten. Ein Append für dieselbe Version erfordert weiterhin identische Paketmetadaten und disjunkte Ziele, lehnt Überschneidungen atomar ab und nutzt den bestehenden Idempotenzschlüssel. Die Wiederherstellungsbestätigung umfasst Signaturen; deren Entfernen oder Ersetzen gilt nicht als erfolgreicher Commit. Authentifizierung und Veröffentlicher-Autorisierung bleiben unabhängig vom clientseitigen Signaturvertrauen. Nicht unterstützte Backends müssen das optionale Feld klar ablehnen, statt es stillschweigend zu verwerfen. Installations-Distributionscontainer bleiben Standard-ZIP; Anwendungscontainer werden von der Registry nicht implizit akzeptiert.

CLI: `veroscript install name --application-options /absolute/trust-options.json` konfiguriert den optionalen nativen Dienst. Die Host-Optionen verwenden das Application-Schema und absolute Pfade; `requireSignature` ist eine Konsumentenrichtlinie. Lokale Archive verwenden `<archive>.sig.json`. Direkte URL-Installationen raten keine zweite Download-URL für Signaturen; verwenden Sie Registry-Artefaktmetadaten oder laden Sie das Archiv und sein explizit angegebenes Sidecar lokal herunter. Installations-Hooks bleiben separat autorisiert.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md) · [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
