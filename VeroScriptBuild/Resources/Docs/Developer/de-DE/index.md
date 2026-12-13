# Wartung des Build-Dienstes

## Planung und Ausführung

`FBuilder::Plan` friert den Graphen, Quell-/Artefaktidentitäten, Provider und die Launcher-Vorlage ein, ohne Prozessoren, Fabriken oder Unterprozesse auszuführen. Grenzpfade in `FBuildRequest` sind absolut; Konfigurationspfade werden gegen das gewählte Projektstammverzeichnis aufgelöst, ohne das Prozessverzeichnis zu ändern. `FServices` hält Host-Kataloge, Callbacks sowie die explizite Toolchain-/Umgebungsidentität fest. `Plan` eines Providers muss frei von Ausführungs-Seiteneffekten bleiben.

`FBuilder::Execute` prüft eingefrorene Eingaben erneut; geänderte Eingaben erfordern einen neuen Plan. Erfassen Sie zusätzliche Provider-Eingaben über `FStepContext::TrackInput`, ohne einen vorhandenen Digest zu ersetzen. Artefaktreferenzen werden nur in deklarierten Eingabefeldern interpretiert; Provider-`options` bleiben opakes JSON. Cache-Identitäten umfassen Konfiguration, vorgelagerte Inhalte, Provider-Identität und Ausgabe-Hashes. Benutzerdefiniertes Caching erfordert eine explizite, deterministische Provider-/Toolchain-Identität; dynamische Prozessoren und krypto-/vertrauenssensitive Kompilierungen werden konservativ ausgeführt.

## Quellenscan und Inspektion

Siehe [Einbetten des Build-Dienstes](../../User/de-DE/index.md#embedding-build-service) für die öffentliche Schnittstelle. Prüfen Sie das Routing zwischen Deklarations- und Standard-Build getrennt. Decken Sie geschützte oder generierte Eingaben, veraltete Importauflösungen, nicht wiederverwendbare Eingabenachweise und ungültige Ausgaben von Paket-Schreibern ab.

## Veröffentlichung und Zielrichtlinie

Veröffentlichen Sie jedes Ziel atomar auf seinem Datenträger mit Eigentumsnachweisen. Überschreiben Sie niemals fremde oder geänderte Ausgaben. Ein späterer Fehler eines Ziels macht bereits veröffentlichte unabhängige Ziele nicht rückgängig. Halten Sie Artefakteigentümer und Bereitstellungs-Leases am Leben, solange Verbraucher Inhalte nutzen. `Deploy` und `LeaseDeployment` verwenden installierte eingefrorene Umgebungen ohne Installations-Fallback.

Validieren Sie Anwendungsinhalte gegen die ausgewählte Zielplattform/ABI, nicht gegen den Build-Host; die tatsächliche native Ausführung erfordert weiterhin eine Zielvalidierung. Quellanwendungen behalten portable Kompilierungsstandards sowie die Runtime+Compile-Umgebungsnutzung bei und lehnen entwicklungsbezogene Suchpfade ab. Runtime-Komponenten und Bootstrap-Vorlagen sind explizit geprüfte Eingaben; geänderte Vorlagenbytes machen Plan/Cache ungültig. Trennen Sie native Plattform-Wrapper und Signierung von der Inhaltszusammensetzung.

Prozesse erhalten ausführbare Datei und Argument-Array ohne Shell. Eingeschränkte Skripte stellen deklarierte Eingabe-/Ausgabe-Helfer bereit und erzwingen Limits; vertrauenswürdige native Provider/Prozesse sind keine Betriebssystem-Sandbox. Der Ressourcenschutz prüft bestehende Artefaktsignaturen vor der Transformation. Eine Neuverschlüsselung dekodiert einen bestehenden Umschlag genau einmal; Änderungen an signiertem Inhalt erfordern eine neue Richtlinie, während unveränderte Kopien ihre Signaturen behalten. Brechen Sie bei fehlgeschlagener Verifikation vor der Veröffentlichung ab und serialisieren Sie niemals geheime Schlüssel in Konfigurationen oder Artefakte.

## Integration und Verifikation

Halten Sie `Public/VeroScriptBuild.h`, Graph-Planung/-Ausführung, `Resources/Schemas/veroscript-build.schema.json`, CLI-Parsing sowie Application-/Paket-Adapter konsistent. Der Root-Build aktiviert `VeroScriptBuildTests`; `Resources/Examples/hello` und `Resources/Examples/generated` prüfen Anwendungs-, Bibliotheks- und Distributionsausgaben sowie Skriptgeneratoren. Wartungsprüfungen sollten veraltete Pläne, Cache-Invalidierung, Eigentümer-Leases, Zielauswahl, Signaturfehler und atomare Veröffentlichung abdecken. CLI-Abläufe und ausführbare Beispiele stehen im Benutzerhandbuch; Plattformausführung und Signierung erfordern eine separate dokumentierte Validierung.

<!-- docs-navigation -->

---

[Benutzerhandbuch](../../User/de-DE/index.md) · [Entwicklerdokumentation](../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
