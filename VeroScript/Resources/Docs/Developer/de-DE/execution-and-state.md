# Kernausführung, Zustand und Pakete

[Austauschbare VM-Backends](vm-backends.md)

## VM-Zustand

Siehe [Austauschbare VM-Backends](vm-backends.md#vm-provider-assembly).

## Bytecode-Metadaten und Kontrollfluss

Bytecode trägt die Metadaten, die zur Wahrung des Quell- und Paketverhaltens erforderlich sind: Referenzparameter-Flags, Namen und Typen von Closure-Captures, deklarationsreiner oder abstrakter Funktionszustand, Schnittstellen- und Enum-Tabellen, Debug-Dateieigentümerschaft, Ausnahmebereiche, `finally`-Bereiche, globale Initialisiererbereiche und Paketkomponenten-Eigentümerschaft. Referenz-Opcodes, geprüfte und optionale Casts, `throw` sowie Bereinigung geschützter Bereiche sind semantische Operationen, keine austauschbaren VM-Optimierungen. Serialisierung, Hot Reload, Reflexion und Tooling müssen die zugehörigen Metadaten mit den ausführbaren Tabellen synchron halten.

## Worker und Synchronisierung

Skript-Globals und statische Klassenfelder sind pro nativem Worker isoliert. Ein Worker-Task-Register und seine Task-IDs sind workerlokal. `channel<T>` ist die explizite synchronisierte workerübergreifende Fähigkeit; Host-Callbacks und erreichbarer nativer Zustand erfordern vom Host bereitgestellte Synchronisierung. Ein Worker kann eine Task-ID eines anderen Workers nicht wie eine lokale verwenden.

## Pakete und Neuladen

Das Laden von Paketen validiert Modulmetadaten sowie die Einstiegsform von Anwendung bzw. Bibliothek. Session-Neuladen ist opt-in und bereitet einen Ersatz vor dem Commit vor. Dateibasiertes Neuladen, Neuladen kompilierter Module und Paket-Neuladen haben unterschiedliche Eingaben. Ein fehlgeschlagenes Neuladen muss das bisher funktionierende Modul bewahren und eine strukturierte Diagnose liefern.

## Debugging und Diagnosen

Debug-Positionen, Stack-Frames, Variablen, Haltepunkte, Auswertung und Stoppgründe sind öffentliche Datenverträge, die von Tooling und DAP konsumiert werden. Diagnose-IDs, Quellbereiche und Ersetzungsargumente sind stabile Maschinendaten; lokalisierte Meldungen sind Darstellung.

## Ausführungssteuerung

`FExecutionLimits` enthält ein Instruktionslimit und ein Echtzeit-Timeout; null bedeutet unbegrenzt für das jeweilige Feld. `FExecutionControl` ist ein threadsicheres gemeinsam genutztes Steuerungsobjekt. Ein Host kann `RequestCancel` aufrufen, während `Run` aktiv ist, und die VM beobachtet die Anforderung an kooperativen Ausführungspunkten. Ein Abbruch beendet niemals zwangsweise einen bereits laufenden nativen oder verwalteten Callback, sodass der Host-Callback-Zustand weiterhin seine normale Synchronisierung benötigt.

`FScriptCapabilities` ist die Richtlinie für Seiteneffekte der Standardbibliothek. Die Richtlinie kann Datei-, Umgebungs-, Konsolen- und Task-Operationen einschränken. Die Standardkonfiguration ist freizügig; übergibt ein Host Einschränkungen, muss der Ausführungspfad sie durchsetzen, bevor irgendein JIT-Einstieg laufen kann. Dies ist eine Sicherheitsrichtlinie, kein bloßer Optimierungshinweis. `FEngineConfig` transportiert diese Grenzwerte, Steuerung und Fähigkeiten zusammen mit Quell-Overlays und dem angeforderten `EExecutionBackend`.

Ausführungsgrenzen, aktive Abbruchsteuerung und eingeschränkte Fähigkeiten nutzen den Interpreter-Pfad, wenn dies zur Durchsetzung erforderlich ist. Debugger-Anbindung, beibehaltene Initialisierungsbereiche und begrenzte Bereinigung nutzen `Vm`; das angeforderte Backend bleibt ein Konfigurationswert und darf in Diagnosen nicht als effektives Backend gemeldet werden.

## Wiedereintretende Bereinigung und Ausnahmeübergaben

Die Freigabe von Werten kann Skript-Destruktoren aufrufen, die erneut in die Ausführung eintreten und den Call-Frame-Speicher verschieben. Bewahren Sie Frame-Indizes über diese Aufrufe hinweg und beschaffen Sie Frame-Referenzen anschließend neu. Bytecode-Operandenlesezugriffe müssen oberhalb von `StackBase` des aktuellen Frames bleiben; frameübergreifende Unwind-Bereinigung gibt gesicherte Operanden explizit frei.

Eine ausstehende Rückkehr oder Ausnahme gehört zu ihrer umschließenden `finally`-Fortsetzung. Schleifen und lokal abgefangene `throw`-Anweisungen innerhalb von `finally` bewahren diese Übergabe; eine Übergabe, die den Bereich verlässt, gibt abgelöste Werte über den normalen Eigentumspfad frei. Eine nicht abgefangene Bereinigungsausnahme kann eine sich ausbreitende Skriptausnahme ersetzen, während eine innerhalb eines Destruktors abgefangene Ausnahme die äußere Ausnahme bewahren muss. Ausführungsfehler und VM-Wiederverwendung müssen ausstehende Ausnahmeobjekte freigeben. Verifizieren Sie diese Fälle in `VeroScriptExceptionTests`, einschließlich Debugger- und Instruktionslimit-Modi; gesteuerte Ausführung muss `throw` weiterhin unabhängig zählen und prüfen.

## Numerikdienste

`VeroScriptNumerics.h` liefert unveränderliche `FBigInteger`/`FRational`-Werte und transaktionale, `noexcept`-markierte `Numerics::Try*`-Operationen. `FNumericError` nutzt feste Metadaten; Allokationsfehler allozieren keine Fehlerzeichenketten. Kopieren, Verschieben, Tauschen und Zerstören allozieren nicht, und verschobene Werte sind null. Unveränderliche Werte dürfen über Host-Threads hinweg geteilt werden; jede Operation benötigt ihren eigenen Kontext und einen synchronisierten Arbeits-Callback.

`FNumericOperationContext` kombiniert `FNumericLimits` mit einem synchronen entliehenen Arbeits-Callback. Ein Limit von null wählt einen endlichen Standardwert: 65.536 Wertbits (hartes Maximum 1.048.576), 1 MiB Ein-/Ausgabe, 16 MiB Scratch und 16.777.216 Arbeitseinheiten pro Operation. Scratch misst angeforderten nativen Arbeitsspeicher einschließlich ausstehender Ausgaben; es ist nicht der VM-Heap oder die Prozess-RSS. Abgewiesene Operationen bewahren Ausgaben.

Setzen Sie Grenzwerte vor der Ausführung über `VeroScriptVm::SetNumericLimits`, `FEngineConfig::NumericLimits` oder `VeroScriptSession::SetNumericLimits`. Worker erben Grenzwerte. Numerische Arbeit zählt gegen das aktive Instruktionsbudget, Timeout und Abbruch, einschließlich globaler Initialisierung. `VeroScriptNumericBindings.h` konvertiert verifizierte Core-Werte in und aus `FValue` und stellt die native Dienstschnittstelle bereit. C-Interop stellt `VS_INTEROP_CAP_NUMERICS`, `vs_interop_numeric_parse/to_text/convert`, verifizierte Art-Abfragen und einen Session-Limit-Setter bereit; Zeichenketten behalten ihre explizite Länge. Direkte sprachspezifische `BigInteger`/`Fraction`-Zuordnung erfolgt nicht automatisch. Eigenständiges AOT weist numerische Laufzeitoperationen ab.

Paket-Hooks verwenden dieselben Dienste mit `Packages::FLimits::HookNumericLimits` vor der Initialisierung. Paketformat, Registry-Protokoll und JSON-Zahlenregeln ändern sich nicht.

```cpp
#include "VeroScriptNumerics.h"

VeroScript::FNumericOperationContext context;
VeroScript::FNumericError error;
VeroScript::FBigInteger value;
bool parsed = VeroScript::Numerics::TryParse("18446744073709551616", value, context, error);
```

## `variant` / `FValueRoot`

Siehe [Interop-SDK — variant](../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#exported-value-lifetime).

`FVariantTypeDescriptor` wird vor dem Boxing von der VM validiert. `Variant::Box` und `Variant::Snapshot` nutzen normales Klonen wieder. Boxen legen keinen veränderlichen Payload-Speicher offen. `VisitValueGraph` umfasst Boxen, Objekte, Closures und Container; das Ausmustern ruft niemals Skriptcode auf einem Finalizer-Thread auf. Reservieren Sie Ergebnis-Slots, bevor Callbacks ausgeführt oder Payloads geklont werden, und committen Sie danach ohne Allokation. Die äußere Aktivität entleert ausgemusterte Werte nach der Ausführung. Ein innerhalb eines Callbacks angefordertes Schließen der Session beendet den Abbau nach dem aktiven Aufruf.

Die VM unterstützt die vollständige Semantik. Mixed/asmjit fallen bei nicht unterstützten `variant`-Instruktionen sicher auf die VM zurück. Portabler Bytecode und Pakete bewahren Deklarationen und Instruktionen. Eigenständiges C++-, C#- und Python-AOT weist `variant`-Abhängigkeiten explizit ab, bevor Ausgabe erzeugt wird. Der Debugger stellt schreibgeschützte Kinder `$present`, `$type` und `$value` bereit; `type<variant>().kind()` liefert `"variant"`. Aufruf-Safepoints schützen entliehene Argumente und Empfänger während der Ausführung. Beim Verlassen halten sie Rückgabewerte, konstruierte Objekte und schreibbare Argumentergebnisse am Leben, bis der Aufrufer sie übernehmen kann; reine Eingabeausleihen enden mit dem Aufruf. Ein Fehler beim Entleeren ausgemusterter Werte macht einen sonst erfolgreichen Aufruf zu einem Laufzeitfehler; ein bestehender Ausführungsfehler bleibt primär. Das Schließen meldet Bereinigungsfehler über den Host-Diagnosestrom.

## Native asynchrone Callback-Wurzeln

Ein aktiver nativer Aufruf kann Funktionen und Captures über `IScriptCallInvoker::RetainForGeneration` zurückbehalten. Speichern Sie dessen `FValueRoot`, niemals den entliehenen Invoker, die VM oder `Args`. Das Ausmustern darf auf einem anderen Thread stattfinden; Zugriff und Sprachbereinigung bleiben auf dem Eigentümer-Thread. Gewöhnliche Exporte und Abschlusswurzeln schützen denselben lebenden Graphen.

Native Safepoints entleeren Abschlusswurzeln; `DrainGeneration` bewahrt gewöhnliche Host-Ausleihwurzeln. Destruktorarbeit zählt gegen das aktive Ausführungsbudget, Abbruch und die absolute Frist. Persistente Sessions behalten Wurzeln für ihre Generation. Top-Level-Rückkehr, Ersetzung, Reload oder Schließen einer reinen VM invalidieren sie. Gewöhnliche Exporte blockieren weiterhin eine Ersetzung. Ein Kompilierungsfehler bewahrt die alte Generation; eine nach Beginn der Migration erfolgte Invalidierung wird durch Rollback nicht rückgängig gemacht.

## Vorbereitungs-Caches und JIT-Ausführungsdienste

`VeroScriptProgramPreparation::TryGetCacheInputFingerprint` lässt eine frühe Cache-Suche nur zu, wenn die geparste Eingabe weder Prozessorausführung noch Paket-Replay oder Host-Binding-Validierung benötigt. Kombinieren Sie diesen Fingerabdruck mit den vollständigen Quell- und Auflösungs-Fingerabdrücken des Laders sowie der Compiler-Build-Identität. Eine abgelehnte Suche verwendet normale Vorbereitung und Abhängigkeitsvalidierung des vorbereiteten Programms. Quellmetadaten und effektive Grenzwerte für die Konstantenauswertung fließen in diese Identität ein.

`ICompiledFunctionServices::ExecuteBlock` amortisiert die Grenze zwischen nativem Code und Core für eine begrenzte Instruktionsfolge. Jede Instruktion führt weiterhin ihre normalen Budget-, Timeout-, Abbruch- und Berechtigungsprüfungen aus; eine Verzweigung, Rückkehr oder ein Fehler beendet die Folge. Dies aktiviert weder ungeprüfte gesteuerte Ausführung noch ändert es die Standard-Richtlinie für gesteuertes Mixed.

Entliehene, nicht zurückbehaltene und isolierte Worker-JIT-Caches bereiten zuerst den Einstieg vor; erreichte Aufrufziele bleiben für Kompilierung berechtigt. Zurückbehaltene Caches verwenden eine abgeschlossene Vorbereitung nur für dieselben Ausführungsanforderungen wieder. Nicht unterstützte oder unrentable Pfade laufen weiter über die VM.

Diese Änderungen an C++-Diensten erfordern das Neubauen von Core, Backends und SDK-Konsumenten aus passenden Quellen.

Der Einstieg für ganze Module folgt weiterhin dem konfigurierten Budget für vorzeitige Kompilierung.

`FJitCompiledFunction::bPreferVmForExecution` erlaubt einem Backend, eine eingabeunabhängige VM-Präferenz zu veröffentlichen. Core wendet zwischengespeicherte Präferenzen an, bevor Backend-Dienste aktiviert werden; Fallback-Statistiken, normale VM-Prüfungen und unabhängiger Aufrufziel-Dispatch bleiben verfügbar.

## Begrenzte Bereinigung nach Unterbrechung

Siehe [C++-Einbettung — Begrenzte Bereinigung nach Unterbrechung](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md#bounded-interruption-cleanup).

## Eigentümerschaft des Typkompatibilitäts-Memos

`VeroScriptVm::IsActiveObjectTypeAssignableTo` speichert exakte kanonische Klassen-/Schnittstellenkompatibilität nach Modul und `ProgramGeneration` zwischen. Das Memo gehört zu jedem Ausführungskontext und wird bei Modul-/Generationswechsel oder beim Erreichen seiner Grenze von 4096 Einträgen geleert. Besessene unveränderliche Programme erlauben Wiederverwendung außerhalb aktiver Aufrufe. Entliehene Programme cachen nur während der Ausführung und leeren zwischen Aufrufen in `BeginExecutionGovernance`; Aliase und nicht-kanonische Namen behalten die maßgebliche Metadatenauflösung. Bewahren Sie diese Eigentums- und Invalidierungsbedingungen bei der Optimierung von JIT-Aufrufen, Wertkopien oder Host-Abfragen.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/execution-and-state.md) · [de-DE](execution-and-state.md) · [es-ES](../es-ES/execution-and-state.md) · [fr-FR](../fr-FR/execution-and-state.md) · [it-IT](../it-IT/execution-and-state.md) · [ja-JP](../ja-JP/execution-and-state.md) · [ko-KR](../ko-KR/execution-and-state.md) · [pt-BR](../pt-BR/execution-and-state.md) · [ru-RU](../ru-RU/execution-and-state.md) · [zh-CN](../zh-CN/execution-and-state.md) · [zh-TW](../zh-TW/execution-and-state.md)
