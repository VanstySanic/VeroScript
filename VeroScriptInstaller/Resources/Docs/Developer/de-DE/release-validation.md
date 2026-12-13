# Release-Validierungsverfahren

Diese Seite folgt dem alleinigen [Paketierungs- und Veröffentlichungsstandard](../../../../../Resources/Docs/Standards/de-DE/PACKAGING.md). Unterstützen oder konvertieren Sie keine alten Layouts. Entfernen Sie alte Release-Ausgaben sowie veraltete Kandidaten und erstellen Sie anschließend nach den neuen Regeln neu. Produktversionen werden durch das Release-Register definiert.

<a id="release-source-preparation"></a>

## Release-Quellen vorbereiten

Prüfen Sie vor der Veröffentlichung `git status --short` und `git diff --cached --stat`. Kontrollieren Sie, dass die Quellrevision den erforderlichen Code, öffentliche Header, Ressourcen, Tests, Beispiele, Dokumentation, Build- und Paketierungsskripte, CI-Workflows, Abhängigkeits-Lockfiles, eingebettete Drittanbieterquellen und Lizenzhinweise enthält. Das Repository-Inventar ist unter [Quelllayout](../../../../../Resources/Docs/source-layout.md) beschrieben.

Verwenden Sie `.tmp/` für lokale Experimente, `build/` für Build-Ausgaben und `Release/` für Release-Sammlungen. Prüfen Sie [.gitignore](../../../../../.gitignore) und das getrackte Inventar, da Ignore-Regeln bereits in Git getrackte Dateien unberührt lassen. Prüfen Sie gemeinsame Schnittstellen zusammen mit ihren Konsumenten.

Erstellen und validieren Sie das Release aus derselben committeten Quellrevision. Runtime, SDKs, Module und Editor-Produkte haben unabhängig registrierte Versionen. Verwenden Sie das [Versionsregister](../../../../../Resources/Tools/Packaging/ReleaseVersions.json), das [Release-Layout](release-layout.md) und die [Paketierungswerkzeuge](../../../../../Resources/Tools/Packaging/README.md), um den Kandidaten vorzubereiten. Verteilen Sie verifizierte Pakete über GitHub Releases oder die jeweiligen Paketregister.

## Validierungsphasen

Beginnen Sie mit dem vorgesehenen Quellstand, der Konfiguration und dem gewählten Zielprofil. Siehe [Build und Bundle](build-and-bundle.md) für Voraussetzungen der Erzeugung. Validieren Sie das Kandidaten-Inventar und führen Sie anschließend die erforderlichen Konsumenten-, Anwendungs- und Installer-Lebenszyklusprüfungen des Ziels aus. Cross-Kompilierung allein ist keine bestandene Laufzeitprüfung. Binden Sie Ergebnisse nach Signierung oder anderen byteverändernden Schritten an die exakten endgültigen Artefakt-Hashes.

## Inventar- und Quellstandsprüfungen

Die folgenden Beispiele prüfen eine bestehende Sammlung vom Repository-Stammverzeichnis aus. Ersetzen Sie `win-x64` durch das tatsächliche konsumierende Ziel. Ein gemeinsam genutzter `any`-/`wasm32`-Index allein kann die Vollständigkeit eines nativen oder mobilen Releases nicht nachweisen.

```text
python Resources/Tools/Packaging/verify-veroscript-release.py --release-directory Release --target win-x64 --require-complete --check-source
```

`--require-complete` prüft den erforderlichen Geschäftsbereichssatz des Ziels und lehnt unvollständige Geschäftsbereiche ab; es führt weder Laufzeit-/Geräte-, GUI-, Installer-Lebenszyklus-, Signier- noch Notarisierungsabnahmen aus und zertifiziert diese auch nicht. `--check-source` vergleicht zusätzlich vom Prüfer abgedeckte quelleneigene öffentliche Payloads mit den aktuellen Originalen; es beweist nicht, dass Binärdateien aus diesem Quellstand neu gebaut wurden. Lassen Sie diese Option nur weg, wenn Sie den protokollierten Vertrag einer früheren gültigen Sammlung im neuen Format prüfen. `--version` verlangt, dass jede ausgewählte Geschäftsbereichsreferenz diese tatsächliche Version besitzt; es ist keine gemeinsame Sammlungsversion.

```powershell
./Resources/Tools/Packaging/verify-veroscript-release.ps1 -ReleaseDirectory Release -Target win-x64 -RequireComplete -CheckSource
```

## Abnahmenachweise und Abschlussprüfung

Protokollieren Sie `passed`, `failed`, `not-run` oder `not-applicable` mit Begründungen, Quellidentität, Werkzeugen, Konfiguration, Ziel-/Geräteidentität und endgültigen Digests. Halten Sie Ergebnisse für Cross-Linking, Emulator/Simulator, physische Geräte, C#-AOT/Trimming, Python-Anwendungen und Installer-Installation/-Reparatur/-Deinstallation getrennt. Fehlende Umgebungen und unsignierte Artefakte bleiben explizite Lücken. Der Windows-Wrapper kann zusätzlich Authenticode mit `-RequireSignedInstallers` erzwingen; er signiert jedoch keine Installer und ersetzt keine Lebenszyklusprüfungen.

Verlangen Sie vor der Distribution von Payloads einen erfolgreichen realen Build sowie bestandene Payload-, Zielidentitäts-, Abhängigkeits-, Manifest- und Hash-Prüfungen. Führen Sie Ziel-Laufzeit- und Installer-Lebenszyklusabnahmen aus, wo verfügbar, und protokollieren Sie Fehlschläge oder nicht ausgeführte Prüfungen entsprechend; diese Lücken schließen bereits gebaute gültige Artefakte nicht von der Distribution aus. Prüfen Sie die [Inventar- und Abnahmedatensätze](release-layout.md#release-qualification), um `complete` von `qualified` zu unterscheiden. Prüfen Sie nach der Distribution erneut das endgültige Inventar und die Digests; geänderte Eingaben machen betroffene Nachweise ungültig. Reine Standardänderungen führen ausschließlich die folgenden Dokumentationsprüfungen ohne Builds oder Produktpaketierung aus.

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

<a id="installer-download-validation"></a>

## Statische Validierung von Installer-Downloads

`veroscript_installer.py` prüft den gewählten Download-Namen und die Zielarchitektur, liest das .NET-Einzeldatei-Bundle und vergleicht dessen eingebettete Inhaltsteile mit dem Bundle-SHA-256 und der Teileanzahl der Assembly. Bei Cross-Target-Zusammenstellungen wird dieser Digest außerdem mit dem während des Stagings geprüften ZIP verglichen. Die Linux-Validierung prüft die ausführbare Datei und ihre Berechtigungen innerhalb von `.tar.gz`. Die macOS-Validierung prüft die App und die eingebettete Payload innerhalb von `.dmg`. Die DMG-Inspektion unter Windows oder Linux erfordert 7-Zip über `VEROSCRIPT_7ZIP` oder PATH. Protokollieren Sie Ziel-Laufzeit- und Installationslebenszyklusprüfungen getrennt. Für das externe Linux-Layout ist außerdem ein reguläres Mitglied `VeroScriptInstaller.Payload.zip` mit Modus `0644` erforderlich; dessen SHA-256 wird gegen die Assembly geprüft und Manifest sowie Inventar werden verifiziert.

Die statische Download-Prüfung validiert zudem das eingebettete `manifest.json`-Schema und gleicht Profil, Produkt-ID, Produktversion, Plattform und Architektur mit dem gewählten Download ab.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/release-validation.md) · [de-DE](release-validation.md) · [es-ES](../es-ES/release-validation.md) · [fr-FR](../fr-FR/release-validation.md) · [it-IT](../it-IT/release-validation.md) · [ja-JP](../ja-JP/release-validation.md) · [ko-KR](../ko-KR/release-validation.md) · [pt-BR](../pt-BR/release-validation.md) · [ru-RU](../ru-RU/release-validation.md) · [zh-CN](../zh-CN/release-validation.md) · [zh-TW](../zh-TW/release-validation.md)
