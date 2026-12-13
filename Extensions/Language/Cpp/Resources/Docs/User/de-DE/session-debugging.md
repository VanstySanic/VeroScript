# Eine bestehende Session debuggen

Diese Brücke wählt kein VM-Backend aus. Konfigurieren Sie vor der Ausführung explizit ein Backend mit `VmDebugCapability`, wie unter [Host-Integration](embedding.md) beschrieben; das Anhängen eines Debuggers stellt keinen Interpreter bereit.

Installieren Sie vor der Ausführung `ISessionDebugBridge` aus `VeroScriptSessionDebug.h` mit `SetDebugBridge`. `BeginExecution` kann für den aktuellen Aufruf einen gemeinsamen Debugger zurückgeben; dies wählt VM-Debugging aus, ohne einen bereits laufenden JIT-Aufruf erneut abzuspielen. `Run`, Objekterstellung, Methoden-/Funktionsaufrufe, vorgehaltene Callables und Klassen-Standardwerte werden abgedeckt. `EndExecution` wird genau einmal pro Begin-Callback ausgeführt, einschließlich bei Fehlern und Ausnahme-Unwinding. Worker sind keine zusätzlichen Kontexte dieser Brücke.

Alle Brücken-Callbacks sowie Inspektion, Auswertung, Mutation und Fortsetzung einer angehaltenen VM gehören zum Steuerungsthread der Session. Ein Stop-Callback muss Anfragen dort verarbeiten, solange die Ausführung pausiert ist. Nur `RequestPause()` und der Abbruch sind threadübergreifende Steuerungen: Verwenden Sie das gemeinsame `FExecutionControl::RequestCancel()` oder `Session::RequestCancel()` bei garantierter Lebensdauer der Session. Entliehene Ansichten auf Programm, Bindungen, Quellcode-Overlays und Einstiegsnamen laufen ab, sobald der Callback zurückkehrt. Kopieren Sie benötigte Metadaten; Quellcode-Overlays entsprechen der aktuellen Konfiguration und sind kein eingefrorener Quellcode-Snapshot. Veröffentlichen Sie Quellcode-/Bindungsrevisionen separat.

<a id="debug-disconnect-lifetime"></a>

Das Trennen gibt die pausierte Verbindung gemäß Host-Richtlinie frei; es bricht die Ausführung nicht von selbst ab und zerstört die Session nicht. `Detached` läuft beim Entfernen/Ersetzen sowie vor der Zerstörung der Session. Entleeren Sie Callbacks, ohne auf Arbeit zu warten, die auf demselben Steuerungsthread eingereiht ist. Geben Sie vor dem Abbau pausierte Ausführungen frei, fordern Sie bei Bedarf den Abbruch an, warten Sie das Ende der Ausführung und das Herunterfahren des Transports ab und zerstören Sie erst dann die Session. Setzen Sie ein eingerastetes Abbruch-Token vor der Wiederverwendung zurück. Blockierende native Callbacks erfordern ihre eigene Kooperation.

[DAP](../../../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/session-debugging.md) · [de-DE](session-debugging.md) · [es-ES](../es-ES/session-debugging.md) · [fr-FR](../fr-FR/session-debugging.md) · [it-IT](../it-IT/session-debugging.md) · [ja-JP](../ja-JP/session-debugging.md) · [ko-KR](../ko-KR/session-debugging.md) · [pt-BR](../pt-BR/session-debugging.md) · [ru-RU](../ru-RU/session-debugging.md) · [zh-CN](../zh-CN/session-debugging.md) · [zh-TW](../zh-TW/session-debugging.md)
