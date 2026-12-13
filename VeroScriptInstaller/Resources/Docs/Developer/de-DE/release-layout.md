# Geschäftsbereichs-Releases und unabhängige Versionen

Diese Seite folgt dem alleinigen [Paketierungs- und Veröffentlichungsstandard](../../../../../Resources/Docs/Standards/de-DE/PACKAGING.md). Unterstützen oder konvertieren Sie keine alten Layouts. Entfernen Sie alte Release-Ausgaben sowie veraltete Kandidaten und erstellen Sie anschließend nach den neuen Regeln neu. Produktversionen werden durch das Release-Register definiert.

Verwenden Sie das geschäftsbereichsbezogene Schema `Release/<business-route>/<target>/<version>/`. Gliedern Sie Versionsinhalte nach Zweck in `archives/`, `sdks/`, `packages/`, `installers/` und `symbols/`. Gemeinsam genutzte Pakete verwenden `any`, WebAssembly-SDKs verwenden `wasm32`, und native Programme behalten ihr tatsächliches Betriebssystem bzw. ihre Architektur. Die Stammdatei `release-index.json` verweist auf `indexes/<target>.json`; ein Ziel-Geschäftsbereich kann gemeinsam genutzte und native Manifeste zusammen referenzieren. Der Standard definiert sämtliche Felder, Eigentumsverhältnisse, Payloads und die Referenzbereinigung.

Das gemeinsame Register und die Release-Skripte implementieren klassifizierte Routen, Formatprüfungen und die Abnahmeprotokollierung. Eine Distribution erfordert einen erfolgreichen realen Build sowie bestandene Payload- und Inventarprüfungen. Protokollieren Sie Ziel-Laufzeit- und Installer-Lebenszyklusergebnisse getrennt, einschließlich Fehlschlägen oder nicht ausgeführter Prüfungen. Reine Planung und statische Prüfungen liefern allein keinen Build- oder Laufzeitabnahmenachweis.

Bereinigen Sie nur verifizierte eigene Ausgaben und reproduzierbare temporäre Daten ohne aktive Benutzer und schützen Sie Quellen, Zugangsdaten, benötigte Toolchains und Datenträger. Formatänderungen migrieren keine alten Sammlungen; Aktualisierungen gültiger neuer Sammlungen erfordern weiterhin Sperren, wiederherstellbare Commits, Referenzgeschlossenheit und Hashes. Reine Standardänderungen führen Dokumentationsprüfungen ohne tatsächliche Paketierung aus.

```text
Release/
  release-index.json
  indexes/<target>.json
  <business-route>/<target>/<version>/
    archives/
    sdks/
    packages/
    installers/
    symbols/
    release-manifest.json
    checksums.txt
```

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

Protokollieren Sie tatsächliche Payload-Ziele in `supportedTargets` und zulässige konsumierende Release-Ziele in `consumerTargets`. Ein wasm32-SDK darf von nativen Host-Indizes referenziert werden. Zusammengesetzte native bzw. gemeinsame Artefakte behalten übereinstimmende reale Ökosystem-Versionen bei.

Inkrementelle Releases können frühere Versionen in einem Zielindex oder als Abhängigkeiten eines anderen Produkts beibehalten. Manifeste von Desktop-SDKs der Json- und Network-Familie speichern die Core-Anforderung ihrer optionalen Bindings als `bindingCoreVersion`. Bei einem früheren Manifest ohne dieses Feld liest der Prüfer die exakte Core-Anforderung aus dem installierten CMake-Export. Veröffentlichung und Bereinigung bewahren das erforderliche CoreSDK für dasselbe Ziel. Ist eine explizite Build-ID verzeichnet, prüft die Verifizierung auch diesen Build.

<a id="sdk-module-versions"></a>

## Produktversionen von SDK-Modulen

Vollständige Desktop-Quellbuilds übergeben die konfigurierten SDK-Modulversionen an CMake. Mobile Quellbuilds übergeben die Versionen für die ausgewählten SDK-Module und deren gebündelte Modulabhängigkeiten.

`package-veroscript-modules.py --version` gilt für die über `--business` übergebenen Geschäftsbereiche oder für die Standardauswahl, wenn `--business` weggelassen wird. Automatisch hinzugefügte Abhängigkeiten verwenden ihre eigenen Einträge in `ReleaseVersions.json` oder das vollständige mit `--versions-file` übergebene Register.

Verwenden Sie bei `--skip-build` oder beim Staging eines cross-kompilierten SDKs nur Builds wieder, die mit den gewählten Versionen erzeugt wurden. Um eine andere Modulversion zu konfigurieren, verwenden Sie `VS_VEROSCRIPT_<MODULE>_VERSION` mit der registrierten Geschäftsbereichs-ID in Großbuchstaben, zum Beispiel `VS_VEROSCRIPT_RMLUI_VERSION`. Siehe die [Gui-Versionsanforderung](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/de-DE/index.md#gui-release-version).

## Einstiegspunkte für Planung und Implementierung

Führen Sie die Befehle vom Repository-Stammverzeichnis aus. `configuration` liest registrierte Versionen, Routen, Produktabdeckung und Formatversionen; der Plan nutzt dieselben Routing-Funktionen ohne Artefakte zu bauen, bereitzustellen oder zu veröffentlichen. Wiederholen Sie `--target` und `--business`, um den Plan einzugrenzen. Seine `indexSelections` können sowohl native als auch gemeinsam genutzte Manifeste referenzieren; optionale Einträge und Wheel-Tags benötigen weiterhin tatsächliche Producer-Ausgaben.

Quell-Eingaben und Build-Befehle finden Sie unter [Build und Bundle](build-and-bundle.md). Die abschließende Inventarprüfung und ihre Grenzen finden Sie unter [Release-Validierung](release-validation.md). Die folgenden Befehle inspizieren ausschließlich Metadaten; reine Standardänderungen enden nach den obigen Dokumentationsprüfungen.

```text
python Resources/Tools/Packaging/veroscript_business_release.py configuration
python Resources/Tools/Packaging/veroscript_release_plan.py --target win-x64 --business Python --business Resources
```

<a id="rebuild-local-resources"></a>

## Unveröffentlichte lokale Resources neu erstellen

Führen Sie `veroscript_business_release.py publish` mit `--business Resources --rebuild-local-resources` aus. Verwenden Sie `--candidate`, um einen verifizierten, vollständigen reinen Resources-Kandidaten auszuwählen. Übergeben Sie `--shared-consumer` einmal für jeden weiteren Desktop-Index, der die ersetzte Version referenziert. Der Kandidat liefert das primäre Ziel.

Die Transaktion ersetzt die lokale Payload und aktualisiert den `any`-Index sowie die konsumierenden Desktop-Indizes mit dem neuen Manifest-Hash. Verwenden Sie für inhaltliche Änderungen nach der Distribution eine neue Resources-Version.

<a id="release-qualification"></a>

## Inventar- und Abnahmedatensätze

`complete` im Zielindex beschreibt das erforderliche Geschäftsbereichs-Inventar. `qualificationStatus` fasst die protokollierte Abnahme zusammen; `qualified` verlangt zusätzlich ein vollständiges Inventar und erfüllte Pflichtprüfungen. Laufzeit- oder Gerätefehler sowie nicht ausgeführte Prüfungen blockieren nicht die Distribution gebauter, integritätsgeprüfter Payloads. Lesen Sie den protokollierten Status, bevor Sie Zielbereitschaft beanspruchen; fehlende Datensätze bedeuten `not-recorded`.

Jeder Geschäftsbereichseintrag kann `qualification` mit `schemaVersion` 1 tragen, gebunden an seine `manifests[]`-Pfade und SHA-256-Werte. `--records` übergibt ein JSON-Objekt, das veröffentlichte Geschäftsbereichs-IDs auf Objekte mit `checks` abbildet. Jede Prüfung hat einen echten `status` und einen nicht-leeren `reason`; `required` ist standardmäßig true und `evidenceSha256` ist optional. Ein erfolgreicher `build` und eine explizit erforderliche `target-runtime`-Prüfung sind Pflicht. Verwenden Sie tatsächliche Ergebnisse einschließlich `failed` oder `not-run`; Payload-Änderungen machen frühere Datensätze ungültig. Der Recorder aktualisiert den ausgewählten Index und den Stamm-Digest unter der Sammlungssperre.

```text
python Resources/Tools/Packaging/veroscript_qualification.py --repo-root . --release-directory Release --target win-x64 --records .tmp/acceptance-records.json
```

## Vorabprüfung bestehender Sammlungen

Vor der Veröffentlichung müssen bestehende Zielindizes `requiredBusinesses` exakt so verzeichnen, wie sie im aktuellen Produktregister definiert sind. Hat sich diese Menge geändert, wählen Sie ein neues leeres dediziertes Ausgabeverzeichnis unter `.tmp` oder `dist` und erstellen Sie die Sammlung aus dem Quellcode neu. Die Standardausgabe `Release` unterliegt derselben Vorabprüfung. Planvorschauen enthalten alle registrierten Desktop- und Mobilziele einschließlich `win-x86`, sofern `--target` die Auswahl nicht einschränkt.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/release-layout.md) · [de-DE](release-layout.md) · [es-ES](../es-ES/release-layout.md) · [fr-FR](../fr-FR/release-layout.md) · [it-IT](../it-IT/release-layout.md) · [ja-JP](../ja-JP/release-layout.md) · [ko-KR](../ko-KR/release-layout.md) · [pt-BR](../pt-BR/release-layout.md) · [ru-RU](../ru-RU/release-layout.md) · [zh-CN](../zh-CN/release-layout.md) · [zh-TW](../zh-TW/release-layout.md)
