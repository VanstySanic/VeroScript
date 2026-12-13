# Implementierungsvertrag für verwalteten Speicher

Der Kern besitzt die Speicherdienste in `Public/VeroScriptMemory.h` und `Private/Memory/`. Das Compiler-Lowering liegt in `Private/Compiler/VeroScriptCompilerMemory.cpp`, der Ausführungs-Dispatch in `Private/ExecutionSupport/VeroScriptVmMemory.cpp`. `stdlib/memory.vs` ist ein Moduleinstieg, keine zweite Implementierung. Adapter müssen diese Dienste teilen und dürfen weder unabhängige Identitätsregister anlegen noch Eigentumsprüfungen abschwächen.

## Invarianten und Verifikation

Prüfen Sie vor dem Zugriff auf eine Payload die vertrauenswürdige Herkunft des Handles. Objektidentität nutzt schwache Eigentumsinformationen und darf weder die Lebensdauer verlängern noch eine wiederverwendete Adresse mit dem alten Objekt verwechseln. Regionen halten einen gemeinsamen Eigentümer; Ansichtsdeskriptoren enthalten Offset, Länge, Generation und Nur-Lese-Art. `FMemoryContext` besitzt eine Zugriffsdomäne; Worker-Kontexte teilen die Kontingentabrechnung und besitzen unterschiedliche Eigentümer-Threads. Ein zurückbehaltenes aufrufbares Objekt, das auf einem anderen Thread erlaubt ist, kann diese Domäne dennoch nicht übertragen.

Jede Operation – einschließlich eines Bereichs der Länge null – validiert Domäne, Generation, Grenzen und Schreibberechtigung. Eigenes Wachstum verbucht beide Allokationen vor dem Commit. Massenoperationen prüfen die Ausführungssteuerung alle 64 KiB und belasten `ceil(bytes/64)`; skalare Schreibzugriffe prüfen, bevor Bytes berührt werden. Leases verhindern strukturelle Änderungen und konkurrierende Byte-Zugriffe. Freigabe-Callbacks laufen außerhalb von Kern-Locks, genau einmal, und dürfen keine Ausnahmen werfen.

## Host-Integration und Grenzwerte

Verwenden Sie `VeroScriptMemory.h` mit einem persistenten `FMemoryContext` oder `GetMemoryContext()` einer C++-Session. Die C-ABI nutzt `vs_interop_memory_*` mit genau einer Session oder einem aktiven Aufrufkontext. Das bestehende `vs_interop_buffer` bleibt ein separater Puffer für Serialisierungsergebnisse.

Externe Registrierung überträgt die Freigabeverantwortung nur bei Erfolg. Jeder Alias teilt die Invalidierung. Lese-/Schreib-Leases schließen konkurrierende Zugriffe und strukturelle Änderungen mit `Busy` aus. Geben Sie das opake Token nach Abschluss der nativen Arbeit genau einmal frei; die Freigabe funktioniert auf jedem Thread und nach Zerstörung der Session. Der abschließende externe Callback läuft außerhalb von Kern-Locks und darf nicht werfen. Ein ohne Lease bezogener Zeiger ist lediglich eine Momentaufnahme.

`MaxBufferBytes` begrenzt jede einzelne Kapazität bzw. externe Länge; `MaxRetainedBytes` zählt die gesamte eigene Kapazität zuzüglich entliehener Bytes, einschließlich alter und neuer Allokationen während des Wachstums. Null bedeutet unbegrenzt. `OwnedBytes`, `BorrowedBytes` und `PeakOwnedBytes` schließen VM-/Objektmetadaten aus. `Run`, `Clear` und Reload setzen die Buchhaltung für gehaltene Bytes nicht zurück. Worker-Kontexte teilen das Budget, besitzen jedoch getrennte Zugriffsdomänen. Regionen können nicht über Task-Captures, Argumente, Rückgabewerte oder Kanäle übergeben werden.

C#: `session.Memory`, `SetMemoryLimits`, `using var lease = memory.AcquireLease(bytes, true)`. Python: `session.memory`, `set_memory_limits`, `with memory.acquire_lease(bytes, write=True) as lease`; geben Sie exportierte `memoryview`-Objekte frei, bevor Sie das Lease schließen. Beide Bindings fixieren externe Puffer bis zur abschließenden Freigabe von Region und Lease. Native Callbacks fragen ursprüngliche `ref`/`const`-Ref-Ziele über `vs_interop_memory_call_argument_address`, C# `context.GetArgumentAddress` oder Python `current_memory().argument_address` ab. Per-Wert gemarshalte Kopien liefern `Unsupported`.

## Backends und Debugging

VM und Mixed werden unterstützt. AsmJit lehnt adresssensitive Funktionen oder Kern-Speicher-Memberfunktionen vor dem Eintritt ab und nutzt den bestehenden VM-Fallback; eigentliche Speicher-Builtins nutzen Kerndienste. Die Ausführungssteuerung behält ihre bestehende VM-Richtlinie. Eigenständiges C++-/C#-/Python-AOT weist tatsächliche Speichernutzung ab; ein ungenutzter `memory`/`core`-Import ist erlaubt. Bytecode und Pakete speichern Operationen, niemals native Zeiger, Lease-Tokens oder Identitätsregister. Standard-Objekt-Snapshots weisen verschachtelte Regions-Handles ab; persistieren Sie explizite Byte-Snapshots oder verwenden Sie einen expliziten Serialisierer.

Pausiertes Debugging zeigt Kern-Speichermetadaten an. DAP-`variablesReference` bleibt ein Protokollbezeichner; beliebiges `readMemory`/`writeMemory` ist nicht aktiviert. Android-JNI- und iOS-Runner nutzen Core wieder und deaktivieren native Adressen standardmäßig. Direkte C#-/Python-Sessions erfordern explizite Host-Kontingent- und Fähigkeitskonfiguration. Wasm verwendet `bigint`-IDs/-Längen/-Grenzwerte und instanzeigene Regionen; Lease-Callbacks bauen Ansichten auf den linearen Speicher nach Heap-Wachstum neu auf. Wasm-Host-Regionskontingente sind getrennt von Skript-Session-Kontingenten (standardmäßig 16 MiB pro Region / 32 MiB gehalten).

Halten Sie `memory.json` in allen registrierten Core-Gebietsschemaverzeichnissen mit stabilen IDs und identischen Schlüsselmengen konsistent. Testen Sie eigenen/externen Speicher, Identität, Ablauf von Ansichten, Grenzwerte, belegte Leases, Callback-Eigentümerschaft, threadübergreifende Freigabe, Session-Abbau, Reload, Snapshots, Worker-Einschränkungen und Backend-Ablehnung. Führen Sie die Core-/Cpp-/Interop-Speichertests, Binding-Speicherverträge, Gebietsschema-Bereitstellungstests und Dokumentationsprüfungen aus. Web-Tests müssen Heap-Wachstum und den Ausschluss interaktiver Eingaben abdecken; mobile Geräteabnahme bleibt separat.


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory-runtime.md) · [de-DE](memory-runtime.md) · [es-ES](../es-ES/memory-runtime.md) · [fr-FR](../fr-FR/memory-runtime.md) · [it-IT](../it-IT/memory-runtime.md) · [ja-JP](../ja-JP/memory-runtime.md) · [ko-KR](../ko-KR/memory-runtime.md) · [pt-BR](../pt-BR/memory-runtime.md) · [ru-RU](../ru-RU/memory-runtime.md) · [zh-CN](../zh-CN/memory-runtime.md) · [zh-TW](../zh-TW/memory-runtime.md)
