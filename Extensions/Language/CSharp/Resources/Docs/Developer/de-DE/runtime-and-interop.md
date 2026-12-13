# C#-Laufzeit und Interop-Adapter

## Statistik typisierter Schleifen

`NativeTypedLoopExecutions` zählt Aufrufe nativer typisierter Schleifen-Kernel, einschließlich eines Aufrufs, der nach dem Melden eines quellseitig sichtbaren Laufzeitfehlers endet. Es handelt sich um einen Ausführungs-Beobachtbarkeitszähler, nicht um einen Erfolgszähler.

`VeroScriptCSharp` ist ein verwalteter Wrapper über `VeroScriptInterop`. Der Wrapper verantwortet ergonomische Konvertierungen, Leases, Callback-Wurzeln und verwaltete Ausnahmen; die C-ABI verantwortet das native Layout, Statuswerte und Lebensdauerregeln.

## Kompatibilitäts-Gate

`VeroScriptRuntime` stellt ABI-Version, semantische Laufzeitversion, Host-Plattform, Fähigkeitsbits, aktuelle Sprache, JSON der verfügbaren Sprachen sowie Lade- und Zusammenführungsoperationen für Kataloge bereit. `EnsureCompatible()` ist das verwaltete Einstiegs-Gate. ABI-Version und semantische Produktversion sind unterschiedliche Werte und dürfen niemals in einer angezeigten Versionszeichenkette kombiniert werden.

`EnsureCompatible()` vergleicht den vollständigen ABI-Wert mit `SupportedAbiVersion`, derzeit `0x00000102` (0.1.2). Jede Abweichung wirft `NotSupportedException`; eine übereinstimmende Hauptversion oder eine numerisch neuere ABI genügt nicht. Halten Sie `NativeMethods.AbiVersion`, den nativen Header, den öffentlichen API-Vertrag und die Paketdokumentation synchron, wenn sich die ABI ändert.

`LoadCatalogDirectory` ersetzt den Laufzeit-Katalogbaum nach der Validierung seiner `en-US`-Basis. `MergeCatalogDirectory` fügt den aktuellen Katalogen einen validierten Baum hinzu und kann explizit zulassen, dass bestehende IDs überschrieben werden. Ein verwalteter Host muss bewusst zwischen Ersetzen und Ergänzen wählen; er darf das Zusammenführen von Katalogen nicht durch Kopieren von JSON-Dateien in ein Ausgabeverzeichnis oder durch fest codierte Kulturlisten emulieren.

## Sitzung und Handles

`VeroScriptSession` besitzt das native Sitzungs-Handle und registrierte verwaltete Wurzeln. Sitzungsoperationen müssen den zugrunde liegenden Regeln für Leerlauf/Ausführung und den Erstellungs-Thread folgen. `VeroScriptValue` kann einen nativen Wert besitzen oder eine entliehene Ansicht innerhalb eines `BorrowScope` bereitstellen; entliehene Werte dürfen den Bereich nicht verlassen. `VeroScriptPackage` besitzt ein Paket-Handle, stellt Paketmetadaten und kanonische signierte Bytes bereit und verfolgt, ob das kompilierte Modul noch zum Laden verfügbar ist.

`VeroScriptCallable` zeichnet auf Anforderung einen Eigentümer-Thread auf. Die Freigabe während eines aktiven Aufrufs wird aufgeschoben, bis der native Aufruf das Handle freigibt. Dies schützt ausschließlich die Lebensdauer und macht Aufrufe über Thread-Grenzen hinweg nicht zulässig.

## Marshaling

Der Adapter marshalt explizit Ganzzahlen fester Breite, Gleitkommawerte, Wahrheitswerte, UTF-8-Zeichenketten, Wide-Strings, Enums, Host-Objekte, Puffer, Arrays, Maps, Sets, Queues, Stacks, Deques und Kanäle. UTF-8-/UTF-16-Hilfsfunktionen und native Puffer-Leases müssen das Besitzmodell bewahren und eine entliehene Ansicht kopieren, bevor ihr Eigentümer freigegeben wird.

Verwaltete Ausnahmen werden an nativen Callback-Grenzen abgefangen und in den ABI-Fehlerkanal überführt. Sie dürfen keinen C-Callback-Frame unverwaltet überschreiten.

## VM-Ausführungsdomänen

Siehe [C#-Sitzungen und Laufzeit — Unabhängige VM-Auswahl](../../User/de-DE/session.md#vm-execution-domain).

## Konfiguration, Abbruch und JIT

`VeroScriptConfiguration` wird vor dem Laden oder Ausführen einer Sitzung angewendet. Seine Ausführungsfelder sind `MaxCallDepth`, `MaxInstructions`, `TimeoutMilliseconds`, `EnableExecutionControl`, `CapabilityPolicyEnabled`, `AllowedScriptCapabilities` und `ExecutionBackend`, zusätzlich zu Quell-Overlays und Importrichtlinie. Nullwerte für Instruktions- und Timeout-Felder lassen das jeweilige Limit unbegrenzt. Wenn die Fähigkeitsrichtlinie aktiviert ist, steuern die erlaubten Flags die Nebenwirkungen der Standardbibliothek für Dateien, Umgebung, Konsole und Aufgaben; die VM muss eine Einschränkung durchsetzen, bevor ein JIT-Einstieg sie umgehen kann.

`RequestCancellation` markiert das native Ausführungssteuerungs-Objekt und kann sicher von einem Nicht-Eigentümer-Thread aus aufgerufen werden. Der Abbruch ist kooperativ und stoppt keinen Callback, der bereits in nativem oder verwaltetem Code läuft. `SetJitPolicy` wendet adaptive Kompilierungseinstellungen an und invalidiert wiederverwendbaren kompilierten Zustand. `GetLastJitStats` gibt das Delta des letzten Laufs zurück. Geeignete gewöhnliche `CallFunction`-Aufrufe verwenden standardmäßig kompilierten Code über frische VM-Instanzen hinweg wieder; globale Skriptvariablen und Objekte bleiben zwischen Aufrufen nicht erhalten. Setzen Sie `VeroScriptJitPolicy.ReuseSessionCode` auf `false`, um dies abzuschalten. Die Wiederverwendung erfordert ein effektives Nicht-VM-Backend und einen versionierten nativen Bindungskatalog. Änderungen an Bindungen, Beobachtern oder der Programmgeneration invalidieren beibehaltenen Code. Kontrollierte Ausführung kann einen Kontext mit übereinstimmenden Steuerungsanforderungen wiederverwenden. Nullwerte für Kompilierungsversuchs- oder Cache-Eintragsbudgets bedeuten unbegrenzte Anzahlen; Byte-Obergrenzen für beibehaltenen nativen Code und vollständige Nutzlasten gelten weiterhin.

Kontrollierte `Mixed`-Ausführung verwendet standardmäßig die VM. Aktivieren Sie `VeroScriptJitPolicy.EnableControlledMixed` erst nach Messung der Ziel-Workload. Die explizite Auswahl von `Jit` ist von diesem Schalter unabhängig. Nicht unterstützte oder VM-bevorzugte Einstiege behalten den kontrollierten VM-Fallback. Die Backend-Fähigkeit `ControlledExecution` meldet die Unterstützung, während `ControlledNativeExecutions` und `AotExecutions` tatsächliche kontrollierte native und AOT-Einstiegsaufrufe melden.

`SetJitCacheLimits` und `GetJitCacheLimits` steuern die Obergrenzen für nativen Code und vollständige beibehaltene Nutzlasten. Die Standardwerte betragen 8 MiB und 32 MiB; Null erlaubt keine Aufbewahrung der jeweiligen Ressource. `GetJitCacheStats` gibt kumulierte Kompilierungsversuche, endgültig beibehaltene Bytes und den Ressourcenlimit-Latch für den aktuellen Cache-Kontext zurück. Es ist kein Live- oder Prozess-Spitzenspeicherzähler. Diese optionalen Methoden erfordern `VeroScriptCapabilities.SessionJitCache` und werfen `NotSupportedException`, wenn eine separat bereitgestellte kompatible Laufzeit sie nicht bietet. Beibehaltene Initialisierung verwendet die VM. Geeignete Aufrufe in derselben Generation können kompilierten Code wiederverwenden. `GetReloadStatus()` liest den nativen Operations- und Generationsschnappschuss auf dem Erstellungs-Thread, wenn `VeroScriptCapabilities.ReloadStatus` verfügbar ist.

## Sitzungsoperationen

Die verwaltete Sitzung unterstützt `LoadSource`, `LoadFile`, `LoadPackage`, `Reload`, `ReloadPackage`, `BuildPackageFile`, `Run`, Diagnosen, Eingabe, Prüfungen auf das Vorhandensein von Funktionen und Methoden, `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `Construct`, Feld-/Globalzugriff und `ApplyClassDefaults`. Die Bypass-Form überspringt nur den Einstiegs-Interceptor; verschachtelte Aufrufe aus dem aufgerufenen Rumpf bleiben abfangbar.

Die Host-Integration umfasst die Registrierung von Funktionen, Annotationen, Host-Typen/Membern, Protokollen, Typaliasen, generischen Host-Typen, Instanz-Interceptoren, Mutations-Handlern und externen Serialisierern. Reflexions- und Bindungs-JSON sind Inspektionsausgaben. `VeroScriptValue` stellt zudem Sequenz-/Map-/Set-/Kanal-Operationen bereit, und `VeroScriptCallable` behält eine Funktion unter ihrer konfigurierten Eigentümer-Thread- und schwachen `this`-Lebensdauerrichtlinie bei und ruft sie auf.

## Diagnosen und verwaltete Lebensdauer

`GetDiagnostics`, `GetDiagnosticArguments` und `FormatDiagnostic` bewahren die strukturierte Nachrichten-ID, die Dateibezeichnung, die Quellkoordinaten und die Ersetzungsargumente. `VeroScriptRunResult` meldet Ausführungserfolg, Beendigungszustand, Exit-Code und Diagnoseanzahl; Aufrufer dürfen das Ergebnis nicht durch eine ausgegebene Meldung ersetzen. Entliehene Werte laufen mit ihrem `BorrowScope` ab, Callback-Ausnahmen werden abgefangen und nach der nativen Aufzählung erneut geworfen, und native Puffer werden vor der Freigabe ihres Lease kopiert.

## Abbildung der JIT-Statistiken

Der verwaltete `VeroScriptJitStats`-Schnappschuss bewahrt die Trennung zwischen skalaren Schnellpfaden, Trampolin-Einstiegsarten und direkten verschachtelten nativen Aufrufen. `DirectNativeCalls` ist kein Kompilierungszähler und darf nicht mit `ScalarNativeFastPathCalls` kombiniert werden. Diese Werte beschreiben den Schnappschuss der letzten Ausführung; sie ändern nicht das angeforderte Backend und begründen keinen neuen ABI- oder Versionsvertrag. Nicht unterstützte oder geschützte Einstiege fallen weiterhin auf die VM zurück. `CostModelVmFallbacks` ist die Teilmenge von `Fallbacks`, die gewählt wurde, weil ein gültiger kompilierter Pfad voraussichtlich teurer ist als die VM. `NativeTypedLoopExecutions` zählt Kernel-Aufrufe, einschließlich solcher, die nach einem quellseitig sichtbaren Laufzeitfehler enden; es ist kein Erfolgszähler. Prüfen Sie `VeroScriptJitBackendCapabilities.NativeCode` beziehungsweise `VeroScriptJitBackendCapabilities.NativeTypedLoops`; keine der beiden Fähigkeiten darf aus `HostPlatform` abgeleitet werden. `VeroScriptJitCacheStats` hat eine andere Lebensdauer: Es beschreibt den kumulierten, stabilisierten wiederverwendbaren Kontext und wird zurückgesetzt, wenn Richtlinie, Limits, Backend, Modul oder relevanter Host-Beobachtbarkeitszustand diesen Kontext invalidieren.

Siehe [C#-Sitzungen und Laufzeit — Explizite JIT-Auswahl](../../User/de-DE/session.md#jit-backend-capabilities).

Siehe [C#-Sitzungen und Laufzeit — Explizite JIT-Auswahl](../../User/de-DE/session.md#diagnostic-translation).

## Freigabe beibehaltener Callables

Siehe [C#-Sitzungen und Laufzeit — Freigabe beibehaltener Callables](../../User/de-DE/session.md#callable-disposal).

Markieren Sie native Aufrufe, die verwaltete Callbacks ausführen können, mit `NativeLifetime(..., mayInvokeCallbacks: true)`, einschließlich Aufrufen, die Werte freigeben und Skript-Bereinigungen auslösen. Nach einem erfolgreichen Schließen wird die Freigabe der Callback-Wurzeln aufgeschoben, bis der äußerste solche Aufruf auf diesem Thread zurückgekehrt ist. Siehe [Sitzungsfreigabe](../../User/de-DE/session.md#session-disposal).

<a id="managed-marshalling-maintenance"></a>

Native Aufrufe halten die Eigentümer verwalteter Werte und Pakete lebendig, bis die Ausführung und das Kopieren nativer Ansichten abgeschlossen sind. Blockierende Kanaloperationen sowie Map-/Set-Besucher behalten ihren Empfänger bei, und Argument- oder Elementlisten behalten jeden von ihrem Indexer erzeugten Wert-Wrapper bei, bis die native Verwendung abgeschlossen ist. Dies verhindert vorzeitige GC-Finalisierung; explizite Freigabe und Callback-Bereichsregeln gelten weiterhin. Regressionsprüfungen erzwingen GC während nativer Empfänge, Besucher und bedarfsgesteuertem Listen-Marshaling unter optimierter .NET-8/9-Ausführung sowie mit NativeAOT-Paketkonsumenten.

Das native Argument- und Element-Marshaling behält einen Schnappschuss genau der Wert-Wrapper bei, die die Handles geliefert haben. Wenn ein Listen-Indexer oder verwalteter Callback einen Slot des Eingabearrays ersetzt, bleibt der ursprüngliche Wrapper bis zum Ende der nativen Verwendung lebendig, und das `ref`/`out`-Zurückschreiben aktualisiert diesen ursprünglichen Wrapper. Regressionstests erzwingen GC nach dem Ersetzen während der Map-Konstruktion, direkter Funktionsaufrufe und dem Aufruf beibehaltener Callables.

[Android und iOS / MAUI](../../User/de-DE/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

Das Paketieren mit aktivierter mobiler Unterstützung verwendet dasselbe Projekt und dieselbe Paketidentität: `VeroScriptIncludeMobile=true` schließt Desktop-.NET-8/9 sowie beide .NET-10-Ziele für Android und iOS mit dem verifizierten nativen SDK ein.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/runtime-and-interop.md) · [de-DE](runtime-and-interop.md) · [es-ES](../es-ES/runtime-and-interop.md) · [fr-FR](../fr-FR/runtime-and-interop.md) · [it-IT](../it-IT/runtime-and-interop.md) · [ja-JP](../ja-JP/runtime-and-interop.md) · [ko-KR](../ko-KR/runtime-and-interop.md) · [pt-BR](../pt-BR/runtime-and-interop.md) · [ru-RU](../ru-RU/runtime-and-interop.md) · [zh-CN](../zh-CN/runtime-and-interop.md) · [zh-TW](../zh-TW/runtime-and-interop.md)
