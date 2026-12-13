# Entwicklerdokumentation — VS Code

Gemeinsame Editor-/Native-Verantwortlichkeiten und lokalisierte Wartung werden unter [Gemeinsame Editor-Integration](../../../../../../../../Resources/Docs/Developer/de-DE/editors.md) gepflegt.

Halten Sie Core, Tooling, VM, JIT und GUI-Provider aus einer passenden nativen Quell-/Build-Konfiguration zusammen, einschließlich des C++-Sprachmodus; dieselbe Produktversion allein beweist keine ABI-Kompatibilität. SDK-Integrationsfälle decken statische generische, Handle- und verschachtelte Typempfänger über Vervollständigung und Hover ab. Optionale `GetLastJitDiagnostics`-Schnappschüsse gehören zur C++-Host-API und werden vom aktuellen LSP-/DAP-Drahtprotokoll nicht exponiert.

Verwenden Sie `vscode.l10n.t` für Laufzeit-UI-Meldungen. Der [gemeinsame Lokalisierungsleitfaden](../../../../../../../../Resources/Docs/Developer/de-DE/editors.md#vscode-localization) beschreibt die Übersetzungsquellen und generierten Dateien. Bewahren Sie Meldungs-IDs, Argumentindizes und Manifestreferenzen.

Verwenden Sie Node.js 22.18.0+ und Desktop-VS-Code 1.106.0+. Führen Sie die folgenden Befehle aus diesem Modulverzeichnis aus. Unit-Tests prüfen Konfiguration und UI-Ressourcen; Integrationstests erfordern Desktop-Electron/VS-Code und die aktuelle Runtime. Domänenprotokoll-Fixtures führen keinen VM-Code aus. Prüfen Sie `package:contents` und die VSIX-Lizenzen; native Abnahme, Remote-Hosts und echte Anwendungsdomänen erfordern eigene Berichte.

```sh
npm ci
npm run typecheck
npm run build
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
```

Führen Sie Desktop-Extension-Host-Suiten einzeln nacheinander aus. Gleichzeitige VS-Code-Testfenster können um den Editorfokus konkurrieren, den Vervollständigungsübernahme, Rückgängigmachen und Enter-Fälle benötigen.

Native `argv`-Tests gewähren 180 Sekunden pro CLI-Aufruf und vermeiden ungenutzte Host-Makros, sodass die Argumentweiterleitung von einer vollständigen GUI-Kaltkompilierung unabhängig bleibt. Makrokonfiguration bleibt durch dedizierte Konfigurations-/Protokolltests abgedeckt; echte GUI-Kompilierung besitzt eigene Abnahmekriterien. Diese Testbudgets ändern weder LSP- noch Debug-Fristen. Normalisieren Sie JIT-Fixture-Pfade, bevor Sie die tatsächlichen Prozessargumente vergleichen.

[Standards](../../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

## Host-Integration und Domänenprotokoll

C++-, UE- und andere Hosts müssen einen kompatiblen TCP-DAP-Endpunkt und echte Bindungen bereitstellen. `RunDapTcp` im Einbettungsbeispiel nutzt `VeroScriptDapTcp::Run` mit `Stdio.LiveBindings`. Der Host besitzt Bindungslebensdauern, Ausführungsthreads und Listener-Lebensdauer nach dem Trennen. Das Plugin debuggt die Skript-VM; nativer Code nutzt seinen entsprechenden Debugger. Das Starten einer neuen Skript-Session in einem laufenden Host wird unterstützt; Domain-Attachment benötigt eine vom Host vorbereitete Brücke; eine bereits JIT-Code ausführende VM kann nicht übernommen werden. Konfigurieren Sie passende `bindingCatalogPaths`-Metadaten für die Bearbeitung und halten Sie Importe, Makros und Standardbibliotheksversionen mit dem Host konsistent. Metadaten registrieren keine ausführbaren Host-Callbacks in einer lokalen Runtime. Der Befehl überlässt Kompilierungsoptionen dem Host; überschreiben Sie sie bei Bedarf explizit in `launch.json`. Speichern Sie reine Host-Abhängigkeiten außerhalb konfigurierter Quell-/Importbereiche selbst. Verbindungsadressen werden auf dem Extension-Host aufgelöst, einschließlich Remote-Sessions.

Der Host muss `IVeroScriptLiveDebugDomain` bereitstellen und in `initialize` `veroscriptSupportsDomainAttach: true` deklarieren. Fehlende oder `false`-Deklarationen brechen das Anhängen ab, ohne in den Programmmodus zurückzufallen; die initiale Verbindungs-/Initialisierungsfrist beträgt 10 Sekunden. Die Ausgabe verzeichnet Host-/Domänenidentität sowie opake Quell-/Bindungsrevisionen; automatischer Quellvergleich und LSP-Synchronisation werden nicht bereitgestellt. Variablenbearbeitung folgt `veroscriptCanSetVariable`, und nicht unterstützte Pausen-/Bearbeitungsanfragen schlagen explizit fehl. Trennen sendet `terminateDebuggee: false`, und Verbindungsverlust beendet die Session ohne automatische Wiederverbindung. Der Host besitzt Abbruch, Lebensdauern und Safe-Point-Planung, bereitet die Brücke vor der Ausführung vor und serialisiert debuggte Aufrufe für den jeweils einzigen aktiven Kontext. Tatsächliche UE-Host-Integration erfordert eine gesonderte Validierung.

Host-Flags steuern außerdem Einzelschritte, Ausdrucksauswertung und bedingte Haltepunkte; weggelassene Flags bedeuten nicht unterstützt. Das Plugin aktualisiert die entsprechenden VS-Code-Fähigkeiten, wo verfügbar, und lehnt nicht unterstützte Anfragen explizit ab. Reguläre Haltepunkte bleiben verfügbar. Stopp/Trennen bewahrt weiterhin die Host-Eigentümerschaft am Abbruch, selbst wenn der Host `veroscriptCanTerminate` meldet. `terminated`-Ereignisse des Hosts erlauben weiterhin den abschließenden `disconnect`-Handshake des Editors mit `terminateDebuggee: false`. Ausstehende Operationen schlagen einmalig fehl, verspätete Antworten und doppelte Beendigungsereignisse werden ignoriert, und ein geschlossener Transport bestätigt das abschließende Trennen lokal.

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/Developer/de-DE/workspace-and-debug.md)

## Vertrag für Speicherinspektion

Behalten Sie die DAP-Felder `memoryReference` und `veroMemory` als opake Dezimalzeichenfolgen bei, einschließlich Werten jenseits des sicheren Ganzzahlbereichs von JavaScript. Inspektionskinder unter Variablen sind schreibgeschützt und nutzen stoppbezogene Handles. Leiten Sie Host-Fähigkeiten weiter; leiten Sie keine Unterstützung für `readMemory`/`writeMemory` aus Metadaten ab. Integrationstests decken native Speicherbearbeitung/-Ausführung/-Prüfung/-Debugging sowie die Weiterleitung von Domänenmetadaten ab; Domänen-Fixtures validieren keine echte Host-VM.

## Client-Planung und bidirektionales DAP

Häufungen von Editorereignissen teilen sich einen Abgleich des jeweils neuesten Dokumentzustands. Ereignisse, die während des Abgleichs eintreffen, sowie explizite Neustartanfragen bleiben für den nächsten Durchlauf vorgemerkt, auch nach einem fehlgeschlagenen Durchlauf. Domänen-DAP fügt lokale Ereignisse hinzu und nummeriert ausgehende Nachrichten neu; Antworten auf Reverse-Requests müssen `request_seq` auf die ursprüngliche Sequenznummer des Hosts zurückabbilden, einschließlich Antworten außerhalb der Reihenfolge. Protokoll-Fixtures prüfen diese Zuordnung, ohne Terminalstarts oder Kind-Debugging-Sessions auszuführen.

## Integration nativer Modulquellen

`ModuleSources` wendet URI-Konverter an der Sprachclient-Grenze an und ruft die angekündigte `moduleSourceMethod` auf. Editor-URIs behalten ihre ursprüngliche Draht-URI, Serverlebensdauer und ihren Kompilierungsfingerabdruck; nur die ursprüngliche URI wird zurückgesendet. Schreibgeschützte Ansichten werden niemals zu Quell-Overlays oder schreibbaren Bearbeitungszielen. Lehnen Sie fehlende, veraltete, abgebrochene oder geänderte Schnappschüsse ab, einschließlich Änderungen während des Wartens auf eine Antwort. Modulymbole und Diagnosen verbleiben bei ihrem besitzenden Client. Automatische Neustarts erzeugen eine neue Quelllebensdauer, auch wenn Client-Objekt und Kompilierungsfingerabdruck unverändert sind.

Setzen Sie `VEROSCRIPT_TEST_MODULE_LSP` auf die absolute ausführbare Datei `VeroScriptModuleEnvironmentToolingTests` für die native Fixture mit fester Umgebung. Setzen Sie `VEROSCRIPT_TEST_READER_PROJECT` auf den absoluten Pfad eines vorbereiteten Reader-Projekts, um GUI-Diagnosen und Definitionsnavigation gegen die ausgewählte Kandidaten-Runtime und installierte Pakete zu prüfen. Nicht gesetzte Fixtures werden übersprungen.

Der Runtime-Sprachserver erkennt installierte Paketumgebungen. Der Client übergibt ausschließlich seinen eigenen Workspace-Ordner oder eine explizit leere Liste für eine Datei außerhalb des Workspaces. Er kündigt `experimental.veroscriptModuleEnvironment.dynamicModuleSources` an und leitet Paket-Eingabedateiereignisse an Server weiter, die diese Fähigkeit akzeptieren. Antworten für dynamische Quellen werden anhand von URI, Projekt, Generation und Kompilierungsfingerabdruck zugeordnet. Eine Änderung an `veroscript.lsp.environmentPath` reinitialisiert den betroffenen Client, damit das gewählte Verzeichnis wirksam wird. DAP-`sourceReference` läuft weiterhin über die reguläre VS-Code-Behandlung.

Native Signaturhilfe verantwortet Abgleich von Annotationsnamen, kanonische Schreibweise und Parameter-Parsing, einschließlich mehrzeiliger Bezeichner, verschachtelter Generics und Literale mit Kommas. Leiten Sie deren Ergebnisse über das SDK weiter. Integrationstests ändern die `caseSensitive`-Richtlinie desselben Bindungskatalogs ohne Client-Austausch und wenden `source.organizeImports`-Bearbeitungen über VS Code an, wobei exakte Bereiche, CRLF-Erhaltung und Idempotenz geprüft werden.

## Variablendarstellung und exakte numerische Typen

Bewahren Sie das vollständige `presentationHint` jeder DAP-Variable, insbesondere `attributes: ["readOnly"]`, über das SDK und die Domänenbrücke hinweg. `supportsSetVariable` und `veroscriptCanSetVariable` beschreiben Session-Operationen; sie machen nicht jede Variable schreibbar. Native Prüfungen bleiben maßgeblich. Regressionsfälle decken unveränderliche `variant`-Kinder, verschachtelte Nutzlasten, Watch-Kinder und bearbeitbare reguläre lokale Variablen ab sowie die Weiterleitung von Hinweisen mit beiden Werten der Domänen-Bearbeitungsfähigkeit.

Exakte numerische Typen behalten native Namen und textuelle Werte. Kontextuelle TextMate-Tests decken `std::bigint`, `std::rational` und `std::numeric::rounding_mode` ab, ohne deren Blattnamen als Schlüsselwörter zu reservieren. Neue oder geänderte Testfälle bleiben unverifiziert, bis Typprüfung und echte Extension-Host-/VSIX-Gates mit passenden Werkzeugen laufen; frühere Berichte validieren keine neueren nativen Quellen.

## Add-on-Tools-API

`Public/api.d.ts` definiert Tools-API 1. `getToolchain(scopeUri, sourceFile?)` löst dieselbe Runtime, Compiler-Flags, Umgebung, Lauf-Backend/-Argumente und Quellbereiche auf wie die Basiserweiterung. Die optionale Quelldatei expandiert Dateivariablen, während die Scope-URI Workspace-Einstellungen auswählt. Die Auflösung kann die CLI-Version abfragen; rufen Sie sie daher nur bei expliziter Ausführung auf. `compileArguments` enthält weder Befehl noch Einstieg oder Ausführungs-Backend; Clients hängen ihren eigenen Befehlsvertrag an. GUI-Check/-Compile erzwingen VM und lassen JIT-Module weg. Behalten Sie `Public`-Deklarationen im VSIX-Staging bei; bewahren Sie bestehende `ready`/`snapshot`-Exporte für Regressionstests. Validieren Sie diese API in einem echten Extension-Host und einem installierten VSIX mit der passenden Runtime; native GUI-Ausführung hat eigene Abnahmekriterien.

Die Interpreter-Implementierung befindet sich im separaten Modul `BytecodeVm`. Bewahren Sie die vollständig paketierte Runtime einschließlich `Vm/` in verschobenen Editor-Fixtures. Der native LSP-/DAP-Start liefert seine Standard-Factory; dieser Editor fügt kein neues Drahtfeld hinzu und leitet keine benutzerdefinierte Host-Factory ab. SDK-Regressionsfälle decken Hover, Vervollständigung, Signaturen und Definitionen abgeleiteter Funktions-Captures, UTF-16-Bereiche sowie Live-Empfänger-Hover nach einer unvollständigen Bearbeitung ab.

Setzen Sie beim Verschieben der nativen Modul-Fixture zusätzlich `VEROSCRIPT_TEST_VM_BACKEND` auf den absoluten Pfad des passenden nativen VM-Moduls im `Vm/`-Verzeichnis der Runtime. Dies überschreibt den Build-Zeit-VM-Pfad der Fixture; reguläre Runtime-LSP-/DAP-Programme behalten ihre native Standard-Factory bei.

Regenerieren Sie Dateisymbole mit dem [gemeinsamen Symbolgenerator](../../../../../../../../Resources/Assets/icons/README.md#regeneration). Builds kopieren das [gemeinsame 256px-Produkt-PNG](../../../../../../../../Resources/Assets/icons/veroscript-icon-256.png) in das Anzeigesymbol der Erweiterung.

Verwenden Sie den in `package.json` deklarierten Publisher; die GUI-Abhängigkeit muss mit der Identität der Basiserweiterung übereinstimmen. Liefern Sie die Root-README als Detailseite der Erweiterung ohne Links zu ausgeschlossenen Repository-Dateien aus. Nur `extension/readme.md` ist vom Dokumentationsfilter für funktionale Pakete ausgenommen. Die Veröffentlichung im Marketplace erfordert Zugriff auf diesen registrierten Publisher sowie abgeschlossene Abnahmekriterien; eine Manifeständerung registriert den Publisher nicht.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
