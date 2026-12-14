# Build- und Bundle-Vertrag des Installers

## Build-Produkte

Die Installer-App und das Tool zielen auf .NET 10 ab und verwenden `VeroScriptInstaller.Core`. Die grafische App bettet ihre Lokalisierungskataloge als Ressourcen ein und enthält das Bundle normalerweise als selbstextrahierenden Inhalt in der ausführbaren Datei. Das Tool erstellt oder prüft das Bundle-Archiv ohne die grafische Oberfläche.

Alle folgenden Befehle werden vom Repository-Stammverzeichnis aus ausgeführt. Erstellen und starten Sie die ausführbare Datei für die Installer-Regressionstests mit:

`VeroScriptInstaller/global.json` wählt das .NET SDK `10.0.100` mit `latestFeature`-Roll-Forward aus. Starten Sie die Codeausschnitte im Repository-Stammverzeichnis; durch `Push-Location` verwendet die SDK-Auflösung das Installer-Verzeichnis.

```powershell
Push-Location VeroScriptInstaller
try
{
	dotnet build App/VeroScriptInstaller.csproj -c Release -warnaserror
	dotnet build Tool/VeroScriptInstaller.Tool.csproj -c Release -warnaserror
	dotnet run --project Tests/VeroScriptInstaller.Tests.csproj -c Release
}
finally
{
	Pop-Location
}
```

Das Tests-Projekt ist ein Konsolen-Testrunner; verwenden Sie `dotnet run` und verlassen Sie sich nicht auf eine angenommene `dotnet test`-Erkennung. Das alleinige Erstellen von App bettet keine Release-Payload ein; verwenden Sie für den verteilbaren Installer ein Paketierungsskript.

## Vollständiges Windows-Release

Die vollständige Pipeline unterstützt Release-Builds für `win-x64` und `win-arm64`. Sie erfordert CMake, eine unterstützte MSVC-Installation, .NET-8/9-SDKs für den vollständigen Produktsatz, Node.js/npm, Web-Testabhängigkeiten sowie Emscripten für den Neubau von WebAssembly. Bereiten Sie Web-Testabhängigkeiten mit `npm ci` in `Extensions/Platform/WebAssembly/VeroScriptWebAssembly` vor; Browser-Smoke-Tests erfordern außerdem einen verfügbaren Browser (zum Beispiel Playwright Chromium).

```powershell
.\Resources\Tools\Packaging\package-veroscript-all.ps1 `
  -ConfigurePreset windows-msvc-vs2026 -Runtime win-x64
```

Verwenden Sie für Windows ARM64 `-Runtime win-arm64` mit einem passenden Preset wie `-ConfigurePreset windows-msvc-vs2026-arm64` und installieren Sie die MSVC-ARM64-Tools sowie das Windows SDK. Eine vollständige Veröffentlichung führt native Ausführungsprüfungen einschließlich der Python-Wheel-Matrix aus; verwenden Sie daher einen nativen Windows-ARM64-Host mit allen erforderlichen ARM64-CPython-Interpretern. Cross-Kompilierung nativer Artefakte auf x64 schließt diese Prüfungen nicht ab. `win-arm64` bezeichnet natives ARM64, nicht ARM64EC oder emuliertes x64.

Wählen Sie das zu Visual Studio passende Preset oder lassen Sie es für die automatische Auswahl weg. `-OutRoot` ist standardmäßig `Release`. Siehe [Geschäftsbereichs-Releases](release-layout.md) für unabhängige Versionen, Ausgabelayout, Manifeste und Veröffentlichung.

`-SkipBuild` überspringt den Neubau nativer und Web-Ausgaben, veröffentlicht aber dennoch die verwalteten Apps/Installer und validiert das bereitgestellte WebAssembly-SDK. Verwenden Sie diese Option nur, wenn die vorhandenen nativen bzw. Web-Ausgaben nachweislich dem vorgesehenen Quellstand und der Konfiguration entsprechen. Sie stellt keine Clean-Build-Prüfung dar. Das reguläre Release enthält:

- Archive und Installer in den separaten Versionsverzeichnissen für Runtime, CoreSDK, Interop, Cpp, CSharp, Python und WebAssembly.
- Gemeinsame native Symbole unter CoreSDK und lose Ressourcen unter Resources.
- Zielmanifeste/Prüfsummen je Geschäftsbereich sowie Sammlungsindizes.

Artefakte verwenden `Release/<business-route>/<target>/<version>/`, wobei `archives/`, `sdks/`, `packages/`, `installers/` und `symbols/` bei Bedarf innerhalb jeder Version angelegt werden. Gemeinsam genutzte Distributionen verwenden `any`; WebAssembly-SDKs verwenden `wasm32`. Build-Zwischenprodukte verbleiben in `build/` und `.tmp/`. Siehe [Veröffentlichungsregeln](release-layout.md) für Sperren, Versionsbereinigung und Rollback.

## Native Windows-Laufzeitabhängigkeiten

Die MSVC-Release-Paketierung installiert die Redistributable-DLLs der gewählten Toolchain über `vs_install_windows_runtime`. Die Komponente `VeroScriptWindowsRuntime` versorgt das Runtime-Stammverzeichnis; Interop, C++-Tools und Python nutzen ihre jeweiligen Installationskomponenten. Die Paketzusammenstellung platziert die DLLs außerdem neben nativen Einstiegspunkten in den SDK- und verwalteten Runtime-Layouts. Verwenden Sie die Redistributable-Dateien der Toolchain, nicht aus Systemverzeichnissen kopierte DLLs; Debug-CRT und Universal CRT werden nicht gebündelt.

Der Release-Prüfer überprüft die native Architektur und verlangt `msvcp140.dll` und `vcruntime140.dll` neben jedem ausgelieferten nativen Einstiegspunkt sowie `vcruntime140_1.dll` für x64-Ziele. ARM64 verwendet seine native CRT und schließt die x64-Datei `vcruntime140_1.dll` aus, die in der ARM64-Redistributable-Komponente enthalten ist. Zudem wird `licenses/MicrosoftVisualCpp/NOTICE.txt` in diesem Verzeichnis vorausgesetzt. Bewahren Sie die Quelldatei `Resources/Tools/CMake/WindowsRuntimeNotice.txt` als separaten Drittanbieterhinweis auf; die MIT-Lizenz des Projekts ersetzt ihn nicht. Fehlende Abhängigkeiten lassen die Veröffentlichung fehlschlagen, und fehlende MSVC-Redistributables lassen die Windows-Wheel-Konfiguration fehlschlagen. Die Universal CRT bleibt eine Betriebssystemvoraussetzung.

## Voraussetzungen für die Python-Veröffentlichung

Wenn Python für ein vollständiges Release ausgewählt ist, bereiten Sie vor dem Aufruf der Pipeline die vollständige CPython-Interpreter-Matrix 3.11–3.15 vor. `-SkipBuild` / `--skip-build` erstellt und validiert die Wheels und die Quelldistribution dennoch. Siehe den [Python-Matrix-Vertrag](../../../../../Extensions/Language/Python/Resources/Docs/Developer/de-DE/toolchain-and-packaging.md) zu Interpreter-Auswahl, Vorabprüfung und der Unterscheidung zwischen Wheel-ABIs und der einzigen nativen ABI des SDKs.

## Eingabevertrag für Bundles

Das Bundle-Manifest ist die maßgebliche Quelle für Produktidentität, Plattform und Architektur, Komponenten-IDs, relative Dateipfade, Hashes und auswählbare Produktkomponenten. Der Installer darf Release-Inhalte während der Installation oder Reparatur nicht aus dem aktuellen Repository-Baum rekonstruieren.

Ein Installer-Bundle ist ein entpacktes Verzeichnis mit `manifest.json` und `payload/`. Es unterscheidet sich von einem portablen Runtime-/SDK-ZIP. Erstellen, prüfen und archivieren Sie es mit dem Tool; die `--source-*`-Namen müssen zum gewählten Profil passen:

```powershell
Push-Location VeroScriptInstaller
try
{
	$tool = 'Tool/VeroScriptInstaller.Tool.csproj'
	dotnet run --project $tool -c Release -- build-bundle --output ../.tmp/runtime-installer-bundle --version 0.8.1 --profile runtime --source-runtime D:/Packages/Runtime
	dotnet run --project $tool -c Release -- verify --bundle ../.tmp/runtime-installer-bundle
	dotnet run --project $tool -c Release -- pack-bundle --bundle ../.tmp/runtime-installer-bundle --output ../.tmp/runtime-installer-bundle.zip
}
finally
{
	Pop-Location
}
```

`D:/Packages/Runtime` oben ist ein Platzhalter für eine vorbereitete Runtime-Payload einschließlich der erforderlichen CLI-/LSP-/DAP-Dateien, der Standardbibliothek und der Lokalisierungsdateien. Siehe [Produktdefinitionen](../../../Examples/Products/README.md) für benutzerdefinierte Produkte und den generischen Einzelprodukt-Publisher.

## Einzeldatei-Bundle-Transport

`App/InstallerBundleContent.targets` teilt `InstallerBundleArchive` in höchstens 32 Inhaltsteile von jeweils maximal 1 GiB auf, benannt `VeroScriptInstaller.EmbeddedBundle.zip.0000` und fortlaufende Nummern. Der Einzeldatei-Publisher bindet diese Teile mit `IncludeAllContentForSelfExtract` ein; es handelt sich nicht um separate Downloads. Die Assembly-Metadaten speichern `VeroScriptInstaller.BundleSha256` für das vollständige ZIP und `VeroScriptInstaller.BundlePartCount`.

`EmbeddedInstallerBundle` öffnet die extrahierten Teile, lehnt Links sowie ungültige Anzahlen/Größen ab, prüft den SHA-256-Wert des vollständigen ZIPs und stellt einen suchbaren Stream bereit, ohne das gesamte Archiv zu puffern oder in ein anderes ZIP zu kopieren. Unter Linux nutzt das entpackte Bundle `AppContext.BaseDirectory/VeroScriptInstaller.Unpack`, auf anderen Plattformen `Path.GetTempPath()/VeroScriptInstaller`. Bundle-Extraktion und Manifestvalidierung gelten weiterhin. Das Publish-Target lehnt eine fehlende oder leere Einzeldatei-Executable ab; diese Schutzprüfungen belegen jedoch nicht, dass ein großer Installer die Zielabnahme bestanden hat.

Fehler entfernen normalerweise das eigene Release-Staging-Verzeichnis. `-KeepFailedStage` beim Windows-Voll-Publisher oder `--keep-failed-stage` beim Unix-Voll-Publisher behält ein fehlgeschlagenes Staging bei und gibt dessen Pfad zur Diagnose aus. Erfolgreiches Staging wird weiterhin entfernt. Aufbewahrte Dateien sind lediglich Kandidaten; prüfen Sie Quellstand, Konfiguration und Hashes vor jeder Wiederverwendung erneut.

## Verifizierung und optionale Signierung

Ein eingebettetes Bundle und ein externes Bundle müssen dieselbe Validierung für Manifest, Pfade, Hashes, Komponenten und Plattform bestehen. Eine Build-Änderung, die das Archivlayout, den Manifest-Fingerabdruck oder das Schema des Installationsdatensatzes ändert, erfordert die gemeinsame Aktualisierung von Reparatur-, Verschiebungs-, Deinstallations- und Pakettests.

Änderungen an öffentlichen APIs müssen ebenfalls den Komponenten-Payload-Vertrag aktualisieren. Die aktuelle Core-Komponente erfordert die öffentlichen Umbrella-, JIT-, Value- und VM-Header; C++ erfordert den Session-Header und das CMake-Paket; und die Windows-Python-Runtime erfordert ihren Paketeinstiegspunkt, den Typ-Stub, den Marker `py.typed` und die Interop-DLL. Der abschließende Release-Prüfer prüft zusätzlich die Session-Cache-API-Marker in Core-/C++-/Interop-/Python-Archiven sowie sowohl in losen als auch in NuGet-enthaltenen C#-Zielframework-Assemblies. Außerdem verlangt er jedes C#-NuGet-/Symbolpaket sowie beide WebAssembly-SDK-Varianten und -Deklarationen. Diese Prüfungen lassen ein aus veralteten Vor-API-Ausgaben zusammengestelltes Paket absichtlich fehlschlagen.

Die Paketierungs-Pipeline führt `--verify-localization` und `--verify-embedded-bundle` auf der erzeugten ausführbaren Datei aus, auch nach dem optionalen Signierschritt. Prüfen Sie die Exit-Codes: Diese Schalter führen Selbstprüfungen durch, keine interaktive Installation und keinen manuellen GUI-Abnahmetest.

Die Lokalisierungsprüfung kontrolliert jeden registrierten integrierten Katalog, jedes Produktprofil und dessen Komponenten-Ressourcenschlüssel, nicht-leere Werte sowie übereinstimmende Formatplatzhalter. Sie testet zudem partielle externe Overlays, Sprachwechsel für Fortschritt, Ergebnisse und häufige Fehler sowie den chinesischen Schrift-Fallback mit einem festen Satz von Katalogen. Fehlende integrierte Übersetzungen können nicht stillschweigend durch Fallback auf Englisch bestehen.

Lokalisierungs-Ressourcenschlüssel sind Bestandteil des Manifest-Fingerabdrucks. Erstellen Sie bei Änderungen Bundles und Installer-Executables gemeinsam neu. Bewahren Sie den ursprünglichen Installer für die Reparatur einer bestehenden Installation auf: Ein neu erstelltes Paket derselben Version mit anderem Fingerabdruck wird für die Reparatur absichtlich abgelehnt. Der reguläre Update-Modus unterstützt die Installation des neu erstellten Pakets über dieselbe Version.

Die Signierung ist für das aktuelle Release optional. Ohne konfiguriertes Zertifikat geben Windows-Skripte eine Warnung aus und fahren fort. Um später verpflichtende Signierung zu aktivieren, konfigurieren Sie `VEROSCRIPT_SIGNING_CERTIFICATE_THUMBPRINT` und `VEROSCRIPT_TIMESTAMP_SERVER` und verwenden dann `-RequireSignedInstallers` für die vollständige Pipeline oder `-RequireSignature` für ein Einzelprodukt-Skript. Abschließende Prüfsummen werden nach der Signierung erzeugt. Die vollständige Pipeline übergibt `-RequireSignedInstallers` an ihren abschließenden Release-Prüfer; verwenden Sie diesen Schalter dort ebenfalls, wenn Sie ein bereitgestelltes Release unabhängig prüfen. Er verlangt für jeden veröffentlichten Installer den Authenticode-Status `Valid`.

Erstellen Sie das vollständige Windows-Release manuell mit `Resources/Tools/Packaging/package-veroscript-all.ps1`. Verwenden Sie für Linux/macOS `Resources/Tools/Packaging/package-veroscript-all.sh` auf einem passenden nativen Host und validieren Sie die Geschäftsbereichs-Release-Verzeichnisse der gewählten Plattform. Eigenständige Windows-Prüfungen zertifizieren keine Unix-Ausgaben. Siehe das [Release-Validierungsverfahren](release-validation.md) für erforderliche Prüfungen und Plattformgrenzen, das [Benutzerhandbuch](../../User/de-DE/index.md) für grafische Installation, Reparatur und Deinstallation sowie [Automatisierung](automation.md) für Installations- und Verschiebungsbefehle des Tools.

## Native Linux-/macOS-Releases

Vollständige Releases und eigenständige Komponenten folgen den [Regeln für Geschäftsbereichs-Releases](release-layout.md). Native Runtime-/SDK-Archive erhalten Ausführungsrechte in `.tar.gz`; WebAssembly bleibt ZIP. Linux-Installer nutzen `.tar.gz`; macOS-Installer nutzen `.dmg` mit einer Standard-`.app`. Installer sind eigenständig. Linux berücksichtigt ein absolutes `XDG_DATA_HOME`. Python-ABI und Linux-Kompatibilität hängen von der aufgezeichneten Build-Umgebung ab.

```bash
bash Resources/Tools/Packaging/package-veroscript-all.sh --target linux-x64
python3 Resources/Tools/Packaging/verify-veroscript-release.py \
  --release-directory Release --target linux-x64
```

`target`: `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.

Verwenden Sie für Desktop-Cross-Target-Zusammenstellungen, einschließlich `win-x86`, `Resources/Tools/Packaging/package-veroscript-desktop-cross.py --help` und stellen Sie einen echten Ziel-Build mit passenden Abhängigkeiten bereit. Build-/Archivprüfung und Ziel-Laufzeitabnahme werden getrennt protokolliert.


## Dokumentationspakete und integrierte Ansichten

Siehe [Dokumentationspflege — Validierung und Veröffentlichung](../../../../../Resources/Docs/Developer/de-DE/index.md#integrated-publication-views).

Vollständige Releases veröffentlichen die Benutzeransicht über Resources unter `Resources/Docs/`, zusammen mit `Resources/Scripts` und `Resources/Assets`. Aktuelle Runtime-/SDK-/Erweiterungsarchive und -Installer enthalten keine verfasste Dokumentation und keine Beispiele. Lesen Sie `release-layout.md` im Entwicklerhandbuch des Installers zur Payload-Richtlinie.

Gemeinsame Einstiegshandbücher, Overview, Standards und Tutorials verbleiben unter Resources/Docs; detaillierte Originale bleiben im jeweiligen `Resources/Docs` jedes Moduls. Die Veröffentlichung stellt eine temporäre Sammlung `.tmp/docs-collection-*` zusammen, prüft sie und entfernt sie anschließend. Im Quellverzeichnis Docs wird keine generierte Sammlung aufbewahrt.

## Eingebettete Lizenzhinweise

Das Core-Projekt bettet die vollständige Repository-Datei `LICENSE` sowie `VeroScriptInstaller/Resources/Licenses/THIRD-PARTY-NOTICES.txt` ein. App und Tool akzeptieren `--license` oder `--third-party-licenses` als einzelnes eigenständiges Argument und beenden sich vor der GUI- oder Bundle-Initialisierung. Diese Hinweise sind ursprünglicher Ressourcentext, keine Lokalisierungskataloge; übersetzen oder kürzen Sie sie nicht. Windows- und Unix-Publisher vergleichen beide Befehlsausgaben vor der Veröffentlichung eines Installers mit den Quellhinweisen. Aktualisieren Sie bei Abhängigkeitsänderungen die [Hinweisquellen und das Pflegeprotokoll](../../../Licenses/README.md), erstellen Sie die ausführbare Datei neu und führen Sie beide Hinweisprüfungen erneut aus. Ein älterer Installer behält seine zuvor eingebetteten Hinweise bei.

Die Erstellung benutzerdefinierter Produkte nutzt das Tool mit --definition; der PowerShell-Geschäftsbereichs-Publisher erfordert einen konfigurierten VeroScript-Geschäftsbereichsnamen. `InstallerProductDefinition.ReleaseGroup` (JSON `releaseGroup`) gleich `Modules` lehnt die Erstellung neuer Installer/Bundles ab. Siehe den Leitfaden für Produktdefinitionen für ein vollständiges Beispiel mit benutzerdefinierter Payload sowie die Richtlinie für separate Modularchive.

- [Release-Layout und Veröffentlichungsregeln](release-layout.md)

<a id="publication-paths"></a>

`veroscript_business_release.guard_tree` lehnt verlinkte Veröffentlichungs-Stammverzeichnisse und -Einträge ab. Ausschließlich unter macOS erlaubt es die von root besessenen Pfade `/tmp`, `/var` und `/etc` als Vorfahren, sofern ihre aufgelösten Ziele exakt `/private/tmp`, `/private/var` und `/private/etc` sind. Dies ermöglicht gewöhnliche temporäre Veröffentlichungspfade, ohne ein verlinktes Ausgabe-Stammverzeichnis oder Links innerhalb der veröffentlichten Sammlung zuzulassen. Bewahren Sie die Unterscheidung zwischen Vorfahr und Stammverzeichnis bei Änderungen an Pfadprüfungen.

## Eigenständige Installer-Downloads

Verwenden Sie `package-veroscript-installer.ps1` für einen Windows-Runtime-Installer und `package-veroscript-installer.sh` auf einem passenden Linux- oder macOS-Host. Bei der standardmäßigen verwalteten Ausgabe wird das Quell-Runtime-Archiv aus `Release/Runtime/<target>/<version>/archives/` gelesen. Eine vorbereitete entpackte Payload kann über `-RuntimePackageDir` oder `--runtime-package-dir` übergeben werden. Download-Namen folgen dem Schema `VeroScript<business>Installer-<version>-<target>` mit `.exe` unter Windows, `.tar.gz` unter Linux und `.dmg` unter macOS. Linux veröffentlicht ein Archiv mit der ausführbaren Datei, macOS ein Disk-Image mit der App. Folgen Sie der [Validierung von Installer-Downloads](release-validation.md#installer-download-validation) für die Prüfung der eingebetteten Payload. Große Linux-Downloads können das feste benachbarte ZIP hinzufügen, das gegen den SHA-256-Wert in der Installer-Assembly geprüft wird.

## Eingaben für Windows-Programmicons

Windows-Builds von `veroscript`, `veroscript-runtime`, `veroscript-launcher`, `veroscript-lsp` und `veroscript-dap` betten `Resources/Assets/icons/veroscript-icon.ico` über den Quell-CMake-Helfer `vs_use_product_icon` ein. CLI-Target-Deklarationen aktivieren dies mit `PRODUCT_ICON`. Diese ausführbaren Targets erfordern die Sprache RC und einen Windows-Ressourcencompiler. Das Stammprojekt erkennt und aktiviert RC, wenn verfügbar. Ein übergeordnetes Projekt, das den Quell-Helfer wiederverwendet, muss RC für seine ausführbaren Windows-Targets aktivieren. Reine Bibliotheksprofile können ohne RC konfiguriert werden.

ICO-Änderungen erfordern den Neubau der betroffenen ausführbaren Dateien. `VeroScriptProductIcon.rc.in` zeichnet den SHA-256-Wert des Icons auf, sodass Änderungen an generierten RC-Eingaben auch inkrementelle Visual-Studio-Neubauten auslösen. Halten Sie C/C++-Flags von RC getrennt. Die Installer-App verwendet das ICO und das 256px-PNG separat über ihre Projektressourcen, und das macOS-Installer-Bundle verwendet ICNS. Das [Asset-Handbuch](../../../../../Resources/Assets/icons/README.md) enthält Details zu Erzeugung und Formaten. `python Resources/Tools/Packaging/veroscript_icons.py check --require-tracked` prüft gepflegte Quelldateien. Release-Prüfungen können Windows-PE-Icon-Gruppen lesen und deren Frames auf jedem Build-Host mit dem gepflegten ICO vergleichen, ohne die Ziel-Executable zu starten. Protokollieren Sie die tatsächliche Shell-Darstellung und die Zielplattform-Abnahme getrennt.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/build-and-bundle.md) · [de-DE](build-and-bundle.md) · [es-ES](../es-ES/build-and-bundle.md) · [fr-FR](../fr-FR/build-and-bundle.md) · [it-IT](../it-IT/build-and-bundle.md) · [ja-JP](../ja-JP/build-and-bundle.md) · [ko-KR](../ko-KR/build-and-bundle.md) · [pt-BR](../pt-BR/build-and-bundle.md) · [ru-RU](../ru-RU/build-and-bundle.md) · [zh-CN](../zh-CN/build-and-bundle.md) · [zh-TW](../zh-TW/build-and-bundle.md)
