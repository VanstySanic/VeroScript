# Registry-Protokoll

Validieren Sie das Manifest `veroscript-package.json` im ZIP-Stammverzeichnis gegen das Paketformat `0.2.1`. Die Registry-API verwendet eine eigene Protokollversion `0.1.1`.

Das Client-Protokoll ist `0.1.1`. Verwenden Sie eine konfigurierte API-Basis, HTTPS, UTF-8-JSON und eine übereinstimmende `sourceId`. Dies beschreibt die Schnittstelle, die eine Registry implementieren muss; es handelt sich nicht um einen gehosteten Server.

Die offizielle CLI-API-Basis ist `https://veroscript.org/api` mit der logischen `sourceId` `veroscript.official`. Hängen Sie die unten aufgeführten Routen an diese Basis an. Projekt-/Lockfile-Quellen sowie explizite API- oder Mirror-Optionen behalten ihre bestehenden Auswahlregeln; einbettende Hosts konfigurieren ihre eigene Quelle.

| Methode | Route | Vertrag |
| --- | --- | --- |
| GET | `/search?q=...` | `sourceId + search JSON` |
| GET | `/packages/{name}` | `veroscript-registry-package` |
| GET | `/packages/{name}/versions/{version}` | `veroscript-registry-version` |
| GET | `/artifacts/{id}/download` | `ZIP` |
| POST | `/uploads` | `veroscript-upload` |
| PUT | `{upload.url}` | `ZIP` |
| POST | `/packages/{name}/versions` | `mode=append + sourceId/name/version/dependencies/conflicts/artifacts/idempotencyKey` |

Versionsobjekte verwenden `veroscript-registry-version` mit gemeinsamen `dependencies`/`conflicts` und `artifacts`, die `id`, `size`, `sha256`, `manifestSha256`, `target` und `requires` enthalten; `blocked` ist optional. Paketobjekte verwenden `veroscript-registry-package` mit `formatVersion`/`sourceId`/`name`/`versions` sowie optionalem Versionsstatus `withdrawn`/`blocked`. Upload-Antworten verwenden `veroscript-upload` mit `uploadId`/`method=PUT`/`url` sowie optionalen `headers`/`expiresAt`. Artefakt-IDs bestehen aus nicht-leeren ASCII-Buchstaben/Ziffern plus `.`, `_`, `-`, ausgenommen `.` und `..`. Registry-Artefakte sind ZIP-Archive und haben kein Feld `kind`.

Eine Version besteht entweder aus einem einzelnen portablen Artefakt oder aus einander ausschließenden Ziel-Artefakten, niemals aus einer mehrdeutigen Überschneidung von portabel und nativ. Jedes Artefakt stimmt in kanonischem Namen, Version, Abhängigkeiten und Konflikten überein. `sha256` hasht die exakten ZIP-Bytes; `manifestSha256` hasht die ursprünglichen Bytes der `veroscript-package.json` im Stammverzeichnis einschließlich Leerraum. `.vspkg` und `.zip` verwenden dasselbe Protokoll.

## Plattformen zu einer bestehenden Version hinzufügen

Verwenden Sie denselben Befehl `publish` sowohl für die Erstveröffentlichung als auch für spätere Plattform-Ergänzungen. Übergeben Sie nur die neuen `.vspkg`- bzw. `.zip`-Dateien; identische bereits vorhandene Artefakte werden ohne erneuten Upload akzeptiert. Paketname, Version, gemeinsame Abhängigkeiten und Konflikte müssen übereinstimmen. Bestehende Artefakte behalten ihre IDs, Bytes, SHA-256, Manifest-Digest, Größe, Ziel und Anforderungen. Ein portables Ziel überschneidet sich mit jedem anderen Ziel. Gleichheitsbedingungen für Betriebssystem, Architektur, Umgebung, `coreBuild` oder einen gemeinsamen ABI-Schlüssel können Disjunktheit beweisen; unterschiedliche Mindestversionen oder erforderliche Fähigkeiten allein reichen dafür nicht aus.

Die folgenden Änderungen sind im Registry-Backend erforderlich:

1. Behalten Sie `POST /packages/{name}/versions` bei und verlangen Sie `mode: "append"`. Erstellen Sie eine noch nicht vorhandene Version oder führen Sie die übergebenen Upload-Referenzen atomar in die bestehende Version ein. Dies ist eine additive Anfrage, keine Ersetzungsliste. Das [Veröffentlichungsanfrage-Schema](../../../Schemas/veroscript-publication.schema.json) definiert den Request-Body.
2. Erzwingen Sie Paketeigentümerschaft, Identität der hochgeladenen Bytes/Manifeste sowie unveränderte gemeinsame Abhängigkeiten und Konflikte. Bewahren Sie bestehende Artefakt-IDs und unveränderliche Felder; verwenden Sie ein exakt vorhandenes Artefakt wieder, statt eine neue ID zu vergeben. Vergleichen Sie eingehende Ziele mit allen vorhandenen und eingehenden Artefakten, einschließlich gesperrter Artefakte. Lehnen Sie Änderungen, Löschungen und Überschneidungen mit einer Konfliktantwort ab; lehnen Sie Ergänzungen zu gesperrten oder zurückgezogenen Versionen ab. Ein Konflikt lehnt den gesamten Batch ab.
3. Führen Sie diese Prüfungen und das Einfügen bei Nebenläufigkeit in einer einzigen Transaktion aus. Gleichzeitige disjunkte Ergänzungen dürfen beide erfolgreich sein. Das clientseitige Preflight kann serverseitige Transaktionsprüfungen nicht ersetzen.
4. Persistieren Sie den Idempotenzschlüssel und die kanonische Anfrage. Derselbe Schlüssel mit derselben Anfrage liefert das ursprüngliche Ergebnis; eine geänderte Anfrage wird abgelehnt. Die Upload-Allokation folgt derselben Regel. Bewahren Sie abgeschlossene Upload-Referenzen für Wiederholungsversuche auf; verlangen Sie vom Client niemals, signierte URLs oder Autorisierungs-Header zu persistieren. Die Upload-Allokation darf abgelaufene signierte Transport-URLs unter Beibehaltung derselben `uploadId` erneuern; wiederholte PUT-Anfragen mit identischen Bytes müssen sicher sein.
5. Geben Sie die vollständige veröffentlichte Version zurück, einschließlich stabiler IDs für alte und neue Artefakte. Eine Antwort, die nur die hinzugefügten Artefakte enthält, reicht nicht aus. Der Client prüft alle zuvor beobachteten Identitäten sowie alle angeforderten Artefakte und lässt nur gültige, überschneidungsfreie gleichzeitige Ergänzungen zu.
6. Das autoritative Versions-GET liefert `404` nur für eine nicht vorhandene Version und gibt nach dem Commit die aktuelle vollständige Version zurück. Preflight und Wiederherstellung nutzen diesen Origin direkt mit `Cache-Control: no-cache` und umgehen Mirrors sowie Installations-Metadaten-Caches. Geht eine Commit-Antwort verloren, bestätigt ein vollständiges passendes GET den Erfolg; andernfalls bleiben Upload-Referenzen und die exakte Commit-Anfrage samt Schlüssel für einen erneuten Versuch verfügbar.
7. Aktualisieren Sie ETags und CDN-/Mirror-Metadaten nach einem Append, während bestehende Artefakt-Download-Identitäten und Bytes unverändert bleiben. Das Hinzufügen eines Ziels bewahrt bestehende zielspezifische Lock-Dateien im aktuellen Lock-Format. Zurückziehen und Sperren sind separate veränderliche Statusoperationen und keine Erlaubnis zum Ersetzen eines Artefakts.

Implementieren Sie diese Append-Semantik, bevor Veröffentlichungen des aktualisierten Clients akzeptiert werden.

Fehler enthalten `code`/`message`/`requestId` sowie optionale strukturierte Details. GET unterstützt `ETag`/`If-None-Match` und begrenzte Wiederholungsversuche. Upload-/Commit-POST-Anfragen dürfen keine blinden GET-artigen Wiederholungen verwenden. Beschränken Sie Zugangsdaten auf exakte Hosts/Pfade und isolieren Sie Wiederherstellungsdatensätze nach logischer Quelle, API und Artefaktmenge. Der Server implementiert Autorisierung, Ablauf, Validierung, Indexierung, Speicherung, Zurückziehen/Sperren, Mirror-Synchronisation und Auditing.

[Schemas](../../../Schemas) · [Wartung](index.md)

Der gebündelte HTTP-Transport validiert vom Resolver gelieferte `Authorization`-Header gegen jede normalisierte Anfrage-URL erneut, einschließlich Weiterleitungen. Eigene `IHttpTransport`-Implementierungen müssen `FHttpRequest.Credential` auf jedem Anfrageabschnitt beachten: Ein leeres Ergebnis entfernt `Authorization`, und Origin-/Pfadbeschränkungen bei Weiterleitungen gelten weiterhin. Eine explizite Upload-Autorisierung der Registry bleibt von der Registry-Zugangsdatenauflösung getrennt. Abfrageparameter auf einem exakten Zugangsdatenpfad bleiben im Geltungsbereich.

Die Resolver-Autorisierung wird außerdem zurückgehalten, wenn das Prozent-Dekodieren des Pfads eigenständige `.`- oder `..`-Segmente offenlegt, einschließlich kodierter Trennzeichen. Gewöhnliche kodierte Dateinamen und UTF-8-Pfade bleiben gültig.

Die offizielle Registry muss Paketnamen mit dem Präfix `vs-` für autorisierte offizielle Veröffentlicher reservieren, sowohl bei der Paketerstellung als auch bei nachfolgenden Veröffentlichungen. Der kanonische Paketname von AsmJit lautet `vs-asmjit`; seine Service-Backend-ID ist `asmjit`. Erzwingen Sie diese Reservierung in der Server-Eigentümerschaft und Veröffentlichungsautorisierung. Clients behalten eine generische Paketnamenvalidierung bei; ein Name mit diesem Präfix aus einer lokalen oder privaten Quelle ist kein Nachweis offizieller Herkunft.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md) · [en-US](../en-US/registry-protocol.md) · [de-DE](registry-protocol.md) · [es-ES](../es-ES/registry-protocol.md) · [fr-FR](../fr-FR/registry-protocol.md) · [it-IT](../it-IT/registry-protocol.md) · [ja-JP](../ja-JP/registry-protocol.md) · [ko-KR](../ko-KR/registry-protocol.md) · [pt-BR](../pt-BR/registry-protocol.md) · [ru-RU](../ru-RU/registry-protocol.md) · [zh-CN](../zh-CN/registry-protocol.md) · [zh-TW](../zh-TW/registry-protocol.md)
