# Paketierungs- und Release-Standards

Geltungsbereich: [Entwicklung und Beiträge zum VeroScript-Projekt](README.md). Dieser Standard definiert offizielle Release-Sammlungen, Kandidaten-Builds und Veröffentlichungsabnahmen und ändert weder Lizenz noch Paketierungsweise externer Projekte.

## Standard- und Umsetzungsstatus

Verzeichnisse, Kategorien und neue Formate sind durch das einheitliche Produktregister und die Release-Skripte umgesetzt; reine Planung und statische Regressionen ersetzen keinen erfolgreichen realen Build und keine Prüfung der Nutzdatenintegrität; Zielausführungs- und Installationslebenszyklus-Abnahmen protokollieren gesondert reale Ergebnisse einschließlich Fehlschlägen und nicht ausgeführten Prüfungen. Es wird ausschließlich der neue Vertrag akzeptiert, ohne Kompatibilität, Konvertierung, Doppelschreiben oder Migration für alte Formate; alte Artefakte werden bereinigt und vollständig aus den Quellen neu gebaut.

Die Umsetzung muss Produktregistrierung, Versionsauflösung, statische Planung, Produzenten, Installationsnutzdaten, Manifeste, Prüfungen, Veröffentlichungstransaktionen, Bereinigung und CI synchron halten. Formate verwenden eine explizite `schemaVersion`, und neue Leser akzeptieren nur den neuen Vertrag; alte Formate werden sicher abgelehnt, ohne Kompatibilitätszweige zu behalten. Produktversion und Formatversion sind unabhängig; maßgeblich für die Produktversion ist das Release-Register. Zum Umsetzungseinstieg siehe [Release-Layout](../../../../VeroScriptInstaller/Resources/Docs/Developer/de-DE/release-layout.md). Das alte `migrate-layout` gehört nicht zum neuen Ablauf.

## Verzeichnisse und Zuständigkeiten

Das offizielle Stammverzeichnis ist `Release/` unter dem Quellstammverzeichnis und hängt nicht vom äußeren Verzeichnisnamen `Script` oder `VeroScript` ab. Nach dem Verschieben oder Umbenennen des ausgecheckten Verzeichnisses genügt das Beibehalten interner relativer Pfade; Build-Caches werden entsprechend ihren Pfadabhängigkeiten neu erstellt. Kandidaten, Build-Caches und Abnahmeprotokolle liegen in dedizierten temporären Verzeichnissen außerhalb von `Release/`.

```text
Release/
  release-index.json
  indexes/<target>.json
  Runtime/<target>/<version>/
  CoreSDK/<target>/<version>/
  Interop/<target>/<version>/
  Resources/any/<version>/Resources/
  Modules/
    Execution/{Jit,Vm}/<target>/<version>/
    Network/{Json,Network,Http,WebSocket,P2P}/<target>/<version>/
    Network/Backend/{Boost,Curl,DataChannel}/<target>/<version>/
    Multimedia/{Platform,Graphics,Audio,Image,Font,Gui,Media,CEF,WebView,GuiMedia,GuiCEF,GuiWebView}/<target>/<version>/
    Multimedia/Backend/{Sdl3,Stb,FontBackend,RmlUi,MediaGStreamer,WebViewBackend}/<target>/<version>/
  Extensions/
    Language/{Cpp,CSharp,Python,JavaScript,TypeScript,Lua,Rust,VisualBasic,Java}/<target>/<version>/
    Editor/VSCode/{VSCode,GuiVSCode}/<target>/<version>/
    Editor/JetBrains/{JetBrains,GuiJetBrains}/<target>/<version>/
    Platform/Mobile/{Android,iOS}/<target>/<version>/
    Platform/WebAssembly/<target>/<version>/
```

`<business-route>` umfasst den registrierten Geschäftskategoriepfad und den Geschäftsnamen; `<target>` bezeichnet den Verteilungsbereich – ein natives/mobiles Ziel, `any` oder `wasm32` – und nicht den Build-Host. `{A,B}` bedeutet jeweils getrennte Verzeichnisse.

In jedem Geschäftsversionsverzeichnis werden nur tatsächlich benötigte Kategorien angelegt; Manifest und Prüfsummen liegen im Stamm des Versionsverzeichnisses:

| Pfad | Zweck |
| --- | --- |
| `archives/` | direkt entpackbare Laufzeit-Distributionsarchive |
| `sdks/` | SDK-Archive mit Entwicklungsschnittstellen, Build-Exporten und erforderlichen Abhängigkeiten |
| `packages/` | Ökosystem-Distributionspakete wie `.vspkg`, `.vsix`, Plugin-ZIP, `.nupkg`, Wheel, sdist, AAR |
| `installers/` | unterstützte Produktinstaller und ihre gewählten Download-Verpackungen |
| `symbols/` | Symbolpakete des jeweiligen Geschäfts einschließlich `.snupkg` |
| `Resources/` | lose `Assets`-, `Docs`-, `Scripts`- und `Examples`-Bäume ausschließlich für das Geschäft `Resources` |
| `release-manifest.json`, `checksums.txt` | Manifest und Prüfsummen für dieses Geschäft, diesen Bereich und diese Version |

Die Kategorie richtet sich nach Zweck und Manifestrolle, nicht bloß nach der Dateiendung. Ökosystempakete werden nicht mechanisch erneut in ein inhaltsgleiches ZIP verpackt; SDKs mit zusätzlichen Headern oder Build-Ressourcen dürfen gebündelte Archive behalten. Unix-Downloadpakete bewahren Ausführungsrechte und erforderliche Bibliotheksverknüpfungen; standardmäßig wird nur eine Downloadform pro Installer beibehalten, und nur bei eigenständigem Verbraucherbedarf werden Rohdatei und Archiv gemeinsam veröffentlicht. Interne Installationspfade eines Installers ändern sich nicht automatisch mit der Release-Verzeichniskategorie.

`Runtime`, `CoreSDK`, `Interop` und `Resources` liegen direkt unter dem Sammlungsstamm; `Cpp`, `CSharp`, `Python`, `JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, `Java`, `WebAssembly`, die vier Editorprodukte sowie `Android` und `iOS` liegen unter `Extensions`; Ausführungs-Backends, Netzwerk- und Multimedia-Module liegen unter `Modules`. Der Paketmanager-Client wird mit `Runtime`/`CoreSDK` verteilt und bildet kein eigenes Geschäft. Die Geschäftsregistrierung muss neue Produkte, Abhängigkeiten, Rollen, Zielfähigkeiten und Ausschlussgründe abdecken; Vollständigkeit wird anhand des gewählten Ziels und der Release-Konfiguration beurteilt, ohne für jede Plattform sämtliche Geschäfte zu verlangen.

Verzeichnisnamen sind fest: `archives`, `sdks`, `packages`, `installers`, `symbols` und `indexes` stehen im Plural. `Modules`, `Extensions` sowie die Geschäftskategorien `Execution`, `Network`, `Multimedia`, `Language`, `Editor`, `Platform` und `Backend` übernehmen die Quellschreibweise; Geschäfts-IDs und Paketnamen bleiben stabil.

## Zielbereiche und gemeinsame Artefakte

Native Artefakte werden nach Betriebssystem und Architektur getrennt, z. B. `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`. Weitere registrierte Architekturen müssen ihre tatsächlich unterstützte Release-Konfiguration explizit deklarieren; aus einem Registereintrag darf nicht auf die Verfügbarkeit einer vollständigen Distribution geschlossen werden. `android` ist eine Multi-ABI-Distribution; `ios` umfasst echte Geräte und Simulatoren, und iPadOS verwendet dasselbe SDK; das WebAssembly-SDK nutzt `wasm32`, während sein Host-Installer beim jeweiligen Host-Ziel verbleibt.

`any` bezeichnet einen gemeinsamen Distributionsort ohne Aufteilung nach einem einzelnen nativen Ziel. Sowohl rein plattformneutrale Dateien als auch ein einzelnes Ökosystempaket für mehrere Ziele dürfen ihn nutzen, müssen aber `supportedTargets`, ABI, TFM, Laufzeitabhängigkeiten und Einschränkungen exakt deklarieren. `any` bedeutet nicht, dass beliebige Plattformen unterstützt werden; Android-Multi-ABI-AARs und iOS-XCFrameworks verbleiben auf ihren jeweiligen Plattformen.

Gemeinsame Distributionen existieren pro Geschäft und Version nur einmal und werden von den Zielen per Manifestreferenz wiederverwendet. Die vier bestehenden Editor-Plugins, plattformneutrale `Resources`, bereinigte Python-sdist, Desktop-Sprach-Ökosystemdistributionen (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, `Java`) sowie das gemeinsame C#-NuGet für Android/iOS nutzen den gemeinsamen Bereich `any`; mobile Sprachdistributionen außer `Rust` verwenden ihren jeweiligen mobilen Betriebssystembereich (`android` oder `ios`). Das JS/WASM-SDK für WebAssembly wird einheitlich erzeugt und wiederverwendet; native Installer dürfen nicht pauschal als universelle Pakete gekennzeichnet werden. Gemischte Geschäfte können sowohl `any` als auch native Zielverzeichnisse führen; so liegt etwa Python-sdist unter `any`, während Wheels nach realer Plattform und ABI verteilt werden.

Doppelte Artefakte werden nur zusammengeführt, wenn Geschäft, Version, Zweck, Unterstützungsbereich, Abhängigkeiten, ABI-Vertrag und endgültiger Datei-Hash übereinstimmen. Gleicher Name oder gleiche Dateiendung rechtfertigen keine Deduplizierung. Gemeinsame Dateien werden zuerst nach einem eindeutigen Erzeugungsvertrag in kanonische Bytes überführt, bevor Manifest, Signaturen und Prüfsummen erzeugt werden; eigener Text nutzt UTF-8/LF unter Wahrung notwendiger BOM- und Batch-Ausnahmen. Binärdateien, signierte Dateien, Originaltexte Dritter und bytesensitive Fixtures werden nicht mechanisch umgeschrieben. Offizielle Distributionen stützen sich für Referenzen auf gemeinsame Pakete nicht auf verzeichnisübergreifende symbolische oder harte Links.

Eigenständige Installer, Wheels und Offline-SDKs führen ihre deklarierten erforderlichen Laufzeitabhängigkeiten weiterhin selbst mit. Die eigenständige Nutzbarkeit eines Archivs hat Vorrang vor Speicherplatz-Deduplizierung; erforderliche Bibliotheken dürfen nicht in benachbarte Release-Verzeichnisse ausgelagert werden in der Annahme, dass der Nutzer diese ebenfalls herunterlädt.

Unterstützungsbereiche werden getrennt geführt: `supportedTargets` beschreibt die tatsächlichen Nutzdatenziele, `consumerTargets` die Release-Ziele, die darauf verweisen dürfen; so kann etwa das `wasm32`-SDK von nativen Host-Release-Indizes referenziert werden. Beim Kombinieren nativer Geschäfte mit gemeinsamen Distributionen bleiben reale Ökosystemversionen erhalten und inkompatible Versionen werden nicht vermischt.

## Unabhängige Versionen und Abhängigkeiten

Jedes Geschäft und jedes Ziel darf eine eigene Version führen; `ReleaseVersions.json` liefert die Standardkonfiguration, keine einheitliche Sammlungsversion. Auch gemeinsame Distributionen besitzen ihre eigene explizite Version, und Plattform-Updates dürfen gemeinsame Inhalte, die noch von anderen Zielen referenziert werden, nicht stillschweigend überschreiben. Indizes legen die tatsächlich gewählte Version samt Manifest-Hash fest und lösen nicht implizit auf „latest“ auf. NuGet, Wheel, sdist, Plugins und Binärdateien behalten ihre echte Version; bloßes Umbenennen von Dateien oder Fälschen von Plattform-Tags ist unzulässig.

Native Version, Geschäftsversion, öffentliche ABI, Build-Identität und Paketformatversion werden getrennt protokolliert. Abhängigkeiten zwischen Cpp/Core, GUI-Erweiterungsplugin/Basisplugin sowie Modulen werden anhand realer Version, ABI, Build-Identität oder Bibliotheks-Hash geprüft. Eine bereits veröffentlichte Paketidentität darf nicht stillschweigend durch anderen Inhalt ersetzt werden; beim Neuaufbau lokaler, noch unveröffentlichter Kandidaten müssen Prüfsummen aktualisiert und betroffene Abnahmen wiederholt werden, und die Produktversionsstrategie bleibt klar zu definieren.

Verwendet eine neue VeroScript-Datenformatserie `major.minor.patch`, beginnt die Patch-Nummer bei `1`. Bestehende ABIs und Dienstprotokolle folgen weiterhin ihren eigenen Versionsregeln.

Dieselbe Ökosystem-Paketidentität muss eindeutig genau einem Inhalt entsprechen; unterschiedliche NuGet- oder sdist-Pakete mit gleicher ID/Version dürfen nicht in mehrere Plattformverzeichnisse gelegt und nur über den Verzeichnisnamen unterschieden werden. Mehrziel-Unterschiede werden über TFM, RID, ABI oder Plattform-Tags des jeweiligen Ökosystems ausgedrückt; ist eine Zusammenführung nicht möglich, sind unterschiedliche Distributionsidentitäten klar zu definieren, ohne bestehende Paket-ID- und Versionsverträge zu brechen.

Vor dem Versiegeln eines gemeinsamen `any`- oder `wasm32`-Manifests müssen sämtliche gemeinsamen Artefakte vollständig vorliegen. Ändert sich der Inhalt einer verwalteten Kombination aus Geschäft, Bereich und Version, ist eine neue Geschäftsversion zu verwenden. Dies gilt auch beim Hinzufügen oder Entfernen optionaler Symbole sowie bei Änderungen am deklarierten Unterstützungsbereich.

Für noch nicht verteilte lokale Artefakte ist nach expliziter Bereinigung der alten lokalen Ausgabe ein sauberer Neuaufbau unter der registrierten Version zulässig. Lokale, unveröffentlichte `Resources/any`-Einträge lassen sich zudem über `--rebuild-local-resources` an Ort und Stelle ersetzen, indem ein vollständiger dedizierter Resources-Kandidat verwendet und alle darauf verweisenden Indizes in derselben Transaktion aktualisiert werden. Anschließend sind neue Prüfsummen zu prüfen und betroffene Abnahmepunkte erneut zu validieren. Bereits an Benutzer verteilte Pakete behalten unter ihrer Version ihren ursprünglichen Inhalt.

`any`-/`wasm32`-Manifeste protokollieren nicht die native Version des veröffentlichenden Hosts. Der native Versionskontext von C# wird im jeweiligen Geschäftseintrag jedes Zielindex festgehalten; die Identität gemeinsamer Pakete bestimmt sich durch ihren eigenen Inhalt und Vertrag.

## Indizes, Manifeste und Referenzen

`release-index.json` verwendet Formatversion **1** mit der Produktkennung `VeroScript Release Set`; `indexes/<target>.json` verwendet Version **5** und Geschäfts-`release-manifest.json` Version **3**. Temporäre Kandidatenmanifeste verwenden Version **2** mit der Produktkennung `VeroScript Release Candidate`. `checksums.txt` wird pro Geschäft, Bereich und Version erzeugt. `manifests[]` eines Indexgeschäfts protokolliert je Eintrag Bereich, echte Version, relativen Pfad und SHA-256; Kategorien und Artefaktrollen stammen aus dem einheitlichen Produktregister.

Das Stamm-`release-index.json` ist der Sammlungseinstieg und protokolliert Layout-/Formatversion, Generationskennung sowie relative Pfade und SHA-256 aller `indexes/<target>.json`, ohne eine gemeinsame Produktversion aller Geschäfte zu behaupten. Zielindizes führen unabhängig die aktuelle Auswahl des jeweiligen Ziels; der gemeinsame Index verwaltet gemeinsame Distributionen.

Dasselbe Geschäft darf in einem Zielindex mehrere Geschäftsmanifeste referenzieren, etwa ein Ziel-Wheel-Manifest und ein `any`-sdist-Manifest für Python. Jede Referenz muss `target`, `version`, den relativen Manifestpfad und SHA-256 explizit enthalten; die alte Annahme „ein Geschäft entspricht genau einem Manifest desselben Ziels“ entfällt. Verschiedene Geschäfte und Ziele können Versionen unabhängig wählen; gemeinsame und native Komponenten desselben Geschäfts in demselben Zielindex müssen eine konsistente Ökosystem-/Produktversion behalten und gemeinsam die Kompatibilitäts- und Integritätsprüfungen bestehen.

Geschäftsmanifeste müssen Geschäft, Verteilungsbereich, echte Version, Build-/Quellidentität, `supportedTargets`, Abhängigkeiten, Rollen und das vollständige Dateiverzeichnis erfassen. Jede Datei enthält mindestens den kategorisierten relativen Pfad, die Größe und SHA-256; native Artefakte verzeichnen Betriebssystem, Architektur, ABI, Mindestsystem/-API, Toolchain und enthaltene Slices, während Ökosystempakete notwendige Auswahlkriterien wie Python-ABI oder TFM ergänzen. `checksums.txt` wird aus demselben Bestand erzeugt. Zielauswahl, Dateipfade, Ökosystemmetadaten und binäre Identität müssen übereinstimmen.

Alle Pfade werden relativ zu ihrem vorgeschriebenen Stamm aufgelöst: Dateien im Manifest relativ zum Geschäftsversionsstamm, Manifestpfade im Index relativ zum Release-Stamm. Pfad-Traversal, absolute Pfade, Link-Ausbrüche, Groß-/Kleinschreibungs- oder reservierte Namensaliase, doppelte Einträge, unbekannte Dateien und Referenzzyklen werden abgelehnt. Bereichsübergreifende Referenzen dürfen nur auf verwaltete Manifeste zeigen, die das Ziel unterstützen; vollständige Release-Prüfungen decken den gesamten Abhängigkeits- und Referenzabschluss ab und raten Inhalte nicht anhand von Verzeichnisnamen.

Der Bestand deckt reale Artefakte und lose Ressourcen ab, enthält aber weder das Manifest selbst noch `checksums.txt`, um Selbstreferenzen in Prüfsummen zu vermeiden; übergeordnete Indizes fixieren Manifest-Prüfsummen, der Stammeinstieg fixiert Index-Prüfsummen. Lose Dateien und Archive müssen zudem je nach Format Dateityp, Ausführungsrechte und sichere relative Bibliotheksverknüpfungen erfassen bzw. prüfen; bloßer Vergleich regulärer Dateiinhalte darf keine Ausführbarkeit verlieren. Prüfsummenvalidierung ersetzt weder Herausgeberidentität noch echte Signaturrichtlinien.

Indizes müssen zwischen der Veröffentlichung ausgewählter Komponenten und einem vollständigen Plattform-Release unterscheiden. Sie verzeichnen die konfigurierte Geschäftsmenge, fehlende Einträge, `partial` und nicht abgenommene Punkte; der Erfolg einzelner Komponenten zertifiziert keine gesamte Plattform. Für Ziele ohne offizielle Artefakte darf kein erfolgreicher Index vorgetäuscht werden; deren Build-/Abnahmelücken verbleiben im Kandidatenbericht.

## Funktionsnutzdaten und Quellpakete

Runtime, SDK, Extensions, Modules und Installer enthalten standardmäßig ausschließlich Funktionen, Laufzeitressourcen, Metadaten und rechtliche Hinweise, jedoch keine READMEs, Handbücher, Tutorials, Beispiele, Tests, Benchmarks oder Historien. `Resources` stellt zentral integrierte User-Dokumentation und zugehörige Ressourcen bereit; `Standards` dienen ausschließlich Entwicklung und Beiträgen, werden über die `All`-Dokumentation bereitgestellt und gelangen weder in `User` noch in Funktionspakete. Lizenzen, `NOTICE`, notwendige Lokalisierung, Symbole, Grammatiken, Snippets und Laufzeitdaten bleiben erhalten. Entwicklungswerkzeuge zur Symbolerzeugung wie Node.js/Sharp werden nicht zu Laufzeitabhängigkeiten von Runtime oder SDK.

`extension/readme.md` im Stamm eines VS-Code-VSIX gehört zu den Metadaten der Erweiterungs-Detailseite. Diese spezifische Anzeigedatei darf mit dem Paket ausgeliefert werden, muss mit dem Originaltext der Modul-README übereinstimmen und auf Paketressourcen oder Online-Leitfäden verweisen. Andere READMEs, Handbücher sowie `Developer`-/`Tutorials`-Verzeichnisse gelangen weiterhin nicht in Funktionspakete.

Für sämtliche `Modules` – einschließlich `Jit` und künftiger Module – werden keine eigenständigen Produktinstaller erzeugt; Debugsymbole liegen in einer getrennten Symboldistribution des jeweiligen Geschäfts. Der Installer bietet keine Optionen zum Installieren von Dokumentation oder Beispielen; der Assistent mit fester Seitenaufteilung und Eigentumsregeln gilt weiterhin; Abbruch und Deinstallation optionaler Dateizuordnungen, Symbole und PATH-Einträge bereinigen nur die von dieser Installation verwalteten Einstellungen.

`sdist` bildet eine ausdrückliche Ausnahme als baubare Quelldistribution: Sie muss die minimalen Quellen, Header, Build-Skripte, Metadaten und rechtlichen Hinweise für einen Build aus einem eigenständigen entpackten Verzeichnis enthalten, ohne buildfremde Anleitungen oder Beispiele mitzuführen. Die Paketierung muss `.cxx`, `.gradle`, `.externalNativeBuild`, CMake-Caches, Objektdateien, Kompilierungsartefakte und lokale Rechnerpfade ausschließen und prüfen; sie darf sich nicht bloß auf `.gitignore` oder einen zufällig sauberen Host-Arbeitsbereich verlassen. Die tatsächlichen Archiveinträge müssen geprüft und Verbraucher bei Bedarf aus dem eigenständigen Quellpaket neu gebaut werden.

Modulinstallation, Paketaktivierung und Auswahl von Ausführungs-Backends/Dienstanbietern sind getrennte Vorgänge. Die Host-Konfiguration folgt einheitlich den Regeln für Weglassen, `auto`, `none` und explizite Auswahl; `auto` darf aus installierten und aktivierten kompatiblen Kandidaten automatisch wählen. Veröffentlichung oder Installation müssen die Backend-Konfiguration und Deaktivierungsauswahl des Hosts bewahren und dürfen optionale Jit-Module oder Anbieter nicht stillschweigend in die Basisnutzdaten von Runtime/CoreSDK aufnehmen.

Symbole beziehen sich auf das offizielle `Assets`-Verzeichnis und das automatische Ressourcenmanifest; neue Dateien gehen in Versionskontrolle und CI-Eingaben ein, ohne eine historische Dateianzahl festzuschreiben. Binäre oder Rohressourcen wie SVG/PNG/ICO/ICNS werden einzeln gegen ihre Quelldateien geprüft; von der Installation referenzierte Symbole müssen an stabilen Produktnutzdatenpfaden liegen. Nach Änderung eingebetteter Symbole sind die referenzierenden Programme oder Installer neu zu bauen, statt eine EXE-Neuerstellung durch Austausch einer externen ICO-Datei zu ersetzen; Dateizuordnungen, Aktualisierung und Deinstallation folgen weiterhin dem Eigentumsvertrag des Installers.

Die Quellprüfung verifiziert zudem bildweise die eingebetteten Symbole der Windows-EXEs für CLI, Runtime, Launcher, LSP, DAP und Installer, auch bei wiederverwendeten Builds. Deklarierte VS-Code-Produkt-PNGs werden direkt gegen die offiziellen Ressourcen geprüft.

## Android, iOS und Modul-SDKs

Das Android-Haupt-SDK integriert Core/Interop, die gemeinsame Mobile-Anpassung, JNI, AAR, Standardbibliothek, notwendige Ressourcen und Lizenzen; das iOS-Haupt-SDK integriert die entsprechende statische Anpassung und das XCFramework. Die gemeinsame Mobile-Anpassungsschicht bildet kein eigenständiges Produkt, das Benutzer zusätzlich installieren müssten. Das Haupt-SDK bindet dadurch nicht automatisch alle optionalen Module ein.

`Modules/<category-route>/<business>/<android|ios>/<version>/sdks/` ist die optionale native CMake-Entwicklungsdistribution dieses Moduls, kein zweites Android-/iOS-Haupt-SDK und nicht gleichbedeutend mit einem Desktop-`.vspkg`. Notwendige Header, CMake-Exporte und der deklarierte Abhängigkeitsabschluss bleiben erhalten, wobei integrierte und externe Abhängigkeiten getrennt erfasst werden, um Konflikte oder doppeltes Linken in derselben App zu vermeiden. Das Vorhandensein des Haupt-AAR rechtfertigt nicht das Entfernen eigenständig benötigter C++-APIs oder Modul-Entwicklungsunterstützung.

Ein vollständiges mobiles Release muss die Verträge für Plattformanpassung, CoreSDK, Cpp, Interop, Vm, CSharp, Python sowie ausgewählte optionale Module oder mobile Sprachdistributionen (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, wobei Nicht-Rust-Mobile-Sprachpakete ihren jeweiligen Bereich `android`/`ios` nutzen) abdecken. Gewöhnliche Anwendungen nutzen das Haupt-SDK und tatsächlich benötigte Module, ohne sämtliche Entwicklungsdistributionen herunterladen zu müssen. Android umfasst derzeit `arm64-v8a`/`x86_64`; iOS umfasst `device-arm64`, `simulator-arm64` und `simulator-x86_64`. Reale Binärdateien und Verbraucher-Verknüpfung werden je Slice geprüft; gleiche CPU bedeutet nicht gleiches Betriebssystem oder gleiche Gerät-/Simulator-ABI. iOS schließt nicht verfügbares natives JIT aus und täuscht keine Unterstützung durch Umbenennung vor.

C#-Mehrzielpakete werden nach TFM, nativen Bibliotheken und Ressourcen real ausgewählt; Python richtet sich nach der aktuell deklarierten CPython-Matrix und den Mobile-Slices. Es sind passende .NET-, Xcode-, NDK- und Zielabhängigkeiten zu verwenden; SDK-Kompilierungsversion und minimal lauffähige Systemversion werden getrennt protokolliert.

## Cross-Builds und Abnahme

Die Pipeline muss Quell-/Konfigurations-Vorprüfung, realen Build, Kandidatenzusammenstellung, statische Prüfung, Zielausführungsabnahme, Veröffentlichung und abschließende Gegenprüfung unterscheiden. Ziele mit Cross-Kompilierung sollen reale Zielartefakte erzeugen; das Fehlen einer lokalen Laufzeitumgebung bedeutet nicht, dass nicht kompiliert werden kann. Erfolgreich gebaute Pakete mit bestandener Integritätsprüfung dürfen in `Release` aufgenommen werden – auch wenn sie noch nicht abgenommen sind oder eine Laufzeitabnahme fehlgeschlagen ist –, müssen aber ihren Abnahmestatus explizit bewahren; ein erfolgreicher Build entspricht nicht einer bestandenen Abnahme.

Build-Host und Zielidentität werden getrennt protokolliert. Cross-Builds verwenden Zielcompiler, Sysroot, Header und vollständige Abhängigkeiten; auszuführende Generatoren nutzen die Build-Host-Version. Native Programme, C#-AOT, Python-Wheels, Installer und Drittanbieterbibliotheken bestätigen ihre Unterstützung jeweils gesondert; das bloße Ändern von `RuntimeIdentifier`, Dateiname oder Tag reicht nicht aus. Windows-/macOS-/Linux-ARM64 teilen keine Abnahmeergebnisse mit mobilem ARM64.

Abnahmeprotokolle unterscheiden `passed`, `failed`, `not-run` und `not-applicable` und nennen Grund, Ausführungsumgebung, Toolchain, Konfiguration und Nachweis-Zusammenfassung. Cross-Kompilierung/-Linken, Emulator/Simulator, echtes Gerät, grafischer Desktop, Installationslebenszyklus, Signatur/Notarisierung, C#-AOT/Trimming und Python-Anwendungen werden getrennt erfasst. Reale Builds sowie Paket-, Architektur-, Herkunfts-, Abhängigkeits-, Manifest- und SHA-256-Prüfungen sind vor der Verteilung zwingend; Lücken bei Laufzeit- oder Geräteabnahmen blockieren nicht mehr die gemeinsame Verteilung bereits gebauter Artefakte. Nicht ausgeführte, fehlgeschlagene, unsignierte oder mangels Toolchain ausgelassene Prüfungen dürfen nicht als bestanden vermerkt werden. Das Feld `qualification` eines Indexgeschäfts protokolliert Prüfungen in Version 1 und bindet Pfade und Prüfsummen von `manifests[]`; jede Nutzdatenänderung macht alte Einträge ungültig. `complete` eines Zielindex besagt nur, dass der erforderliche Artefaktbestand vollständig ist; `qualificationStatus` fasst den Abnahmestatus zusammen; nur bei vollständigem Bestand und sämtlichen bestandenen Pflichtprüfungen ist `qualified` gleich `true`. Fehlende Aufzeichnungen gelten als `not-recorded` und dürfen nicht als Erfolg interpretiert werden.

macOS-Installer verwenden ein `.dmg` mit standardmäßiger `.app`, offiziellem ICNS, `Info.plist` und ausführbaren Nutzdaten; Linux-Installer verwenden `.tar.gz` mit erhaltenen Ausführungsrechten, Windows verwendet `.exe`. Das Format von SDK-Archiven ist von der Installer-Form unabhängig. Codesignierung wird vor dem Verpacken als Disk-Image und der Prüfung abgeschlossen; Ad-hoc-Signierung entspricht weder Developer ID noch Notarisierung. Die DMG-Prüfung auf Nicht-macOS-Hosts erfordert das Build-Werkzeug 7-Zip (`VEROSCRIPT_7ZIP` oder `PATH`), ohne Produkt-Laufzeitabhängigkeiten hinzuzufügen.

Der Einstiegspunkt für Desktop-Cross-Paketierung ist `Resources/Tools/Packaging/package-veroscript-desktop-cross.py`. ABI-Zeichenketten werden vom Zielcompiler anhand offizieller Header-Ausdrücke ermittelt und dürfen nicht vom Host kopiert werden. Kann das Ziel nicht ausgeführt werden, darf ein neutraler Deklarationskatalog nur wiederverwendet werden, wenn die Deklarationsquellen dateiweise übereinstimmen und die von mindestens zwei nativen Plattformen exportierten Kataloge identisch sind; 32-Bit-Ziele müssen ihren eigenen Katalog exportieren. Ausführbare Zielwerkzeuge oder Emulatoren lassen sich über `--target-tool` einbinden; Katalogabfragen ersetzen jedoch keine vollständige Laufzeitabnahme. Host-Paketierungswerkzeuge unterstützen zielübergreifendes Bauen, Prüfsummenvalidierung und Verpackung, während die tatsächliche Installation weiterhin Plattform- und Architekturübereinstimmung erfordert.

Signierung, Notarisierung und sonstige Nachbearbeitungen, die Dateibytes verändern, müssen abgeschlossen sein, bevor die endgültigen Distributionsprüfsummen erfasst und Abnahmenachweise gebunden werden; der interne Nutzdatenbestand wird weiterhin unabhängig geprüft. Vor der Signierung berechnete Prüfsummen dürfen keine signierten Dateien zertifizieren. Nach der Veröffentlichung sind Endverzeichnisse, Archive, Referenzpfade und eingebettete Nutzdaten erneut zu prüfen; jede Byteänderung macht zugehörige Nachweise ungültig.

## Veröffentlichung, Abbruch und Bereinigung

Alle Veröffentlichungen und Bereinigungen teilen sich die Sammlungssperre. Zuerst werden Kandidaten, Unterstützungsbereiche, Referenzabschluss und Herkunft geprüft; danach werden Dateien, Manifeste und Indizes im verwalteten Staging-Bereich vorbereitet und Geschäftsinhalte, Zielindizes sowie Stammeinstieg über eine wiederherstellbare Transaktion festgeschrieben, wobei der Stammeinstieg zuletzt folgt. Bei Fehlschlag werden die in diesem Schritt geänderten Inhalte und Referenzen wiederhergestellt. Leser verwenden die Sammlungssperre oder Generations-/Prüfsummen-Gegenprüfung und wiederholen bei Inkonsistenz während einer Aktualisierung; es wird kein atomarer Gesamtaustausch der gesamten Sammlung behauptet.

Ein Abbruch muss die Build-Unterprozesse und Übertragungsdienste dieser Aufgabe beenden, keine unvollständigen Kandidaten veröffentlichen und keine bestehenden offiziellen Artefakte überschreiben; notwendige Diagnosen bleiben erhalten und temporäre Umgebungseinstellungen werden wiederhergestellt. Vor einem Neustart sind Quellen, Konfiguration, Toolchain und Kandidatenprüfsummen zu prüfen; veraltete Abnahmen dürfen nicht wiederverwendet werden.

Die Bereinigung richtet sich nach dem Referenzabschluss aller Zielindizes und Manifestabhängigkeiten. Standardmäßig werden unreferenzierte Altversionen nicht behalten, jedoch müssen Versionen erhalten bleiben, die noch von anderen Plattformen, Cpp oder GUI-Erweiterungsplugins referenziert werden. Ein gemeinsames Paket darf erst nach Wegfall seiner letzten Referenz bereinigt werden; bei unbekannten oder unverwalteten Dateien sowie fehlgeschlagenen Pfadprüfungen bricht die Bereinigung ab und rät Eigentümerschaft nicht nach Alter oder Dateiname. Bereinigt werden nur verifizierte dedizierte temporäre Verzeichnisse, niemals Quellcode, Benutzerdateien oder externe Abhängigkeitsverzeichnisse.

Beim Bereinigen alter Formate werden zunächst Eigentümerschaft, Quellschutzbereich, belegende Prozesse und wiederverwendbare Toolchains geprüft, bevor alte Release-Artefakte sowie ungenutzte Kandidaten/Caches entfernt werden. Notwendige Diagnosen bleiben erhalten, Wiederherstellungskopien alter Pakete werden nicht aufbewahrt, und alte Indizes werden nicht weiter aufgelöst, um alte Sammlungen am Leben zu halten. Anschließend erfolgt aus einem sauberen Staging-Bereich ein vollständiger Neuaufbau mit Abnahme und Veröffentlichung nach den neuen Regeln, maßgeblich mit der Produktversion aus dem Release-Register. Gültige Versionen innerhalb der neuen Formatsammlung, die noch von aktuellen Zielen oder Abhängigkeiten referenziert werden, bleiben weiterhin über den Referenzabschluss geschützt; dies stellt keine Kompatibilität mit alten Standards dar.

## Umsetzungs-Gates

Die neue Umsetzung muss bereitstellen: reine Planung mit gemeinsamen Regeln zum realen Produzenten; Referenzen und Versionsauswahl für gemeinsame Pakete; Kategorie- und Ökosystemmetadaten-Prüfung; Tests für bereichsübergreifende Abhängigkeiten, Sperren, Transaktions-Rollback und Referenzbereinigung; Ablehnung verunreinigter Quellpakete und alter Formate; zielbezogene Fähigkeits- und Abnahmeprotokolle sowie Verifikation von sauberem Neuaufbau und Fehlerwiederherstellung. Solange Produzent und Validator diese Anforderungen nicht erfüllen, werden weder neue Artefakte veröffentlicht noch neue Layouts durch alte Planungsausgaben zertifiziert.

Bei reinen Standard-Aktualisierungen werden weder Kompilierung noch Installer-Erzeugung oder Release-Paketierung gestartet. Synchronisieren Sie alle registrierten Sprachen, Navigation und bestehende Umsetzungshinweise und führen Sie die folgenden Dokumentationsprüfungen aus; sie prüfen nur temporär integriert und veröffentlichen nichts nach `Release`:

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```
