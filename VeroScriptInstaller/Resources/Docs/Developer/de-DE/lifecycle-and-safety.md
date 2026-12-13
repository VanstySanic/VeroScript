# Lebenszyklus und Sicherheit des Installers

## Komponenten und Staging

`Core/` verwaltet Manifestvalidierung, Bundle-Archive, Paketmetadaten, Pfadsicherheit, Plattforminformationen, Wiederholungsversuche und die Installations-Engine. `App/` verwaltet die grafische Oberfläche und lokalisierte Fortschrittsmeldungen. `Tool/` verwaltet Bundle-/Build-Einstiegspunkte. Der Core ist ohne die grafische App nutzbar.

Bei der Installation wird jede ausgewählte Komponente im Staging vorbereitet, kopierte Dateien werden geprüft, ein Installationsdatensatz wird geschrieben und der Übergang wird festgeschrieben (Commit). Der Datensatz protokolliert Produktidentität, Komponenten-Stammverzeichnisse, eigene Dateien, Manifest-Fingerabdruck und die Runtime-PATH-Änderung.

Bevor PATH oder aktive Komponentenverzeichnisse geändert werden, schreibt die Engine neben jedem betroffenen Komponenten-Stammverzeichnis ein atomares Transaktionsjournal und hält eine exklusive Transaktionssperre pro übergeordnetem Verzeichnis.

`LoadRecordAsync` liest den Installationsdatensatz und den Transaktionszustand, ohne sie zu verändern. Wählen Sie im Assistenten „Installation wiederherstellen“ oder führen Sie den Installer-Tool-Befehl `recover --record <path>` aus, um eine ausstehende Transaktion explizit wiederherzustellen. Eine exklusive Sperre schützt jedes betroffene übergeordnete Komponentenverzeichnis. Windows-PATH-Änderungen teilen sich zusätzlich eine benutzerbezogene Sperre. Die Wiederherstellung prüft das ausgewählte Journal unter den Sperren erneut. Ein Rollback entfernt ein aktives Ziel nur, wenn dessen Markierung zu dieser Transaktion gehört. Der Windows-PATH-Rollback vergleicht den Rohtext sowie den Registry-Typ und erfordert einen protokollierten Schreibvorgang. Die Wiederherstellung bewahrt spätere Änderungen und Werte, deren Schreibvorgang nicht bestätigt werden kann. Die dauerhafte Commit-Markierung steuert die Bereinigung und wird zuletzt entfernt.

Die Installation prüft sowohl die gewählten Ziel-Stammverzeichnisse als auch – sofern angegeben – das Stammverzeichnis mit `ExistingInstallRecordPath`, bevor der alte Datensatz geladen wird. Dies deckt auch den erneuten Versuch einer unterbrochenen Verschiebung mit einem anderen neuen Ziel ab. Transaktionszustände sind `prepared`, `committed` und `rolledback`; terminale Journale sind Bereinigungsmarkierungen und dürfen frühere PATH-Änderungen nicht erneut ausführen.

## Sicherheitsgrenzen

Ziel-Stammverzeichnisse dürfen sich weder mit der geschützten Payload noch untereinander überschneiden. Verwaltete Ziele und deren Vorfahren werden auf Links geprüft. Relative Pfade werden unter ihrem vorgesehenen Stammverzeichnis aufgelöst; Pfadtraversierung, Ausbrüche über absolute Pfade, Fremdeinträge und mehrdeutige Eigentumsverhältnisse schlagen sicher fehl (fail closed). Wiederholte Dateisystemoperationen dürfen eine Teiloperation nicht als Erfolg melden.

## Reparatur, Verschiebung und Deinstallation

Der Installer vergleicht kopierte Benutzerdateien nach dem Verschieben des alten Baums und erneut vor dem dauerhaften Commit mit den Originalen. Eine Abweichung bricht die Operation ab, und die Wiederherstellung behält die neuesten Originale bei. Die Bereinigung nach Commit entfernt nur Dateien, die vom alten Installationsdatensatz abgedeckt sind. Nicht verwaltete Originale verbleiben in der benachbarten Sicherung und deren Pfad wird gemeldet, da ein externes Programm noch über ein offenes Handle schreiben könnte. Die vorherige Registrierung unter „Installierte Apps“ behält ihre Eigentümermarkierung bis zum Commit, sodass ein Rollback die verwalteten Felder wiederherstellen kann.

Eine Reparatur erfordert exakt dieselbe Produktversion, Plattform, Architektur und denselben Manifest-Fingerabdruck, wie im Installationsdatensatz verzeichnet. Eine Verschiebung validiert bestehende und Geschwisterdatensätze, Eigentumsverhältnisse, Zielsicherheit und Staging-Pfade vor dem Verschieben. Eine Deinstallation sichert zunächst alle nicht eigenen Dateien im Staging, entfernt dann den eigenen PATH-Eintrag und schreibt alle Komponenten als eine wiederherstellbare Transaktion fest. Sie entfernt ausschließlich protokollierte Dateien und eigene PATH-Einträge und bewahrt nicht eigene Dateien. Fehler vor der dauerhaften Commit-Markierung lösen einen Rollback aus; ein fehlgeschlagener Rollback behält Journal und Sicherungen für einen nachfolgenden Wiederherstellungsversuch bei. Nach dem dauerhaften Commit führen Bereinigungsfehler bei Sicherungen oder Journalen nicht dazu, dass die erfolgreiche Installation als fehlgeschlagen gemeldet wird.

Löschen Sie Transaktionsjournale, Staging-Verzeichnisse oder Sicherungen niemals manuell, solange eine Operation aktiv ist oder auf Wiederherstellung wartet. Öffnen Sie dieselbe Produktoperation erneut mit dem ursprünglichen Datensatz bzw. Stammverzeichnis. Schlägt die Wiederherstellung weiterhin fehl, behalten Sie diese Dateien bei und untersuchen Sie den gemeldeten Dateisystem- oder PATH-Fehler vor einem weiteren Versuch.

## Sicherheit von Unix-Shell-Profilen (`INSTALL-01`)

Unter Linux und macOS erzwingen PATH-Aktualisierungen in Shell-Profilen die folgenden Transaktionsverträge:

- **Kanonische Real-Path-Sperrung**: Profilpfade werden über Symlinks hinweg kanonisiert (zum Beispiel `/var` -> `/private/var` unter macOS), bevor die profilbezogene Sperre erworben und geschrieben wird, um geteilte Sperren oder Symlink-Ausbrüche zu verhindern.
- **Persistente Operationsprotokolle**: Profiländerungen und Wiederherstellungsdiagnosen werden in persistente Installer-Logs geschrieben, statt nur in flüchtiger Konsolenausgabe zu verbleiben.
- **Erhalt externer Änderungen**: Updates lesen externe Änderungen außerhalb des vom Installer verwalteten Blocks erneut ein und führen sie zusammen, statt Benutzeranpassungen zu überschreiben.
- **Wiederherstellung bei Deinstallation trotz `$SHELL`-Wechsel**: Die Deinstallation sucht und restauriert exakt den bei der Installation protokollierten Profilpfad, statt sich allein auf das aktuelle `$SHELL` zu verlassen, und entfernt selbst nach einem Shell-Wechsel nur den vom Installer verwalteten PATH-Block.

## Regressionsabdeckung

Die Testsuite deckt Installation, Update, Verschiebung, Entfernen optionaler Komponenten, Reparatur und Deinstallation einschließlich Erhalt von Benutzerdateien und PATH-Eigentum ab. Wiederherstellungsfälle umfassen den Abgleich von Journalen über mehrere übergeordnete Verzeichnisse, veraltete terminale Journale, das Laden von Datensätzen vor dem Start einer GUI-Operation sowie wiederholte Verschiebung über das alte Datensatz-Stammverzeichnis. Folgen Sie dem [Release-Validierungsverfahren](release-validation.md), um den Kandidaten zu prüfen, die Ergebnisse zu protokollieren und Engine-Tests von manuellen GUI-Tests abzugrenzen.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/lifecycle-and-safety.md) · [de-DE](lifecycle-and-safety.md) · [es-ES](../es-ES/lifecycle-and-safety.md) · [fr-FR](../fr-FR/lifecycle-and-safety.md) · [it-IT](../it-IT/lifecycle-and-safety.md) · [ja-JP](../ja-JP/lifecycle-and-safety.md) · [ko-KR](../ko-KR/lifecycle-and-safety.md) · [pt-BR](../pt-BR/lifecycle-and-safety.md) · [ru-RU](../ru-RU/lifecycle-and-safety.md) · [zh-CN](../zh-CN/lifecycle-and-safety.md) · [zh-TW](../zh-TW/lifecycle-and-safety.md)
