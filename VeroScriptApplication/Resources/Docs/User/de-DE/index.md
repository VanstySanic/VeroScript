# Anwendungscontainer und Ausführung

Verwenden Sie `.vsapp`, um eine ausführbare Anwendung als Standard-ZIP-Container auszuliefern. Er enthält `veroscript-app.json`, `veroscript-app.files.json` und normalerweise den kompilierten Einstieg `program/entry.bin`; Quelleinstiege werden ebenfalls unterstützt. Eine `.vslib`-Datei enthält eine kompilierte Bibliothek. Installierbare `.vspkg/.zip`-Distributionen verwenden ein separates Wurzelmanifest `veroscript-package.json` und müssen vor der Nutzung installiert werden.

```sh
veroscript /absolute/application.vsapp
veroscript --check /absolute/application.vsapp
veroscript-runtime /absolute/application.vsapp -- argument1
veroscript-runtime /absolute/release-directory
veroscript --application-options /absolute/host-options.json /absolute/protected.vsapp
```

Derselbe Anwendungsinhalt unterstützt Container, Verzeichnisse, Release-ZIPs oder optionales PE/ELF-Bootstrapping. Eine EXE ist optional. Runtime und Abhängigkeiten können extern bereitgestellt oder unabhängig gebündelt werden. Es wird ausschließlich eine explizit angegebene Umgebung verwendet; das Laden löst weder Abhängigkeiten auf, noch installiert es Pakete, ruft Installations-Hooks auf oder durchsucht `PATH`.

Verwenden Sie in C++ `CreateApplicationServices()`, konfigurieren Sie optional eine eingefrorene Umgebung bzw. Vertrauens- oder Zielrichtlinie und rufen Sie dann `FApplication::Open`, `Prepare` oder `VeroScriptSession::LoadApplication` auf. `VeroScriptSession::LoadFile` und `VeroScriptEngine::RunFile` erkennen Container und Verzeichnisse. `ReadEntryPackage` inspiziert das Image, ohne native Fabriken zu laden. Die Kompilierung von Quelleinstiegen nutzt dieselbe Core-Modulumgebung; In-Memory-Bibliotheken und Quellzuordnungen halten unveränderliche Byte-Eigentümer am Leben.

Siehe [C++-SDK — Integrationsreihenfolge](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/index.md#explicit-vm-selection).

Die C-ABI bietet `vs_interop_application_services_create`, `vs_interop_session_load_application` und `vs_interop_application_read`; geben Sie opake Handles mit der zugehörigen Destroy-Funktion frei. Die Options-JSON enthält absolute Pfade für `cacheRoot`, `stdlibSearchPaths`, `cryptoLibrary`, `keyring` sowie die Vertrauensfelder `requireSignature`, `minimumSignatures`, `requiredKeys` und `policyIdentity`. Bestehende Paket-Byte-APIs akzeptieren einfache Anwendungs-ZIPs. Sprach-Wrapper über diese C-APIs nutzen denselben Loader, statt ZIP oder Kryptografie selbst zu implementieren.

Das Inhaltsinventar umfasst jede gespeicherte Datei einschließlich Ressourcen-, nativer, Runtime- und Umgebungsbytes, Deskriptor sowie Ausführungsrechten. Zusätzliche Dateien, Pfadtraversierungen, Groß-/Kleinschreibungskollisionen, Spezialdateien, ungültige lokale ZIP-Header, Größen-/Expansionslimits und ungültige Manifeste schlagen fehl. Inhaltspfade sind UTF-8-kodiert, durch Schrägstriche getrennt und höchstens 511 Bytes lang (Validierungsgrenze des Archiv-Headers). Gespeicherte Bytes werden vor der Verwendung geprüft. Schreibbare Caches sind vom Anwendungsinhalt getrennt, enthalten Eigentumsnachweise und nutzen kooperative Prozess-Leases desselben Benutzers. Beschädigte eigene Cache-Inhalte werden repariert; fremde Verzeichnisse werden abgelehnt. Herausgeber können kein Verzeichnis ersetzen, das von einem kooperierenden Verbraucher gehalten wird.

Optionale XChaCha20-Poly1305-IETF-Verschlüsselung schützt kompilierte Einstiegs-Images, Bibliotheken und explizit ausgewählte Ressourcen-Blobs. Wurzel-ZIP und Metadaten bleiben lesbar; verschlüsselte Quellimporte und verschlüsselte Installations-ZIPs werden nicht unterstützt. Der explizite libsodium-Adapter lädt eine absolute native Bibliothek und behält deren Modul-Lease. Core liest erst nach erfolgreicher Verifikation authentifizierten Klartext. Es wird keine temporäre Klartextbibliothek erzeugt.

Ed25519-Einträge sind Arrays aus 1–16 Einträgen mit Typ, exakter Bytelänge, SHA-256 sowie Schlüssel-ID/Version, die an die Signaturnachricht gebunden sind. Interne Inhaltssignaturen verwenden `veroscript-app.files.json.sig.json`; eigenständige Artefaktsignaturen verwenden `<filename>.sig.json`. Vertrauenswürdige öffentliche Schlüssel und Mindestanzahlen unabhängiger Unterzeichner stammen vom Verbraucher. Das Entfernen einer Signatur kann eine erforderliche Signaturrichtlinie des Verbrauchers nicht aushebeln. Schlüssel-Aliase zählen nicht als unabhängige Unterzeichner. Unbekannte oder nicht vertrauenswürdige Einträge erfüllen die Richtlinie nicht. Fehlgeschlagene oder fehlende erforderliche Dienste lösen niemals einen Klartext-Fallback aus.

Plattform-Code-Signierung bleibt ein eigener Plattform-Buildschritt. Hängen Sie Einzeldatei-Inhalte vor der Authenticode-Signierung an; nutzen Sie für Formate, die Verzeichnisinhalte versiegeln, einen geeigneten äußeren Plattform-Wrapper. Die Runtime-Delegation findet höchstens einmal statt und übergibt explizite Dateikonfiguration und Skriptargumente, jedoch keine nativen Callbacks oder geheimen Speicherbereiche. GUI, mobiler Lebenszyklus, OS-Store-Freigaben und plattformspezifische Signierung werden von diesem Dienst nicht bereitgestellt.

`VeroScriptSession::ReloadApplication` bereitet Skriptzustand und Inhaltsumgebung gemeinsam vor und rollt bei fehlgeschlagener Initialisierung beides zurück. Ein geänderter nativer Binding-Katalog erfordert `LoadApplication` und eine neue Anwendungslebensdauer. Geben Sie externe Skriptwert-Roots frei, bevor Sie Code ersetzen. Beachten Sie den bestehenden Owning-Thread-Vertrag der Sitzung; ein Abbruch kann keinen beliebigen blockierenden Host-Callback unterbrechen.

Installieren Sie SDK-Targets mit `find_package(VeroScriptApplication 0.8.1 EXACT CONFIG REQUIRED)` und linken Sie `VeroScript::VeroScriptApplication`. Paket-Runtime- und Build-Dienste besitzen eigene exportierte CMake-Pakete. Der Runtime-Komponentendeskriptor identifiziert den tatsächlichen Core-Build, das Betriebssystem, die CPU, die Umgebung und die ABI; er ist unabhängig vom Komponentenstamm-Deskriptor der Paketinstallation.

Quelleinstiege behalten eigene `compile`-Standardwerte (Defines, Funktionsmakros, sichere implizite Importpfade und Sichtbarkeitsflags). Verwenden Sie `FPreparedApplication::CompileSource` als gemeinsamen Kompilierungseinstieg; `VeroScriptSession::LoadApplication` ruft ihn automatisch auf. Verzeichnis- und Einzeldatei-Anwendungssignaturen nutzen den Inhaltsbereich; native Plattformsignierung bleibt getrennt.

Das Neuzusammensetzen einer signierten Anwendung erfordert eine explizite Signaturrichtlinie für den neuen Inhalt.

GUI-Anwendungen nutzen denselben `.vsapp`-Container. `gui-compile` liefert das gebackene GUI-Image und die Ressourcen; GUI-Prüfung/-Vorschau sowie gewöhnliche CLI-Befehle für Inspect/Check/Run verarbeiten dieselbe Datei. Die Ausführung erfordert einen GUI-fähigen Host sowie die explizit gewählten kompatiblen Provider.

Einheitliche Regeln für automatische, explizite und deaktivierte Auswahl sind unter [Auswahl von Dienst-Backends](../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

## Optionen für Ausführungs-Backends der eigenständigen Runtime

Platzieren Sie Host-Optionen vor dem Anwendungspfad und Anwendungsargumente hinter `--`. `--vm-backend` und `--jit-backend` wählen Ausführungsdienste getrennt von Plattform-, Grafik-, GUI-, Bild-, Schrift- und Textlayout-Providern. Sie akzeptieren `auto`, `none`, kompatible Dateien/Verzeichnisse oder installierte IDs, wenn eine Paketumgebung den Resolver bereitstellt. Die automatische VM-Auswahl kann den mitgelieferten Produkt-Fallback nutzen; eine explizite Deaktivierung wird nicht überschrieben. Die folgenden Befehle prüfen/bereiten die Anwendung vor, ohne ihren Einstieg aufzurufen, und führen sie anschließend ohne JIT aus. GUI-Container erfordern weiterhin einen passenden GUI-fähigen Host und kompatible Provider.

```sh
veroscript-runtime --check --vm-backend auto --jit-backend none /absolute/application.vsapp
veroscript-runtime --vm-backend auto --jit-backend none /absolute/application.vsapp -- argument1
```

Anwendungsinhalts- und Cache-Pfade müssen physische Dateisystemeinträge verwenden. Unter macOS werden die root-eigenen Systemaliase `/tmp`, `/var` und `/etc` nur akzeptiert, wenn sie auf `/private/tmp`, `/private/var` bzw. `/private/etc` auflösen. Andere symbolische Links und Spezialeinträge bleiben abgelehnt; dies erlaubt keine Links innerhalb von Anwendungsinhalten oder Caches.

`requirements.coreVersion` im Anwendungsdeskriptor verwendet eine numerische Zeichenkette `major.minor.patch`. Das Schema prüft deren Form. Der Anwendungs-Loader verlangt bei der Validierung des Deskriptors eine exakte Übereinstimmung mit dem installierten Core. Bauen Sie eine Anwendung für den gewählten Core neu, statt das Versionsfeld in einem bestehenden Archiv zu ändern.

Desktop-Anwendungen, die mit `bundle.environment = {"mode": "external", "provision": "locked"}` gebaut wurden, unterstützen die gesperrte externe Abhängigkeitsbereitstellung beim ersten Start über `VeroScriptApplication`: Warmstarts öffnen einen schreibgeschützten Lease-Snapshot ohne Bereitstellungssperre, während Kalt- oder Wiederherstellungsläufe eine anwendungsprivate exklusive Bereitstellungssperre erwerben, um exakt die gesperrte Umgebung zu installieren.

## Ablauf für gesperrte externe Abhängigkeiten

Anwendungen mit `bundle.environment = {"mode": "external", "provision": "locked"}` binden ihre Lock-Identität über Öffnen, Vorbereiten, erneutes Öffnen und die Übergabe vom Bootstrap an die Runtime (`APP-01`).

- `--check` und `--no-install` arbeiten strikt schreibgeschützt und schreiben niemals in `--application-data-root`; bei einer noch nicht bereitgestellten gesperrten App beenden sie sich mit einem Exit-Code ungleich Null, ohne das Datenverzeichnis anzulegen.
- Der Kaltstart installiert exakt die gesperrte Umgebung in das beschreibbare `--application-data-root` (fügen Sie `--offline` hinzu, wenn mitgelieferte Archive gebündelt sind). Nachfolgende Warmstarts nutzen den schreibgeschützten Lease-Snapshot wieder, und `--check` liefert `0`.
- Reine Consumer-Runtime-Hosts ohne Installationsfähigkeit können das gesperrte Projekt exportieren und manuell installieren:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1

# Manueller Export und gesperrte Installation für eine reine Consumer-Runtime:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
