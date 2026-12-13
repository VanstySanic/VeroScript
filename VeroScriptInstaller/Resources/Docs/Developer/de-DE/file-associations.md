# Implementierung der Dateizuordnungen im Installer

Das öffentliche Benutzerverhalten wird im [Installationshandbuch](../../User/de-DE/index.md#file-associations) gepflegt. `Core/FileAssociationModels.cs` deklariert `FileAssociationOptions`, `FileAssociationRecord` sowie Eigentumsdatensätze auf Wertebene. `InstallOptions.FileAssociations` ist standardmäßig vollständig auf false gesetzt. `InstallerEngine.SupportsFileAssociations` und `GetSupportedFileAssociations(manifest)` legen den ausgewählten Registry-Adapter und die Paketfähigkeiten offen; eine Installation erfordert die ausgewählte Runtime, ein Windows-Manifest sowie die entsprechend deklarierten ausführbaren Dateien und Icons.

`Core/FileAssociationRegistration.cs` plant die Änderungen; `Core/Platform/IFileAssociationRegistry.cs` trennt den Registry-Zugriff von der Planung. Die Windows-Implementierung schreibt benutzerbezogene Classes, registrierte Anwendungen und eigene Capability-Einträge. Handler-Identitäten sind auf die jeweilige Installation begrenzt. Es werden weder Standard-ProgIDs für Dateierweiterungen noch `UserChoice` geschrieben; `.vspkg` erhält lediglich einen abgesicherten DefaultIcon-Eintrag. `Core/Platform/DefaultAppsSettings.cs` fordert die Einstellungsseite an, und Erfolg bedeutet lediglich, dass die Seite angefordert wurde.

Das optionale Feld `fileAssociations` im Installationsdatensatz speichert Optionen, Eigentümeridentität, Werte und angelegte Schlüssel. Ein fehlendes Feld bedeutet, dass keine Zuordnungen aufgezeichnet wurden. Protokollieren Sie die Absicht vor dem Anwenden von Änderungen im Journal, prüfen Sie zum Anwendungszeitpunkt den vorherigen Wert und die Eigentümermarkierung erneut und führen Sie bei Bedarf einen Rollback in umgekehrter Reihenfolge aus. Reparatur und Update dürfen spätere Benutzeränderungen nicht zurückerobern: Tombstones halten verlorenes Eigentum fest. Bereinigen Sie nur leere eigene Schlüssel und erhalten Sie andere Anwendungen sowie nebenläufige Werte.

Der Befehl `install` des Bundle-Tools akzeptiert die reinen Schalter `--associate-vs`, `--associate-vsapp`, `--package-icon` und `--choose-defaults`; der letzte setzt mindestens einen der ersten beiden voraus. Dies sind Tool-Flags, keine Argumente des grafischen Installers. Die App besitzt die optionale Assistentenseite und `App/Resources/Localization/<locale>/associations.json`; behalten Sie lokalisierte Schlüssel/Platzhalter bei und melden Sie Fehler beim Öffnen der Einstellungen getrennt vom Installationserfolg.

Wenn Laufzeitprüfungen zulässig sind, decken Sie nicht verfügbare Fähigkeiten, abgewählte Runtime, bestehende Eigentümer, Benutzeränderungen, Reparatur/Update, partielle Anwendung, Wiederherstellung und Deinstallation über einen isolierten Registry-Adapter bzw. Hive ab. Prüfen Sie das tatsächliche Windows-Shell-Verhalten separat. Statische Dokumentationsprüfungen zertifizieren weder Registry-Auswirkungen noch Icon-Aktualisierung oder die Standard-App-Oberfläche.

Vergleiche von Registry-Schlüssel- und Wertnamen erfolgen ohne Beachtung der Groß-/Kleinschreibung, während Eigentümer-Kennungen ihren exakten Wert behalten. Anwendung und Rollback laufen außerhalb des UI-Threads. Der Rollback stellt Registrierungswerte vor den verwalteten Dateien wieder her, unterdrückt die Zwischenbenachrichtigung an die Shell und benachrichtigt erst, nachdem sowohl Registry-Verweise als auch die ursprünglichen Icon-Pfade wieder nutzbar sind.

<!-- docs-navigation -->

---

[Installer](index.md)

[en-US](../en-US/file-associations.md) · [de-DE](file-associations.md) · [es-ES](../es-ES/file-associations.md) · [fr-FR](../fr-FR/file-associations.md) · [it-IT](../it-IT/file-associations.md) · [ja-JP](../ja-JP/file-associations.md) · [ko-KR](../ko-KR/file-associations.md) · [pt-BR](../pt-BR/file-associations.md) · [ru-RU](../ru-RU/file-associations.md) · [zh-CN](../zh-CN/file-associations.md) · [zh-TW](../zh-TW/file-associations.md)
