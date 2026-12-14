# VeroScript installieren und verwenden

Wählen Sie das Paket für Ihr Betriebssystem und Ihre Architektur. Die Runtime führt Skripte aus und enthält CLI, LSP und DAP; mit den SDK-Produkten betten Sie VeroScript in eine Host-Anwendung ein. Installer richten ausgewählte Komponenten ein. Portable Archive können in ein beliebiges Verzeichnis entpackt werden.

Die für VeroScript 0.8.1 vorbereiteten Windows-Installer und gebündelten Wartungsprogramme sind unsigniert.

## Produkt auswählen

| Produkt | Verwendung |
|---|---|
| Runtime | Skripte ausführen; CLI/LSP/DAP und Standardbibliothek |
| Core SDK | C++-Core- und Tooling-Header, Bibliotheken und CMake-Paket |
| Interop SDK | C-ABI für native oder fremdsprachige Hosts |
| C++ SDK | C++-Adapter; erfordert den passenden Core-SDK-Build |
| C# SDK | .NET-Adapter und passende native Interop-Runtime |
| Python SDK | CPython-Adapter und Python-Werkzeuge |
| WebAssembly SDK | WebAssembly-Runtime und TypeScript-API für JavaScript-Hosts |

Die Runtime installiert kein SDK. Der Installer bietet die im Paket enthaltenen Werkzeuge, AOT und Symbole an. Beziehen Sie Dokumentation und Beispiele separat über Resources. SDK-Zielpfade enthalten standardmäßig die Version und ermöglichen parallele Installationen. Produktversionen können voneinander abweichen; beachten Sie die jeweiligen Abhängigkeits- und ABI-Anforderungen jedes SDKs.

Wählen Sie unter `Release/<business-route>/<target>/<version>/` das Verzeichnis `installers` für Desktop-Installer, `archives` für portable Runtime- oder Modularchive, `sdks` für Entwicklungs-SDKs, `packages` für Ökosystem-Pakete und Editor-Erweiterungen sowie `symbols` für Debug-Symbole. Gemeinsam genutzte Distributionen verwenden `any`; das portable WebAssembly-SDK verwendet `wasm32`. Beziehen Sie optionale Module separat; sie besitzen keine eigenständigen Installer.

Öffnen Sie bei einer indizierten Release-Sammlung `release-index.json` und folgen Sie dem Eintrag für Ihr Ziel zu `indexes/<target>.json`. Der Zielindex listet die verfügbaren Produktversionen und ihre Manifeste auf. Für die gemeinsame Resources-Distribution folgen Sie `any` im Stammindex. Für das portable WebAssembly-SDK folgen Sie `wasm32`. Wählen Sie die Abhängigkeitsversionen und Builds, die das gewünschte Paket vorgibt.

## Installieren, aktualisieren und verschieben

Starten Sie unter Windows den `.exe`-Installer. Entpacken Sie unter Linux das `.tar.gz`-Archiv und führen Sie das darin enthaltene Programm aus; öffnen Sie unter macOS das `.dmg` und starten Sie die `.app`. Folgen Sie dem Assistenten: Wählen Sie funktionale Komponenten, wählen Sie das Zielverzeichnis, konfigurieren Sie Dateizuordnungen sofern angeboten, prüfen Sie Ihre Auswahl und starten Sie die Installation. Verwenden Sie „Weiter“ und „Zurück“, um zwischen Seiten zu wechseln; größere Komponentenlisten nutzen zusätzliche Seiten, ohne das Fenster zu scrollen. Dokumentation und Beispiele sind keine Installationsoptionen. Der Installer ist eigenständig: Auf dem Zielrechner muss keine separate .NET Runtime installiert sein. Die Runtime-PATH-Integration ist standardmäßig deaktiviert; öffnen Sie nach dem Aktivieren ein neues Terminal.

Der Installer prüft das ausgewählte und das Standard-Stammverzeichnis auf gültige Datensätze desselben Produkts. Unter Windows werden zusätzlich die VeroScript-Registrierungen dieses Benutzers sowie lokale Runtime-Pfade geprüft. Sie können manuell nach einer `.veroscript-install.json`-Datei suchen. Eine passende Installation am gewählten Ziel wird aktualisiert, einschließlich eines neu gebauten Pakets derselben Version. Updates bewahren von Benutzern erstellte Dateien. Ein Konflikt zwischen einer neuen Paketdatei und einer Benutzerdatei schlägt fehl; verschieben Sie die betroffene Datei vor einem erneuten Versuch. Das Abwählen einer installierten optionalen Komponente entfernt deren verwaltete Dateien, bewahrt aber Benutzerdateien. Das Deaktivieren der PATH-Option entfernt nur Einträge, die dem Installationsdatensatz gehören.

Wenn eine bestehende Installation erkannt wird, liefert deren Datensatz Standardwerte nur für Komponenten-, PATH- und unterstützte Dateizuordnungsoptionen, die Sie nicht geändert haben. Bestätigungsseiten für Update und Deinstallation weisen ausdrücklich auf das Entfernen eines eigenen PATH-Eintrags hin.

Das Installations-Stammverzeichnis ist das im Assistenten gewählte übergeordnete Verzeichnis, kein Komponentenverzeichnis wie `SDK/Core/<version>`. Integrierte Produkte nutzen versionierte Komponentenverzeichnisse: Eine andere Produktversion lässt sich auch unter demselben Stammverzeichnis neben einer älteren installieren. Wählen Sie auf der Zielseite eine bestehende Installation aus, um deren Ersetzung zu prüfen oder die Deinstallations- bzw. Wiederherstellungsaktion zu öffnen. Lassen Sie diese Auswahl leer, um eine andere Version neben der neuen beizubehalten. Erstellen Sie eine Sicherung Ihrer Dateien, bevor Sie das Installations-Stammverzeichnis ändern.

## Native Windows-Laufzeitdateien

Windows-Pakete enthalten die passenden Visual-C++-Laufzeit-DLLs neben den nativen Programmen und Bibliotheken. Entpacken Sie das gesamte Archiv oder verwenden Sie den Installer und behalten Sie diese DLLs sowie `licenses/MicrosoftVisualCpp/NOTICE.txt` bei der Weitergabe zusammen mit dem jeweiligen Programm oder der nativen Bibliothek bei. Das alleinige Kopieren einer nativen ausführbaren Datei, Interop-DLL oder Python-Erweiterung kann erforderliche Abhängigkeiten zurücklassen. Die Universal CRT muss weiterhin vom Betriebssystem bereitgestellt werden.

## Reparieren und deinstallieren

Jedes installierte Komponenten-Stammverzeichnis enthält `.veroscript-install.json` mit allen Komponentenpfaden der Installation. Jeder gültige Datensatz innerhalb einer Komponente kann verwendet werden. Das folgende Beispiel geht vom Runtime-Stammverzeichnis `D:\Apps\VeroScript` aus; ersetzen Sie diesen und den EXE-Pfad durch Ihre tatsächlichen Pfade:

Wählen Sie unten eine Operation aus. Ersetzen Sie die Beispielpfade für Installer und Datensatz durch Ihre eigenen. Jeder Befehl öffnet das zugehörige Fenster und wird erst nach Bestätigung ausgeführt.

Nur reparieren:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json'
& $installer --repair-record $record
```

Nur deinstallieren:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json'
& $installer --uninstall-record $record
```

Für eine Reparatur muss das ursprüngliche Produktpaket verwendet werden: Version, Plattform, Architektur und Manifest-Fingerabdruck müssen mit dem installierten Datensatz übereinstimmen. Bewahren Sie den ursprünglichen Installer auf. Die Deinstallation liest die eingebettete Payload nicht erneut ein. Reparatur- und Deinstallationsmodus können nicht gleichzeitig angegeben werden.

Neue Windows-Installationen erscheinen für den aktuellen Benutzer unter Einstellungen → Apps → Installierte Apps. Dieser Deinstallationseintrag funktioniert offline. Für ältere Installationen ohne Eintrag verwenden Sie den Assistenten oder den obigen Datensatz-Befehl.

Die Deinstallation entfernt ausschließlich verwaltete Dateien, vom Installer angelegte PATH-Einträge sowie Zuordnungs-/Icon-Werte, die noch zu dieser Installation gehören; Verzeichnisse mit Benutzerdateien bleiben erhalten. Wurde eine Operation unterbrochen, öffnen Sie die Zielseite des Installers, wählen Sie die betroffene Installation aus und wählen Sie vor einem erneuten Versuch „Installation wiederherstellen“. Löschen Sie `.veroscript-transaction-*.json`, Staging-Verzeichnisse oder Sicherungsverzeichnisse nicht manuell, um die Wiederherstellung zu umgehen.

<a id="older-installations"></a>

Warten Sie ältere Installationen mit den Werkzeugen des ursprünglichen Releases. Auch eine Reparatur erfordert das ursprüngliche Produktpaket. Ist deren Transaktion noch ausstehend, wählen Sie ein separates übergeordnetes Verzeichnis für die neue Installation, sofern der neue Installer nicht nachweisen kann, dass das alte Journal nur unbeteiligte Pfade schützt.

<a id="retained-original-files"></a>

Wenn der Installer nach dem Abschließen oder Wiederherstellen einer Operation nicht verwaltete Originaldateien aufbewahrt, zeigt der Assistent den absoluten Pfad des Sicherungsverzeichnisses an. Verwenden Sie diesen Pfad, um die Originaldateien zu finden.

## Core SDK mit CMake verwenden

Fügen Sie das entpackte SDK-Stammverzeichnis zu `CMAKE_PREFIX_PATH` hinzu:

```cmake
find_package(VeroScript 0.8.1 CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScript)
```

Das importierte Target des Core SDK liefert Include-Verzeichnisse, die C++17-Anforderung und System-Link-Abhängigkeiten. Verwenden Sie das importierte Target bei der Konfiguration Ihres Hosts.

Das Core SDK stellt `VeroScript::VeroScript` und `VeroScript::VeroScriptTooling` bereit. Seine importierten Targets propagieren die Kompilieranforderungen der öffentlichen Header. Das JIT-Backend ist ein separates Modul; Core exportiert `VeroScript::asmjit` nicht. C++-/AOT-Bibliotheken gehören zum separaten C++-Produkt. Bei einem per Installer eingerichteten Core SDK fügen Sie `<install-root>/SDK/Core/<version>` zu `CMAKE_PREFIX_PATH` hinzu; `<install-root>` ist das im Assistenten gewählte Zielverzeichnis. Beziehen Sie Beispiele separat; sie sind weder im portablen SDK noch im aktuellen Installer enthalten.

<a id="linux-package-manager-prerequisites"></a>

Wenn Sie das installierte CMake-Paket `VeroScriptPackageManager` aus der Linux-Core-SDK-Distribution verwenden, stellen Sie die OpenSSL-3-Entwicklungsheader und Link-Bibliotheken für Ihre Zielarchitektur bereit. Dies gilt auch für das offizielle Beispiel `EmbedMinimal`, wenn es das PackageManager-Target aktiviert. Installieren Sie unter AlmaLinux oder RHEL `openssl-devel`. Bei einer OpenSSL-Installation an einem nicht standardmäßigen Ort setzen Sie `OPENSSL_ROOT_DIR` auf deren Installationspräfix.

## C++ SDK mit CMake verwenden

Das C++ SDK ist ein separates Produkt, teilt sich mit dem Core SDK jedoch über seine statische Bibliothek eine gemeinsame öffentliche C++-ABI. Fügen Sie sowohl das passende Core-SDK-Stammverzeichnis als auch das `Runtime`-Verzeichnis des C++-Produkts zu `CMAKE_PREFIX_PATH` hinzu:

```cmake
find_package(VeroScriptCpp 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCpp)
```

`VeroScriptCppConfig.cmake` fordert exakt die beim Bau des C++-Pakets aufgezeichnete Core-SDK-Version an und prüft den SHA-256-Build-Bezeichner der Core-Bibliothek. Diese Core-Version kann sich von der C++-Produktversion unterscheiden. Verwenden Sie die im C++-Release-Manifest verzeichnete Core-Abhängigkeit; übereinstimmende Versionsnummern allein garantieren keine Build-Kompatibilität. Fügen Sie `<cpp-package>/Runtime` für ein portables Paket oder `<install-root>/SDK/Cpp/<version>/Runtime` für das Standard-Installer-Layout hinzu. Fordern Sie `COMPONENTS Tools Aot` an, wenn diese optionalen Komponenten installiert sind.

Verwenden Sie pro CMake-Build-Verzeichnis ein aufeinander abgestimmtes Paar aus Core- und C++-SDK. Konfigurieren Sie beim Wechsel zu einem anderen SDK-Build ein frisches Build-Verzeichnis mit den neuen SDK-Präfixen.

Core-SDK-Werkzeuge finden paketierte `assets/stdlib` und `assets/localization` relativ zu `bin`. Um ein Beispiel aus einer separat bezogenen Resources-Distribution auszuführen, ersetzen Sie den absoluten Pfad unten durch den tatsächlichen Speicherort:

```powershell
.\bin\veroscript.exe --bc-cache=off 'D:\Packages\Resources\Scripts\examples\standard_library_algorithms.vs'
```

Wenn das Desktop-C++-Paket die optionale dynamische Bibliothek enthält, dient das C++-Runtime-Verzeichnis zugleich als Präfix für den [geteilten C++-Host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md#shared-cpp-host). Prüfen Sie das Paket vor Wahl dieses Integrationswegs auf den Shared-Host-CMake-Export.

## Offline-Dokumentation und Beispiele

Beziehen Sie die passende Resources-Distribution separat. Öffnen Sie `Resources/Docs/README.md`, wählen Sie eine Sprache und folgen Sie den relativen Links zu Referenz, Tutorials und Versionshinweisen. Ein eigenständiges Dokumentations-ZIP nutzt `docs/README.md` im entpackten Paket. Resources enthält außerdem Skriptbeispiele unter `Resources/Scripts/examples`. SDK-Archive und aktuelle Installer bündeln keine Dokumentations- oder Beispielkomponenten. Online-Quellverweise erfordern Netzwerkzugriff; Beispiele können das passende SDK und zugehörige Abhängigkeiten voraussetzen.

## Sprache des Installers

Der Installer bietet Englisch, Deutsch, Spanisch, Französisch, Italienisch, Japanisch, Koreanisch, Portugiesisch, Russisch, Vereinfachtes Chinesisch und Traditionelles Chinesisch. Wählen Sie eine Sprache im Fenster oder übergeben Sie `--language` beim Start. Zunächst folgt er der System-UI-Sprache und verwendet Englisch, wenn keine unterstützte Sprache passt. Dies steuert die Installer-Oberfläche; verwenden Sie CLI `--lang` oder SDK-Sprach-APIs getrennt für Skriptdiagnosen. Ersetzen Sie in diesem Windows-Beispiel Installer-Pfad und Version durch Ihre heruntergeladene Datei:

```powershell
& 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe' --language en-US
```

## Installation unter Linux und macOS

Entpacken Sie unter Linux den passenden `linux-x64`- oder `linux-arm64`-`.tar.gz`-Installer und starten Sie das enthaltene Programm. Öffnen Sie unter macOS das passende `macos-x64`- oder `macos-arm64`-`.dmg` und starten Sie die darin enthaltene Installer-`.app`. Eine grafische Desktop-Umgebung ist erforderlich. Reparatur und Deinstallation akzeptieren dieselben Datensatz-Schalter wie unter Windows. Die folgenden Beispiele gelten für Linux; setzen Sie unter macOS `installer` auf das ursprüngliche `<installer>.app/Contents/MacOS/VeroScriptInstaller` und lassen Sie `chmod` für eine App auf einem schreibgeschützten Disk-Image weg. Ersetzen Sie alle Beispielpfade durch Ihre eigenen. Behalten Sie beim Entpacken portabler Runtime-/SDK-Archive die Ausführungsrechte bei. Entpacken Sie beide Dateien gemeinsam, wenn das Archiv `VeroScriptInstaller.Payload.zip` enthält.

Wählen Sie unten eine Operation aus. Ersetzen Sie die Beispielpfade für Installer und Datensatz durch Ihre eigenen. Jeder Befehl öffnet das zugehörige Fenster und wird erst nach Bestätigung ausgeführt.

Nur reparieren:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.8.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.8.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --repair-record "$record"
```

Nur deinstallieren:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.8.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.8.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --uninstall-record "$record"
```

## Lizenzhinweise

Die vollständige [MIT-Lizenz](../../../../../LICENSE) des Projekts ist Teil dieser Dokumentation. Hinweise zu Abhängigkeiten des Installers sind über den heruntergeladenen Installer abrufbar. Führen Sie jede Hinweisoption einzeln aus; sie gibt den Originalhinweis aus und beendet sich, ohne das Installationsfenster zu öffnen. Ersetzen Sie den Beispielpfad durch Ihre heruntergeladene Datei. Der Hinweistext behält seine Originalsprache; `--language` wählt die Installations-UI separat.

Das Beispiel nutzt vorübergehend UTF-8, damit Zeichen in Windows PowerShell 5.1 korrekt dargestellt werden, und stellt anschließend die ursprüngliche Terminal-Kodierung wieder her.

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe'
$noticeEncoding = [Console]::OutputEncoding
try {
	[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
	& $installer --license | Out-Host
	& $installer --third-party-licenses | Out-Host
}
finally
{
	[Console]::OutputEncoding = $noticeEncoding
}
```

<a id="file-associations"></a>

## Windows-Dateizuordnungen

Wenn ein Windows-Installer die Runtime und die zugehörigen Icons enthält, aktiviert die Auswahl von Runtime optionale Dateizuordnungsoptionen. Bei einer Neuinstallation sind sie standardmäßig deaktiviert. Registrieren Sie `.vs` und/oder `.vsapp` zur Ausführung mit dieser Runtime oder fordern Sie ausschließlich das `.vspkg`-Icon an. Das Öffnen einer zugeordneten `.vs`- oder `.vsapp`-Datei führt sie aus; die `.vspkg`-Option führt Pakete weder aus noch installiert sie diese.

Die Registrierung fügt benutzerbezogene Handler und Icons hinzu. Wählen Sie die Standardanwendung selbst in den Windows-Einstellungen; das Registrieren eines Handlers legt nicht den Systemstandard fest. Die optionale Einstellungsaktion fordert diese Seite nach erfolgreicher Installation an, und die Ergebnisseite meldet, falls sie nicht geöffnet werden konnte oder die Registrierung unvollständig war. Windows zeigt unter Umständen das Icon der von Ihnen gewählten Standardanwendung an.

Updates übernehmen gespeicherte Zuordnungsoptionen, sofern Sie sie nicht ändern. Das Deaktivieren einer Option, Reparatur, Rollback und Deinstallation bewahren unbeteiligte Registrierungen und spätere Benutzeränderungen; nur unveränderte Werte im Eigentum dieser Installation werden entfernt oder wiederhergestellt. Andere Plattformen und Pakete ohne die erforderlichen Runtime-Dateien bieten diese Optionen nicht an.

Das `.vspkg`-Icon wird nur hinzugefügt, wenn noch kein Icon registriert ist. Das Deaktivieren der Standard-App-Option bricht lediglich die Einstellungsanforderung dieser Operation ab; eine bereits in Windows bestätigte Auswahl wird dadurch nicht zurückgesetzt. Die Deinstallation bearbeitet keine geschützten Standard-App-Einträge und garantiert nicht die Wiederherstellung eines früheren Standards. Alte Datensätze ohne Zuordnungseigentum führen keine Zuordnungsbereinigung durch.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
