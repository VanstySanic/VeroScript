# Interop-ABI und Lebensdauer

`VeroScriptInterop` ist eine C11-kompatible Prozess-ABI. Der öffentliche Header definiert opake Handles für Sessions, Werte, Callables, Pakete, Puffer, Aufrufkontexte, Abfangen (Interception), generische Host-Typen und externe Serialisierung.

## Auswahl des VM-Backends

`VS_INTEROP_CAP_VM_BACKEND_SELECTION` macht `vs_interop_session_set_vm_backend` und `vs_interop_session_get_vm_backend_info` auffindbar. Das Standard-Interop-Produkt bindet explizit die statische Bytecode-VM ein; benutzerdefinierte Builds können `VEROSCRIPT_INTEROP_DEFAULT_VM=OFF` verwenden und eine passende externe VM auswählen. Diese Auswahl ist unabhängig von der VM-/Mixed-/JIT-Richtlinie. Setzen Sie sie auf dem inaktiven Ersteller-Thread vor der Ausführung; ein leerer Pfad hebt sie auf. Ein fehlgeschlagener Wechsel behält die vorherige Auswahl bei. Core friert die Auswahl ein, sobald eine Ausführung festgeschrieben wird – einschließlich JIT-Ausführung; `vs_interop_session_clear` taut sie nicht wieder auf.

Initialisieren Sie `struct_size` der Ausgabe. Fehlgeschlagene Metadatenabfragen erhalten die Ausgabe unverändert. `VS_INTEROP_VM_SELECTED` und `VS_INTEROP_VM_FROZEN` beschreiben die Domäne; `VS_INTEROP_VM_CAP_*` beschreibt Backend-Fähigkeiten. Textansichten bleiben bis zur Ersetzung oder Zerstörung der Session gültig; eine statische Auswahl hat ein leeres `library_path`. ApplyConfig behält die Auswahl bei, und Skript-Kompiliererweiterungen erben die Session-VM.

## Version und Status

ABI-Version, semantische Runtime-Version, Fähigkeitsbits, Ausführungs-Backend, Ausführungsmodus, Paketart, Wertart und Statuscodes sind getrennte Felder. Die ABI-Abfragefunktionen melden sie separat. Ein Binding darf einen ABI-Wert nicht als Produktversion anzeigen oder vergleichen.

Die aktuelle `VS_INTEROP_ABI_VERSION` ist `0x00000102` (0.1.2), kodiert als `(major << 16) | (minor << 8) | patch`: 16 Bit für Major und je 8 Bit für Minor und Patch. C#- und CPython-Adapter verlangen exakte Übereinstimmung; Fähigkeitsbits und über `struct_size` geregelte Anhängefelder heben diese Versionsprüfung nicht auf. Prüfen Sie ABI-Änderungen unabhängig von der Paketversion jedes Geschäftsbereichs.

Jede Operation gibt, wo anwendbar, einen ABI-Status zurück. Der Last-Error-Puffer dient Fehlern auf Operationsebene; strukturierte Diagnosen werden über die Session-Diagnose-APIs gelesen und erst an der Darstellungsgrenze formatiert.


### Abschluss verschachtelter nativer Callbacks

Verwenden Sie denselben C-Header und dasselbe Bibliotheks-Release. Dynamische Bindings rufen zuerst `vs_interop_get_abi_version` auf und verlangen exakt `0x00000102`. Der C-Header bildet betroffene Quellnamen auf physische `_abi102`-Exporte ab. Dynamische Importe nutzen die exportierten Namen im [Manifest](../../../../Private/VeroScriptInterop.def). Initialisieren Sie jedes größenversionierte Argument mit der aktuellen Strukturgröße.

Sowohl `vs_interop_call_context_invoke_function` als auch `vs_interop_call_context_invoke_callable` nehmen nach dem optionalen Rückgabeslot einen erforderlichen Zeiger `vs_interop_nested_result*` entgegen. Der Aufrufer ist Eigentümer dieses 16-Byte-Ergebnisses. Initialisieren Sie dessen `struct_size` auf `sizeof(vs_interop_nested_result)`.

- `OK + RETURNED` veröffentlicht den Rückgabewert sowie Ersetzungen veränderbarer `ref`-Argumente.
- `OK + EXITED` trägt den exakten Skript-Exitcode einschließlich null. Rückgabe- und `ref`-Slots behalten ihre Werte. Ein nachfolgender verschachtelter Aufruf meldet denselben ausstehenden Exit, ohne einen weiteren Skript-Frame zu starten. Der native Callback kann ohne eigenen Rückgabewert abschließen.
- Ein fehlschlagender Aufruf meldet `FAILED`, sobald die Eingangsvalidierung bestanden ist, und bewahrt Rückgabe- und `ref`-Slots. Ungültige Eingangsargumente bewahren das Ergebnis ebenfalls.

Bindings mit einer reinen Wert-Komfort-API propagieren den Exit über den Kontrollflussmechanismus ihrer Host-Sprache. Das äußere Session-Ergebnis meldet den Skript-Exit. Sein Erfolgsstatus ist unabhängig vom Exitcode.

## Eigentum

Opake Handles sind je nach Funktion explizite Eigentümer oder geliehene Referenzen. Zeichenketten- und Byte-Ansichten sind nicht besitzend. Von der ABI zurückgegebene Puffer müssen mit der passenden Pufferfunktion zerstört oder kopiert werden, bevor ihr Eigentümer freigegeben wird. Callback-Kontexte und geliehene Aufzählungswerte sind nur für den dokumentierten Aufruf gültig.

Der C-Header wird sowohl in C als auch in C++ kompiliert und gelinkt; Aufrufkonvention, Strukturlayout, Enum-Werte, Nullbarkeit und Symbolnamen sind daher Teil der ABI. Additive Funktionen erfordern dennoch synchronisierte Aktualisierungen von Header, Implementierung, Tests und Adaptern.

## Eigentum an Host-Protokollen

Host-Werte behalten native Klon-, Gleichheits- und Hash-Brückenmetadaten, nachdem ihre Quell-Session geschlossen wurde. Die Lebensdauer fremder `user_data` bleibt in der Verantwortung des Hosts. Nach der Protokollregistrierung kann `vs_interop_session_retain_callback_user_data` diese Lebensdauer auf die passenden Protokollbrücken übertragen. Eigentum wird nur bei `OK` übertragen; nicht zugeordnete Daten, doppelte Übertragungen, Null-Freigabefunktionen und abgelehnte Aufrufe rufen die Freigabefunktion nicht auf. Die Freigabefunktion läuft exakt einmal, nachdem die Session und ihr letzter zugehöriger Host-Wert ihre Brücken freigegeben haben – möglicherweise auf einem anderen Thread. Dieser additive Export bewahrt bestehende C-Strukturlayouts und ABI-Version 0.1.2.

## Erweiterung für den Session-JIT-Cache

Übergeben Sie die vollständige aktuelle Struktur `vs_interop_jit_policy`. Setzen Sie `reuse_session_code` auf 1, um die Wiederverwendung zu aktivieren, oder auf 0, um sie zu deaktivieren.

Die Wiederverwendung behält kompilierten Code für geeignete Ausführungen einschließlich persistenter Sessions bei. Sie erfordert ein kompatibles Backend und eine stabile Binding-Revision. Änderungen an Interzeptoren oder Mutations-Callbacks machen beibehaltenen Code ungültig. Das effektive VM-Backend umgeht diesen Cache. Gesteuerte Ausführung darf einen kompatiblen gesteuerten Backend-Cache einschließlich seiner Governance-Identität beibehalten; wiederholte Aufrufe verbrauchen ein kumulatives Kompilierungskontingent. Policy-Budgets von null für Kompilierversuche bzw. zwischengespeicherte Einträge bedeuten unbegrenzt für diese Zähler; Grenzen für beibehaltenen nativen Code und Payloads begrenzen den Kontext weiterhin. `vs_interop_session_set_jit_cache_limits` macht den aktuellen Kontext ungültig. Die Standardwerte für nativen Code und vollständige Payload betragen 8 MiB und 32 MiB; null lässt keine beibehaltenen Ressourcen dieser Art zu.

Gesteuerter Mixed-Modus nutzt standardmäßig die VM. `enable_controlled_mixed` aktiviert den opt-in nach Vermessung der Ziel-Workload; explizite JIT-Auswahl ist davon unabhängig. Das gewählte Backend meldet `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION`; tatsächliche gesteuerte native Einstiege werden über `controlled_native_executions` gemeldet. Nicht unterstützte oder VM-bevorzugte Einstiege behalten die kooperativen Prüfungen von Core auf dem VM-Pfad bei.

`vs_interop_session_get_jit_cache_stats` meldet kumulative Kompilierversuche, bereinigte beibehaltene Bytes und das Ressourcenlimit-Latch für den aktuellen Kontext. Dies unterscheidet sich vom Delta des letzten Laufs aus `vs_interop_session_get_last_jit_stats` und ist kein Prozess-Spitzenwert-Speicherlimit. Änderungen an Policy, Limits, Backend, Modul oder relevanter Host-Observability können den Kontext ungültig machen und seine Statistiken zurücksetzen.

## Neue Kontext- und Kanalverträge

Kanaloperationen nutzen den Wert-Handle-Vertrag und verwandeln einen Wert nicht in ein geliehenes Callback-Objekt. Blockierende, zeitbegrenzte und nicht blockierende Operationen besitzen unterschiedliche Symbole und Ergebnissemantiken; `close` ist der Synchronisationspunkt für wartende Aufrufe. Hosts dürfen aus einem unbeteiligten `VeroScriptStatus`-Wert kein Timeout- oder Geschlossen-Ergebnis ableiten.

Kontextzeiger für generische Host-Typen, Aufrufe, Interception und externe Serialisierung sind für die Dauer ihres Callbacks geliehen. Ihre Zugriffsfunktionen, Mutatoren, Fehler-Setter und Fortsetzungs-/Aufruffunktionen sind nur gültig, solange dieser Callback aktiv ist. Nach der Rückkehr darf kein Kontextzeiger, keine Argumentansicht, keine Feldansicht und keine Byte-Ansicht behalten werden. Eine Callback-Ausnahme oder ein Host-Fehler muss vor der Rückkehr in den Fehlerkanal des Kontexts überführt werden.

Callable-Handles besitzen explizite Operationen für Retain, Gültigkeit, Aufruf und Zerstörung. Aufruf nur auf dem Eigentümer-Thread und Weak-`this`-Erfassung sind unabhängige Optionen; sie machen eine Session nicht allgemein threadsicher. Bytes externer Serialisierer und Werte von Referenz-Besuchern müssen kopiert werden, wenn der Host sie nach dem Callback benötigt. Diese Regeln gelten gleichermaßen für C-, C++- und verwaltete Adapter.


<a id="localization-abi"></a>

## Lokalisierungs-ABI

`vs_interop_locale_translate` reserviert einen modulverwalteten Puffer mithilfe normaler Locale-Initialisierung und Prozess-Sprachauswahl. Unbekannte Bytes, einschließlich NUL, bleiben erhalten; ungültige Eingaben leeren die Ausgabe. Zerstören Sie den Puffer auf jedem Pfad. Halten Sie den C-Header und die `.def`-Exporte synchron und prüfen Sie native Validierung sowie lokalisierte Ersetzungen. Ein Speicherallokationsfehler kann einen englischen Fehler-Fallback behalten.

## Veröffentlichungsprüfungen

Sowohl eigenständige als auch vollständige Release-Paketierungen von Interop kompilieren und starten den C11-Header-Test gegen das bereitgestellte SDK und linken jede öffentliche Funktion. Ein fehlender Export oder Importbibliotheks-Eintrag lehnt das Paket ab. Das externe Beispiel akzeptiert `VEROSCRIPT_SDK_ABI_TEST_SOURCE`, um diese Prüfung zu aktivieren. Linux-Shared-Library-Tests injizieren zusätzlich Allokationsfehler in den Reflexions-Fehlerpfad ungeladener Module und verlangen `OUT_OF_MEMORY`, ohne dass eine Ausnahme die C-ABI verlässt; der gewöhnliche Fall eines ungeladenen Moduls liefert `ENGINE_ERROR`.

Die Grenztests decken außerdem Allokationsfehler bei kalten Versionsabfragen (leere Ansicht, erfolgreicher Neuversuch), fehlgeschlagene Serialisierer-Ersetzung (vorherige Bytes erhalten), allokationsfreie Multiset-Zählungen sowie den ursprünglichen Fehlerstatus des Speicherschutzes ab. Ein Allokationsfehler bei UTF-16-Ansichten liefert `OUT_OF_MEMORY`, ohne Ausgabeparameter zu ändern; ein erneuter Versuch bewahrt alle Code-Units, und spätere Lesezugriffe verwenden die zwischengespeicherte Ansicht wieder.

Übergeben Sie die vollständige aktuelle Struktur `vs_interop_session_options`, wenn Optionen angegeben werden. Abfrage- und Steuerungs-Callbacks beschreiben Terminal-Operationen. Der optionale Schreib-Callback erhält die exakten UTF-8-Bytes. Es gelten die Lebensdauer- und Worker-Thread-Regeln für Callbacks. Die erweiterten Tests führen native, Interceptions- und Mutations-Callbacks aus Skript-Destruktoren während des endgültigen Session-Abbaus aus. Host-Callback-Daten müssen bis zum Abschluss der Zerstörung am Leben bleiben.

Makro-Regressionen nutzen die öffentliche C-ABI, um eine Bibliothek mit re-exportierten Objekt-, Funktions- und variadischen Makros sowohl mit als auch ohne Debug-Stripping zu bauen, zu parsen, zu importieren und auszuführen. Sie prüfen bedingte Build-Zeit-Exporte, Aufrufer-Expansion, Isolation privater Makros, physische Importfehler-Positionen sowie die Ablehnung von `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4`-Payloads durch den aktuellen `VSBC`-Reader.

Der installierte native Annotations-SDK-Test prüft die Validierung eingefrorener Registries, unabhängiges Retain/Release des Dienstes, Erhalt über ApplyConfig, Ersteller-Thread-Prüfungen und Konfigurations-Wiedereintritt aus Prozessoren und Freigabe-Callbacks. Er generiert und ruft eine Methode auf, prüft alle vier Diagnoseschweregrade sowie die Auswahl des Primärfehlers und bestätigt, dass das Löschen des Dienstes die Generierung deaktiviert. Der native Ersteller erfordert das passende Core-C++-SDK; die fünf hinzugefügten C-Exporte bewahren ABI 0.1.2 und bestehende Diagnoselayouts.

Der Test prüft außerdem das Kopieren und Zerstören von Dienst-Funktoren während ApplyConfig: Konfigurations-Wiedereintritt wird abgelehnt, Allokationsfehler liefern `OUT_OF_MEMORY`, ohne den installierten Dienst zu verlieren, und ein erfolgreicher Neuversuch löscht veraltete Fehler.

Regressionsprüfungen lehnen zudem gewöhnliche Funktionsaufrufe, Ausführung und Quellersetzung aus diesen Kopier-/Zerstörungs-Callbacks ab und bewahren das geladene Programm. Ungültige Konfigurationsdeskriptoren werden vor dem Kopieren der Dienst-Funktoren validiert, sodass Lebenszyklus-Callbacks den ursprünglichen Validierungsfehler nicht ersetzen können. Aufrufe über den nativen Callback-Kontext bleiben für unterstützte verschachtelte Skriptausführung verfügbar.

Zusätzliche Regressionen belegen das Ergebnis vor einem abgelehnten Wiedereintritt mit alten Erfolgs-/Exit-Flags und prüfen ein frisches Fehlerergebnis sowie Session-Diagnosen, einschließlich Aufrufen mit NULL-Ergebnisausgabe. Abgelaufene Callables melden einen Fehler, ohne den Rückgabewert zu verändern. Während der synchronen Session-Zerstörung bleibt der opake Wrapper allokiert, bis die finalen Callbacks beendet sind, während die Session als geschlossen markiert ist; Session-API-Zugriffe aus Callbacks und wiederholte Zerstörung werden sicher abgelehnt. Nach Rückkehr von Destroy ist das Handle ungültig. Verzögerter Abbau aus einem aktiven Aufruf erfordert, dass Callback-Daten bis zur Rückkehr dieses Aufrufs am Leben bleiben.

Host-Protokolldaten können mit `vs_interop_session_retain_callback_user_data` übertragen werden. Nur Erfolg überträgt Eigentum; der Freigabe-Callback läuft einmal nach der letzten besitzenden Registry-/Wert-Referenz, möglicherweise nach dem Session-Abbau auf einem anderen Thread. Spätere gewöhnliche und generische Protokolle, die diese Daten teilen, nutzen deren Eigentümer wieder. Regressionstests decken entkommene kopierte Werte, finale Freigabe auf fremden Threads sowie Allokationsfehler gefolgt von sicherem erneutem Versuch der Member-Registrierung ab.

## Allgemeine und skriptbasierte Kompilierverarbeitung

`VS_INTEROP_COMPILE_CAP_GENERAL_PROCESSING` kennzeichnet den nativen Dienst in `VeroScriptInteropCompileProcessing.h`. Erstellen Sie ihn mit `CreateCompileProcessingService` und einer eingefrorenen `FCompileProcessorRegistry`; Retain/Release erzeugen unabhängige opake Handles. `vs_interop_session_set_compile_processing_service` hängt dessen Konfiguration an; NULL entfernt sie. ApplyConfig behält den Dienst bei. Verwenden Sie passende native Core-/Interop-SDKs und halten Sie Prozessorcode und -daten bis zur endgültigen Freigabe am Leben. Das Setzen erfordert den inaktiven Ersteller-Thread; Wiedereintritt aus Prozessor- und Dienst-Kopier-/Freigabe-Callbacks wird abgelehnt.

`VS_INTEROP_COMPILE_CAP_SCRIPT_EXTENSIONS` kennzeichnet `vs_interop_session_set_script_compile_options`. Übergeben Sie die vollständige aktuelle `struct_size`. Stammverzeichnisse, optionale Registrierungseinträge, Konfiguration und erlaubte Verzeichnisse werden kopiert. Pfade/Eintragsnamen lehnen eingebettete NUL-Zeichen ab; doppelte Konfigurationsschlüssel, ungültige Zeiger-/Anzahl-Paare, reservierte Bytes und ungültige Booleans werden abgelehnt, ohne akzeptierte Optionen zu ersetzen. Grenzen sind 64 Stammverzeichnisse und 4096 Konfigurationseinträge bzw. erlaubte Verzeichnisse. Leere Registrierungseinträge wählen `register_extension`.

NULL stellt Core-Standardwerte wieder her: keine konfigurierten Stammverzeichnisse, Quellimporte aktiviert, 1.000.000 Instruktionen und 2.000 ms. Explizite Ausführungsgrenzen von null bedeuten unbegrenzt. Das Deaktivieren von Quellimporten erlaubt weiterhin konfigurierte Stammverzeichnisse. Normale Overlays/Import-/Stdlib-Pfade gelten; eine Erweiterung, die Stdlib-Quellen importiert, benötigt ein passendes Verzeichnis mit `compiler.vs`. Kompiliererweiterungen laufen auf einer isolierten VM, erben den Session-Abbruch und bleiben über ApplyConfig erhalten. Geschäfts-Bindings werden nicht implizit bereitgestellt. Generierte Geschäftspakete führen keine Producer-Erweiterungen aus; das Laufzeit-JIT führt generierten Geschäftscode aus.

C-Regressionen prüfen phasenübergreifenden Zustand, kopierte Eingaben, Generierung/Diagnosen, Rollback abgelehnter Eingaben, Budget- und Abbruchfehler, Wiederherstellung, Quellimport-Richtlinie und Paketausführung. Installierte native Konsumenten prüfen Dienstlebensdauer, Konfigurationserhalt sowie Wiedereintritt aus Callbacks, Kopien und Freigaben.

## Aufgelöste Modulumgebungen

`VS_INTEROP_CAP_MODULE_ENVIRONMENT` kennzeichnet die Umgebungsbrücke. Erstellen Sie mit passenden nativen Core-/Interop-SDKs eine unveränderliche `FModuleEnvironment` und kapseln Sie sie mit `CreateModuleEnvironment` aus `VeroScriptInteropModuleEnvironment.h`. C verwendet ausschließlich das opake Handle: `vs_interop_module_environment_retain` erzeugt ein weiteres besitzendes Handle, und jedes Handle wird einmal freigegeben. Eine konfigurierte Session behält den Snapshot, seine Ressourcen, native Code-Eigentümer und Abhängigkeitsverträge unabhängig bei.

`vs_interop_session_apply_config_with_environment(session, config, environment)` wendet eine vollständige Konfiguration an und wählt den Snapshot aus; NULL entfernt ihn. Das reguläre `vs_interop_session_apply_config` behält die aktuelle Auswahl bei. Beide erfordern den inaktiven Ersteller-Thread. Löschen Sie ein geladenes Programm, bevor Sie Snapshots wechseln. Ein Konflikt mit bestehenden lokalen Bindings liefert `ENGINE_ERROR`, bevor Konfiguration oder Abbruchzustand geändert werden. Ein von der Umgebung besessener Katalog lehnt lokale Binding-Änderungen mit `ENGINE_ERROR` ab; erstellen Sie einen kombinierten unveränderlichen Katalog in nativem Code. Eine Umgebung ohne Katalog erlaubt gewöhnliche C-Registrierung.

Zugeordnete Speicher-/Dateiquellen, Kompilierressourcen, Lokalisierungsdienste und exakte externe Abhängigkeitsprüfungen folgen dem Core-Umgebungsvertrag für Laden, Ausführung, Pakete und externes JIT. Diese Brücke konsumiert eine bereits aufgelöste Umgebung; sie installiert keine Pakete und sucht keine nativen Erweiterungen. Halten Sie veröffentlichte Callbacks unveränderlich und verwenden Sie passende native SDK-Binärdateien. Eigentümer können während der Konfiguration oder endgültigen Session-Zerstörung freigegeben werden; ihre Destruktoren dürfen keine Ausnahmen werfen, und Wiedereintritt in Konfiguration/Ausführung wird abgelehnt. Ein Allokations- oder interner Fehler während der Core-Anwendung erfordert weiterhin den erneuten Versuch einer vollständigen Konfiguration, bevor man sich auf ihre Einstellungen verlässt.

Eine Ablehnung bei der Backend-Auflösung liefert `ENGINE_ERROR`, bevor Konfigurations- oder Abbruchzustand festgeschrieben werden. Versuchen Sie es erneut mit einer gültigen Umgebung. Eine abgelehnte Hot-Reload-Einstellung liefert ebenfalls `ENGINE_ERROR`. Bleibt ein begrenzter Rollback bei `RESET_REQUIRED`, zerstören und erstellen Sie die Session vor jeder weiteren Ausführung neu.

<a id="interop-regression-targets"></a>

Zu den CMake-Gates des Moduls gehören `VeroScriptInteropTests`, `VeroScriptInteropExtendedTests`, `VeroScriptInteropTypeTests`, `VeroScriptInteropMemoryTests` und der C11-Test `VeroScriptInteropCHeaderTest`. Installierte native Konsumenten werden bei Aktivierung durch `VeroScriptInteropNativeSdkTests` abgedeckt. Halten Sie tatsächlich exportierte Symbole mit dem öffentlichen ABI-Manifest synchron und validieren Sie das separat bezogene C11-Beispiel gegen ein entpacktes SDK. Testen Sie Compiler-Dienst-Lebensdauer, Ablehnung falscher Threads, Callbacks und beibehaltene Werte mit dem passenden Core/VM. Protokollieren Sie tatsächliche Ergebnisse und Überspringungen; Quellabdeckung allein ist keine Release-Abnahme.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/abi-and-lifetime.md) · [de-DE](abi-and-lifetime.md) · [es-ES](../es-ES/abi-and-lifetime.md) · [fr-FR](../fr-FR/abi-and-lifetime.md) · [it-IT](../it-IT/abi-and-lifetime.md) · [ja-JP](../ja-JP/abi-and-lifetime.md) · [ko-KR](../ko-KR/abi-and-lifetime.md) · [pt-BR](../pt-BR/abi-and-lifetime.md) · [ru-RU](../ru-RU/abi-and-lifetime.md) · [zh-CN](../zh-CN/abi-and-lifetime.md) · [zh-TW](../zh-TW/abi-and-lifetime.md)
