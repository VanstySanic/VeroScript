# Optionales JIT-Backend

## Auswahl und Kompatibilität

AsmJit ist ein optionales JIT-Backend, das getrennt von der Runtime verteilt wird. Wählen Sie die Ausführungsrichtlinie unabhängig vom Backend. Die [CLI-Backend-Referenz](../../../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md#cli-backend-policy) definiert vererbte Projektauswahlen, `auto`, `none`, explizite IDs/Pfade und das Fallback-Verhalten. Dieser Leitfaden behandelt das AsmJit-Paket, native Kompatibilität und manuelles Laden.

Wenn in `MyProject` ein kompatibles JIT-Backend installiert und aktiviert ist, nutzen diese Befehle die vererbte Auswahl beziehungsweise fordern explizit eine automatische Auswahl an:

```text
veroscript --path ./MyProject --backend=jit ./MyProject/main.vs
veroscript --path ./MyProject --jit-backend=auto --backend=mixed ./MyProject/main.vs
```

Für die manuelle Bereitstellung aus einem portablen Archiv laden Sie das funktionale Archiv unter `Release/Modules/Execution/Jit/<target>/<version>/archives/` herunter und entpacken es getrennt von der Runtime. Es wird kein eigenständiger Installer bereitgestellt. Wählen Sie die entpackte Bibliothek oder das Verzeichnis explizit aus. Eine übereinstimmende Versionszeichenfolge allein garantiert keine Kompatibilität: Verwenden Sie ein Backend, das zu Core, Architektur, Compiler, Standardbibliothek und Laufzeitkonfiguration des Hosts passt. Ein ausgewähltes portables Backend kann optimieren, ohne nativen Maschinencode auszugeben.

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
veroscript --jit-backend="/path/to/backend-library" --backend=jit main.vs
```

## Pfade und Austausch

Diese Regeln für den Datei-/Verzeichnislader gelten für explizite Pfade – getrennt von der ID-basierten oder automatischen Auswahl über die Modulumgebung. Eine Bibliotheksdatei legt genau ein Modul fest. Ein Verzeichnis durchsucht sein Stammverzeichnis sowie bis zu zwei Unterebenen in lexikalischer UTF-8-Pfadreihenfolge; der erste kompatible, nutzbare Kandidat gewinnt. Windows-Namen beginnen mit `VeroScriptJit`; Linux-/macOS-Namen beginnen mit `libVeroScriptJit`. Es werden höchstens 4096 Kandidaten akzeptiert. Nicht lesbare Untereinträge werden übersprungen. Relative Pfade beziehen sich auf das aktuelle Arbeitsverzeichnis. Der Pfadlader durchsucht weder Umgebungsvariablen noch die Registrierung oder implizite Standardpfade. Ändern Sie die Auswahl nur im Leerlauf; bei einem Fehler bleibt die vorherige Auswahl erhalten. Ein leerer Pfad in Einbettungs-APIs deaktiviert das Backend.

## Einbettungs-APIs

C++ verwendet `SetJitBackendPath`; C verwendet `vs_interop_session_set_jit_backend` und `vs_interop_session_get_jit_backend_info`; C# verwendet `SetJitBackend` und `GetJitBackendInfo`; Python verwendet `set_jit_backend` und `get_jit_backend_info`. Wählen Sie die Ausführungsrichtlinie separat. Das Modul bleibt geladen, solange Factories, Instanzen, Worker oder einbehaltene ausführbare Artefakte es benötigen.

Der offizielle Paketname und das Präfix für Release-Archive lauten `vs-asmjit` (zum Beispiel `vs-asmjit-0.7.1-win-x64.zip`). Die Dienst-Backend-ID für die namensbasierte Auswahl bleibt `asmjit`.

<a id="jit-execution-diagnostics"></a>

## JIT-Ausführung prüfen

Setzen Sie vor der Ausführung in einem C++-Host `Diagnostics.MaxFunctions` auf einen positiven Wert und wenden Sie die Richtlinie mit `SetJitPolicy` an. Setzen Sie zusätzlich `MaxSites`, um Ergebnisse für begrenzte typisierte Schleifen und direkte Aufrufe zu erfassen. Lesen Sie nach der Ausführung `VeroScriptSession::GetLastJitDiagnostics()` oder `VeroScriptVm::GetJitDiagnostics()` bei einer direkt verwalteten VM aus. `MaxFunctions` ist standardmäßig Null. Wenn `DroppedRecords` ungleich Null ist, behandeln Sie den Schnappschuss als unvollständig.

## Gesteuerte native Ausführung und statisches AOT

<a id="controlled-native-execution"></a>

Ausführungslimits, Abbruch, Berechtigungen, Frames und Werte bleiben in der Verantwortung von Core. Nicht unterstützte oder nicht instrumentierte Funktionen fallen vor dem Eintritt zurück; Fehler führen niemals zu einem Replay einer Funktion. Gesteuertes Mixed-JIT ist über `FJitPolicy::bEnableControlledMixed` (C-ABI `enable_controlled_mixed`, C# `EnableControlledMixed`, Python `enable_controlled_mixed`) per Opt-in verfügbar; die anfängliche native Basislinie pro Schritt kann langsamer sein als die VM. Explizites `Jit` ist von dieser Richtlinie unabhängig. `ControlledNativeExecutions` / `AotExecutions` zählen tatsächliche native Eintritte.

Siehe [Experimentelle mobile Einbettung — Gesteuerte native Ausführung und statisches AOT](../../../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md#mobile-jit-selection).

Einheitliche Regeln für die automatische, explizite und deaktivierte Auswahl sind unter [Dienst-Backend-Auswahl](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

## 0.6.1 AsmJit-Hotspot-Optimierungen (`JIT-01`)

Auf AsmJit-fähigen Zielen erweitert 0.6.1 den dynamischen polymorphen Dispatch-Fast-Path auf lokale Skalarargumente (`int`, `uint`, `int64`, `uint64`, `float`, `double`), führt einen laufzeittyp-indizierten Cache für direkte Transformationsmethoden (`FDirectI32TransformMethodCache`) ein und optimiert indirekte Array-Read-Modify-Write-(RMW-)Sequenzen mit demselben Index, um redundante Bereichs-/Typprüfungen sowie Modulo-Reduktionen zu vermeiden. Diese Optimierungen gelten ausschließlich für das AsmJit-Backend und wahren 100 % semantische Parität zwischen VM, Mixed und JIT.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
