# Technische Dokumentation des VeroScript-Kerns

[Austauschbare VM-Backends](vm-backends.md)

Dieses Verzeichnis dokumentiert den Sprachkern und seine native Implementierung. Es richtet sich an Maintainer und Modulautoren. Es ist weder ein Sprach-Tutorial noch ein Benutzerhandbuch für die Laufzeit. Die öffentlichen Header und Tests definieren den unterstützten Vertrag; dieses Dokument hält die Architektur und die Regeln fest, die bei Änderungen an der Implementierung sichtbar bleiben müssen.

## Pipeline

Der Kern besitzt das Sprach-Frontend, den AST, Diagnosen, Modullader, Präprozessor, semantischen Compiler, Bytecode, VM, Codegenerierung, JIT, Pakete, Reflexion, Host-Bindings, externe Serialisierung, Nebenläufigkeit, Debugging, Hot Reload und Gebietsschema-Auswahl. Die reguläre Pipeline lautet:

1. Quelldateien, Overlays, Importe und Paketeingaben auflösen.
2. Tokenisieren und vorverarbeiten unter Beibehaltung der Quellpositionen.
3. Deklarationen, Ausdrücke, Anweisungen, Typen und Metadaten in das öffentliche AST-Modell parsen.
4. Semantische Analyse, Typauflösung, Überladungs- und Generik-Verarbeitung, Eigentums-/Lebensdauerprüfungen sowie Modulsichtbarkeitsprüfungen durchführen.
5. Bytecode und Debug-Metadaten erzeugen, anschließend Paket-/Modulinformationen verknüpfen.
6. Über die VM oder ein durch Richtlinie ausgewähltes JIT-Backend ausführen.

Ein Fehler in jeder Phase muss strukturierte Diagnosen und Quellpositionen bewahren; er darf niemals stillschweigend ein anderes Programm erzeugen.

## Laufzeitinvarianten

`VeroScriptVm`, `FValue`, Objekt-/Container-Handles, Funktionswerte, Host-Werte und Referenzen bilden ein einheitliches Eigentumsmodell. Zerstörung, Referenzen, Mutationsereignisse, externe Serialisierung und gehaltene aufrufbare Objekte müssen Objektidentität und Lebensdauer bewahren. Ein Container-Mutations-Callback beobachtet eine abgeschlossene Mutation; eine Ausnahme aus dem Callback macht die Mutation nicht rückgängig.

Skript-Globals und statische Klassenfelder sind pro nativem Worker isoliert. Kanäle sind die explizite synchronisierte workerübergreifende Fähigkeit. Task-Register und Task-IDs sind workerlokal. Erstellerthread-Einschränkungen für Sessions und gehaltene aufrufbare Objekte sind Teil des Einbettungsvertrags.

## Ausführungs-Backends

Siehe [Kernarchitektur und Kompilierungspipeline — Backend-Auswahl](architecture-and-pipeline.md#core-vm-ownership).

## Öffentliche und private Grenzen

`Public/` ist die unterstützte native Include-Oberfläche. `Private/` enthält Compiler-, Parser-, VM-, JIT- und Implementierungsdetails. Externe Konsumenten und Sprachadapter müssen öffentliche Header verwenden. Eine kleine Menge von Quellbaum-Einbettungs-, Tooling- und AOT-Implementierungszielen erhält private Include-Pfade explizit über CMake; dabei handelt es sich um geprüfte Friend-Abhängigkeiten, nicht um eine installierte oder unterstützte API, und diese Positivliste darf nicht beiläufig wachsen.

Das native C++-SDK ist ein build-abgestimmter Vertrag für statische Bibliotheken: Konsumenten bauen exakt mit denselben Headern, derselben Bibliothek, Architektur, Laufzeit und Build-Identität neu. Build-übergreifende C++-Binärlayout-Kompatibilität wird nicht zugesichert. Die stabile Prozess-ABI ist die C11-Oberfläche `VeroScriptInterop`. Änderungen an öffentlichen C++-Layouts, Enum-Werten, Bytecode-Formaten, Host-Binding-Datensätzen, Diagnose-IDs oder Paketmetadaten erfordern dennoch eine Kompatibilitätsprüfung.

## Lokalisierung und Assets

Der Kern lädt Laufzeit- und Tooling-Kataloge aus dem gemeinsamen Lokalisierungs-Asset-Stammverzeichnis und verwendet kanonische BCP-47-Verzeichnisnamen. Die Gebietsschema-Erkennung ist verzeichnis- und katalogbasiert; die Anzahl der Gebietsschemata ist keine Kompilierzeitkonstante. Quellbezeichner, Diagnose-IDs, JSON-Schlüssel, API-Namen, Pfade, Versionswerte und Codebeispiele sind technische Tokens und werden nicht lokalisiert.

## Session, Pakete und Host-Bindings

Die öffentliche Session-Oberfläche trennt das Laden von Quelltext/Dateien/Paketen, Kompilieren ohne Commit, Committen eines kompilierten Moduls, Ausführen, Leeren und Neuladen. Dateibasiertes Neuladen bewahrt den Reload-Quellpfad; Quell-Overlays erzeugen keinen Reload-Pfad. Das Paketladen validiert die Anwendungs-/Bibliotheksform, bevor das Paket zum geladenen Modul wird. Hot Reload ist opt-in und bewahrt den Zustand, den die Implementierung explizit als neuladbar markiert; ein fehlgeschlagenes Neuladen stellt den ausstehenden Rollback-Zustand wieder her, statt das funktionierende Modul durch ein Teilergebnis zu ersetzen.

Die Registrierung von Host-Bindings wird über den Katalog gestaffelt: Native Funktionen, Host-Typen, generische Host-Typ-Templates und Instanziierungen, Member, Operatoren, Clone-Callbacks, vererbbare Typen, bereichsbezogene Enums und Unterklassen-Factories werden vor der Verwendung validiert. Die Reflexion zählt geladene Typen, Felder, Instanzmethoden, freie Funktionen, Globals, Enums und Schnittstellen auf, ohne private Compiler-Strukturen offenzulegen.

Der Modullader ist ebenfalls eine öffentliche Integrationsgrenze. Importpfade, implizite Importe, Suchstammverzeichnisse der Standardbibliothek, Quell-Overlays, `-D`-Definitionen, vordefinierte Makros, Host-Typnamen, Richtlinie für zirkuläre Importe und projektweite Zugriffsrichtlinie sind explizite Eingaben. Normalisierte Präprozessor-Einstellungen fließen in den Quell-Fingerabdruck ein. Das Hinzufügen eines Standardbibliotheks-Stammverzeichnisses kann einen benachbarten `localization/`-Baum zusammenführen, sodass eine paketierte Standardbibliothek und ihre Diagnosen eine einzige Ressourceneinheit bleiben statt zweier unverbundener Pfade.

Bytecode-Metadaten umfassen mehr als ausführbare Instruktionen. Das Modulformat bewahrt Schnittstellen, bereichsbezogene Enums, Deklarationsmetadaten, Referenzparameter-Flags, Closure-Capture-Schemas, Ausnahmebereiche, globale Initialisiererbereiche, Paketeigentümerschaft, exportierte Deklarationen und eingebettete Template-Module. Diese Datensätze unterstützen Reflexion, Hot Reload, quellfreies Paketladen und Tooling; eine Codegen-Optimierung darf sie nicht verwerfen, wenn das entsprechende Verhalten beobachtbar ist.

## Detailseiten

- [Kernarchitektur und Kompilierungspipeline](architecture-and-pipeline.md)
- [Kernausführung, Zustand und Pakete](execution-and-state.md)
- [Kern-JIT und Nebenläufigkeit](jit-and-concurrency.md)
- [Kern-Build und Laufzeit-Assets](build-and-assets.md)

## Ausführungssteuerung und JIT-Beobachtbarkeit

Die VM stellt kooperative Ausführungssteuerung über `FExecutionLimits`, `FExecutionControl` und `FScriptCapabilities` bereit. Instruktions- und Echtzeitlimits verwenden null für unbegrenzte Ausführung. Abbruch ist kooperativ: `RequestCancel` markiert das gemeinsam genutzte Steuerungsobjekt, kann jedoch keinen nativen oder verwalteten Callback zwangsweise beenden, der bereits auf dem Host-Thread läuft.

Die Fähigkeitsrichtlinie steuert Seiteneffekte der Standardbibliothek wie Datei-, Umgebungs-, Konsolen- und Task-Operationen. Eine aktive Einschränkung muss von der VM durchgesetzt werden und darf nicht durch JIT-Code umgangen werden. Das angeforderte Backend ist `Vm`, `Mixed` oder `Jit`; Debugger-Anbindung, beibehaltene Initialisierungsbereiche, begrenzte Bereinigung und Ausführungssteuerung, die Interpreter-Durchsetzung erfordert, wählen den effektiven VM-Pfad.

JIT-Richtlinie und `FJitStats` sind öffentliche Beobachtbarkeitsverträge. Statistiken unterscheiden Kompilierung, Cache, Dispatch, Fallback/Fehler, Budget, Einstiegsart und Fast-Path-Aktivität. Nicht unterstützte Kompilierung ist eine normale Fallback-Entscheidung, keine Sprachdiagnose, solange die Ausführung selbst nicht fehlschlägt.

## Aktualisierungen am Compiler-Modell

Das Parser-/Compiler-Modell bewahrt nun statische Typmodifizierer und statische Datenmember als modul-eigene zugrunde liegende Globals. Statischer Zugriff löst über die deklarierende Typhierarchie und Schnittstellen auf, während generische Instanziierungen ihren eigenen substituierten statischen Speicher erhalten. Einschränkungen für statische Typen sind semantische Regeln, die vom Compiler durchgesetzt werden, keine Emitter-Konvention.

Der AST bewahrt außerdem Lambda-Capture-Metadaten, generische Typparameter und Schranken, Aliase, Deklarationsannotationen sowie Quellbereiche, die für Diagnosen und Tooling benötigt werden. Jeder Absenkungspfad, der den AST konsumiert, muss diese Identitäten und Quellpositionen bewahren; nicht unterstützte Capture- oder Generik-Formen müssen explizit fehlschlagen, statt angenähert zu werden.

## Maßgebliche Quellen

Verwenden Sie `Public/`, den zugehörigen Verantwortungsbaum `Private/`, das Core-CMake-Ziel, fokussierte Laufzeit-/Compiler-/VM-/JIT-Tests sowie die bereitgestellten Standardbibliotheks- und Lokalisierungs-Assets. Aktualisieren Sie dieses Dokument bei jeder Änderung an semantischem Verhalten, Ausführungsrichtlinie, Eigentumsmodell, öffentlicher ABI, Bytecode-/Paketformat, Diagnosen oder dem Laden von Laufzeit-Assets.

- [Lokalisierungsressourcen und Bereitstellung](localization-and-resources.md)

- [Implementierungsvertrag für verwalteten Speicher](memory-runtime.md)

- [Kompilierungsverarbeitung und Quellmetadaten](compile-processing.md)
- [Skript-Kompilierungserweiterungen](script-compile-extensions.md)

- [Laufzeitvertrag für Anwendungs-i18n](i18n-runtime.md)

- [Modulumgebungen und native Erweiterungen](module-environments.md)

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
