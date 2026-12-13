# Technische Dokumentation des VeroScript-Installers

`VeroScriptInstaller` enthält die plattformübergreifende Implementierung für Installation, Reparatur, Deinstallation, Bundles und Paketlayouts. Dieses Dokument richtet sich an Maintainer und Autoren von Release-Tools. Endbenutzerbefehle finden Sie im [Installations- und Distributionshandbuch](../../User/de-DE/index.md).

## Modulzuständigkeiten

Das Modul ist in vier Schichten unterteilt:

- `Core/` verwaltet Bundle-Archive, Manifeste, Paketmetadaten, Validierung, Pfadsicherheit, Plattforminformationen, Wiederholungsversuche und die Installations-Engine.
- `App/` verwaltet die grafische Avalonia-Anwendung, Fortschritts-/Statusmeldungen und UI-Lokalisierung.
- `Tool/` verwaltet den Kommandozeilen-Einstiegspunkt für Bundles und Builds.
- `Tests/` prüft Core-, UI-nahe, Bundle- und Paketierungsverträge.

Der Core muss ohne die grafische Anwendung nutzbar bleiben. UI-Texte, Fortschrittsdarstellung und Prozessverdrahtung dürfen nicht erforderlich sein, um ein Manifest zu validieren oder eine sichere Dateisystemoperation auszuführen.

## Bundle- und Manifest-Invarianten

Bundle-Archive, Produktdefinitionen, Paketmanifeste und Installer-Manifeste müssen vor dem Entpacken oder Ersetzen validiert werden. Pfade werden gegen das vorgesehene Stammverzeichnis geprüft; Pfadtraversierung, Ausbrüche über absolute Pfade, unerwartete Fremdinhalte und mehrdeutige Paketeinträge müssen sicher fehlschlagen (fail closed). Wiederholbare Dateisystemoperationen dürfen eine Teiloperation nicht als Erfolg melden.

Installations-, Reparatur- und Deinstallationsoperationen sollten dort idempotent sein, wo der öffentliche Vertrag dies zusichert. Atomare Ersetzung, Bereinigung, Rollback-Verhalten und Fehlerberichte müssen aus der Core-Implementierung und den Tests heraus dokumentiert werden.

## Plattformintegration

Windows- und Unix-Pfadintegration sind getrennte Implementierungen hinter der Core-Schnittstelle. PATH-Aktualisierungen, Shell-Konfiguration, Berechtigungen und Plattformerkennung müssen die plattformspezifischen Regeln bewahren; normalisieren Sie sie nicht zu einer einzigen unsicheren Zeichenkettenoperation.

## Details zu Installationsdatensatz und Rollback

Die Installation wird pro Komponente bereitgestellt (Staging) und schreibt einen Installationsdatensatz, der Komponenten-Stammverzeichnisse, eigene Dateien, Produktidentität, Manifest-Fingerabdruck und jede Runtime-`PATH`-Änderung protokolliert. Eine Reparatur erfordert exakt die Paketidentität, Produktversion, Plattform, Architektur und den Manifest-Fingerabdruck, die im Datensatz beschrieben sind. Die Deinstallation entfernt ausschließlich protokollierte Dateien und eigene PATH-Einträge; Dateien, die nicht zur Installation gehören, bleiben erhalten.

Ziel-Stammverzeichnisse dürfen sich weder mit der geschützten Installer-Payload noch untereinander überschneiden, und verwaltete Ziele sowie deren Vorfahren werden auf Links geprüft. Eine Verschiebung validiert den bestehenden Datensatz, Geschwisterdatensätze, Zielsicherheit und Eigentumsverhältnisse, bevor der Umzug vorbereitet wird. Fehler vor dem Commit lösen einen Rollback aus; Bereinigungsfehler nach dem Commit behalten Journale für einen späteren Bereinigungsversuch bei, ohne die abgeschlossene Installation als fehlgeschlagen zu melden. `LoadRecordAsync` liest den Installationsdatensatz und den Transaktionszustand, ohne sie zu verändern. Wählen Sie im Assistenten „Installation wiederherstellen“ oder führen Sie den Installer-Tool-Befehl `recover --record <path>` aus, um eine ausstehende Transaktion explizit wiederherzustellen.

Aktuelle offizielle Installer enthalten funktionale Komponenten; Dokumentation und Beispiele werden über Resources verteilt. Ältere Manifeste und Datensätze können noch Hilfskomponenten für Reparatur/Deinstallation enthalten, aber der grafische Assistent schließt sie von Neuauswahlen aus und lehnt Auswahlen ab, die von nicht verfügbaren Komponenten abhängen. Protokollieren Sie die tatsächlich installierten Komponenten, statt sie aus dem aktuellen Quellbaum abzuleiten.

## Lokalisierung und Release-Assets

UI-Quellkataloge gehören diesem Modul unter `App/Resources/Localization/<culture>/`. Der Installer bettet diese JSON-Kataloge in seine Anwendungs-Assembly ein. Kulturnamen müssen qualifizierte kanonische BCP-47-Tags sein. Sprachauswahl und Englisch-Fallback erfolgen kataloggesteuert. Ressourcenschlüssel, Protokollfelder, Enum-Namen, Befehlsoptionen, Pfade, Versionswerte und Diagnose-IDs sind technische Bezeichner und müssen ihre Schreibweise behalten.

## Detailseiten

- [Lebenszyklus und Sicherheit des Installers](lifecycle-and-safety.md)
- [Build- und Bundle-Vertrag des Installers](build-and-bundle.md)
- [Release-Validierungsverfahren](release-validation.md)

## Maßgebliche Quellen

Verwenden Sie `Core/`, `App/`, `Tool/`, Projektdateien, Bundle-/Manifest-Tests und Paketierungs-Smoke-Tests. Aktualisieren Sie dieses Dokument bei jeder Änderung an Archivlayout, Manifestschema, Pfadsicherheitsrichtlinie, Rollback-Verhalten, Plattformintegration, Installationslebenszyklus oder Installer-Lokalisierung.

- [Installer-Automatisierung](automation.md)

- [Release-Layout und Veröffentlichungsregeln](release-layout.md)

[Eigentum und Wiederherstellung von Dateizuordnungen](file-associations.md)

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
