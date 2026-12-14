# C++-Einbettung

VeroScript lässt sich in einen C++-Host einbetten. Hosts verwenden üblicherweise `VeroScriptEngine` für einmaliges Prüfen oder Ausführen und `VeroScriptSession` für langlebige Module, Bindungen, Laufzeitzustand und Hot Reload.

## VM explizit auswählen

Der Kern stellt keinen impliziten Interpreter bereit. Die folgenden Beispiele verwenden die separat verteilte statische Bytecode-VM: Finden Sie beide SDK-Pakete, linken Sie beide Targets und konfigurieren Sie explizit jede Engine-Konfiguration oder Session. Das alleinige Linken wählt kein Backend aus.

```cmake
find_package(VeroScriptCpp 0.8.1 EXACT CONFIG REQUIRED COMPONENTS Runtime)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScriptCpp VeroScript::VeroScriptBytecodeVm)
```

Für dynamisches Laden setzen Sie `FEngineConfig::VmBackendPath` oder rufen `Session::SetVmBackendPath` mit der bereitgestellten VM-Datei oder dem entsprechenden Verzeichnis auf. Factory und Pfad schließen sich gegenseitig aus. Die Backend-Auswahl ist festgelegt, sobald die Ausführung beginnt; `Clear()` hebt diese Sperre nicht auf. Compiler-Skripte erben die ausgewählte VM, sofern `ScriptCompileExtensions` keine eigene Factory oder keinen eigenen Pfad angibt. Gewöhnliche Kompilierung ohne Compiler-Skripte benötigt keine VM.

Bei einer bestehenden Session behält eine `FEngineConfig` ohne VM-Factory und ohne Pfad die aktuelle Auswahl bei. Setzen Sie `bClearVmBackend=true`, um vor dem Einfrieren der Domain ein explizites Zurücksetzen anzufordern; Factory, Pfad und Zurücksetzen schließen sich gegenseitig aus. `Clear()` setzt das geladene Programm zurück, während die VM-Domain nach der Ausführung eingefroren bleibt. Verwenden Sie ab diesem Zeitpunkt eine neue Session, um den Interpreter zu wechseln.

## High-Level-Einstiegspunkte der Engine

Binden Sie den öffentlichen, vom SDK bereitgestellten Header `VeroScriptEngine.h` ein. `VeroScriptEngine` bietet Einstiegspunkte für Quellcodepuffer und Dateien:

- `CheckSource` / `CheckFile` führen lexikalische, syntaktische und semantische Prüfungen durch;
- `RunSource` / `RunFile` laden ein Skript und führen es aus.

Diese Einstiegspunkte können Importpfade, Skriptargumente, Defines, Suchpfade für die Standardbibliothek, Bytecode-Cache-Verzeichnisse, Ausführungs-Backends und Binding Catalogs entgegennehmen.

`FEngineConfig` stellt außerdem strukturierte vordefinierte Makros, implizite Importpfade, Quellcode-Overlays im Speicher, eine maximale Aufruftiefe, Schalter für zirkuläre Importe und projektweiten Zugriff sowie einen Eingabestream bereit. Eingebettetes `RunFile` deaktiviert das Bytecode-Caching standardmäßig; aktivieren Sie es bei Bedarf explizit über `bUseBytecodeCache` und `BytecodeCacheDirectory`. Das Ausführungs-Backend ist `Vm`, `Mixed` oder `Jit` und hat standardmäßig den Wert `Mixed`.

Bytecode-Caches enthalten die Identitäten der Core-Implementierung und der öffentlichen API. Änderungen am Core-Code invalidieren bestehende Caches selbst dann, wenn Produkt- und Bytecode-Version unverändert bleiben; wiederholte Läufe desselben Builds verwenden sie wieder.

`ExecutionLimits.MaxInstructions` und `ExecutionLimits.TimeoutMilliseconds` sind kooperative Grenzen pro Ausführung; Null bedeutet unbegrenzt. `ExecutionControl` akzeptiert ein gemeinsames `FExecutionControl`; rufen Sie `RequestCancel()` aus einem anderen Thread auf, um einen Abbruch anzufordern. Der Kern setzt dieselben Instruktions-, Abbruch- und Berechtigungsprüfungen für interpretierte und unterstützte native Ausführung durch. Gesteuerte `Mixed`-Ausführung nutzt standardmäßig die VM; eine Session kann mit `SetJitPolicy` und `FJitPolicy::bEnableControlledMixed=true` dynamische native Ausführung aktivieren. Explizites `Jit` und ein ausgewähltes statisches Core-AOT-Programm sind von diesem Schalter unabhängig. Code ohne die erforderlichen Steuerungsfähigkeiten fällt vor dem Einstieg auf die VM zurück. Ein bereits laufender nativer Callback wird nicht gewaltsam beendet. Das Kontroll-Token wird nicht automatisch zurückgesetzt; rufen Sie vor der Wiederverwendung `Reset()` auf.

`Capabilities` steuert Nebeneffekte der Standardbibliothek. Seine Flags decken Lesen/Schreiben/Löschen von Dateien, Lesen/Schreiben von Umgebungsvariablen, Konsolenein-/-ausgabe und das Starten von Tasks ab. Standardmäßig ist alles erlaubt; Beschränkungen gelten nur für Builtins, sodass der Host weiterhin für die Autorisierung innerhalb registrierter Callbacks verantwortlich bleibt. `bAllowProcessDirectoryChange` verbietet `chdir` separat das Ändern des Arbeitsverzeichnisses des Host-Prozesses; `chdir` erfordert außerdem Schreibberechtigung für die Umgebung.

Die Einstiegspunkte geben `FRunResult` zurück. `bSuccess` meldet normale Kompilierung/Ausführung; ein erfolgreiches `int main` oder `exit(n)` kann dennoch einen `ExitCode` ungleich Null liefern. `bExitRequested` wird nur durch ein explizites `exit(n)` einschließlich `exit(0)` gesetzt; eine gewöhnliche Rückkehr aus `int main` setzt es nicht. Lesen Sie `Error` und `Diagnostics` für Fehlerdetails.

Wenn ein nativer Callback Skriptcode über `FNativeCallContext::ScriptInvoker` aufruft, prüfen Sie `TryGetRequestedExitCode`, bevor Sie das Ergebnis verwenden oder den Callback fortsetzen. Ein erfolgreicher Aufruf kann `exit(0)` oder einen anderen Exit-Code anfordern, ohne einen Rückgabewert zu erzeugen. Kehren Sie aus dem Callback zurück und lassen Sie die umschließende Ausführung den Exit in `FRunResult` melden.

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptEngine.h"

#include <iostream>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	config.ScriptArgs = {"alpha", "beta"};

	const VeroScript::FRunResult result = VeroScript::VeroScriptEngine::RunFile(
		"main.vs",
		host,
		config);

	if (!result.bSuccess)
	{
		return result.ExitCode;
	}
	return result.ExitCode;
}
```

`ERunMode` ist unabhängig vom Backend: `Eval` nutzt den inkrementellen/REPL-Initialisierungspfad, `EvalOnce` wertet Quellcode einmalig aus, und `Script` ruft nach dem Laden `main` auf. Debugger-Läufe, vorgehaltene Initialisierungsbereiche und begrenzte Bereinigung verwenden den VM-Pfad; gewöhnliche persistente Funktionen können das ausgewählte JIT nutzen.

## Eingebetteter VM-Debugger

`VeroScriptDebugger` ist der synchrone In-Process-Debugger für Hosts, die eine `VeroScriptVm` direkt besitzen. Er ist unabhängig von DAP: Er öffnet keine Netzwerkverbindung und codiert kein JSON. Binden Sie `VeroScriptCompile.h`, `VeroScriptDebugger.h` und `VeroScriptVm.h` ein, kompilieren Sie einen Quellcodepuffer oder eine Datei zu einem `FBytecodeModule`, hängen Sie mit `SetDebugger` einen nicht besitzenden Debugger an und führen Sie das Modul aus.

Um den Bytecode-Interpreter zu verwenden, binden Sie `VeroScriptBytecodeVmAssembly.h` ein und rufen vor der Ausführung `VeroScript::BytecodeVm::Configure(vm)` auf.

```cpp
#include "VeroScriptCompile.h"
#include "VeroScriptDebugger.h"
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"

#include <iostream>
#include <sstream>

int main()
{
	VeroScript::FCompileResult compiled =
		VeroScript::VeroScriptCompile::CompileFile("main.vs");
	if (!compiled.bSuccess || !compiled.Module)
	{
		return 1;
	}

	std::ostringstream output;
	std::ostringstream errors;
	VeroScript::VeroScriptVm vm(output, std::cin, errors);
	VeroScript::BytecodeVm::Configure(vm);
	VeroScript::VeroScriptDebugger debugger;
	debugger.SetBreakpoint("main.vs", 4);
	debugger.SetStopCallback(
		[](VeroScript::VeroScriptDebugger& active,
			VeroScript::EDebugStopReason reason)
		{
			if (reason == VeroScript::EDebugStopReason::Breakpoint)
			{
				const auto frames = active.GetStackTrace();
				const auto locals = active.GetLocals();
				(void)frames;
				(void)locals;
			}
			active.SetRunMode(VeroScript::EDebugRunMode::Continue);
		});

	vm.SetDebugger(&debugger);
	const bool ok = vm.Execute(
		*compiled.Module,
		VeroScript::ERunMode::Script);
	vm.SetDebugger(nullptr);
	return ok ? vm.GetProcessExitCode() : 1;
}
```

`SetBreakpoint` verwendet einsbasierte Quellcodezeilen. Ein leeres Datei-Label passt auf jede Datei; ein nicht-leeres Label passt auf das vollständige Label oder dessen Basisnamen. Ein bedingter Haltepunkt wertet seinen Ausdruck im obersten Stack-Frame aus. Auswertungsfehler und falsche Bedingungen überspringen den Halt; boolesche Werte, Zahlen ungleich Null und andere nicht-leere Ergebnisse werden als wahr behandelt.

Der Stop-Callback läuft synchron, während die VM pausiert ist. Verwenden Sie `GetStackTrace`, `GetLocals` und `GetChildren`, um den Zustand zu untersuchen. `Evaluate` ist schreibgeschützt und wertet im ausgewählten Frame aus; verwenden Sie `SetLocal` oder `SetChild`, um einen Wert über eine Debugger-Variable zu schreiben. Setzen Sie den Lauf fort oder wählen Sie `StepIn`, `StepOver` oder `StepOut`, indem Sie aus dem Callback `SetRunMode` aufrufen. Wählt der Callback keinen Modus, bleibt der aktuelle Modus wirksam.

`RequestPause()` ist eine threadsichere kooperative Anforderung, die an VM-Safe-Points beachtet und als `EDebugStopReason::Pause` gemeldet wird. Sie unterbricht keinen nativen Callback gewaltsam. Rufen Sie `ResetPauseRequest()` auf, bevor Sie einen Debugger wiederverwenden, wenn noch eine vorherige Pause-Anforderung ausstehen könnte. `SetDebugger` überträgt keinen Besitz: Der Debugger muss die VM-Ausführung überleben, und die VM muss jeden Callback überleben, der sie nutzt. Das Anhängen eines Debuggers erzwingt das effektive Ausführungs-Backend `Vm` und invalidiert den JIT-Cache.

Für asynchrone Editor-Integration verwenden Sie `VeroScriptDebugSession` oder die DAP-Adapter, die unter [Tooling](../../../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/index.md) und [Debugging](../../../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md) beschrieben sind.

## Eine bestehende Session debuggen

[Eine bestehende Session debuggen](session-debugging.md). `SetDebugBridge`, `ISessionDebugBridge`, `SetDebugBridge(nullptr)`.

## Lokalisierung von Diagnosen

Die Einstiegspunkte der Engine initialisieren die Core-Lokalisierung automatisch. Sie bevorzugen `VERO_LOCALIZATION_DIR`, verwenden dann die in [Lokalisierung von Diagnosen](../../../../../../../VeroScript/Resources/Docs/User/de-DE/localization.md) beschriebene Bereitstellungs-Suchreihenfolge und wählen eine Sprache anhand von `VERO_LANG` oder der System-UI-Sprache. Ein Host benötigt keinen zusätzlichen Initialisierungsaufruf, nur um englische Diagnosen zu erhalten.

Für explizite Katalog- und Sprachsteuerung verwenden Sie `VeroScript::Locale` direkt:

```cpp
#include "VeroScriptLocale.h"

#include <iostream>
#include <string>

int main()
{
	std::string error;
	if (!VeroScript::Locale::LoadCatalogDirectory("localization", &error))
	{
		std::cerr << error << '\n';
		return 1;
	}

	if (!VeroScript::Locale::TrySetLanguageFromTag("zh-CN"))
	{
		return 2;
	}

	const std::string language = VeroScript::Locale::GetLanguageTag();
	std::cout << language << '\n';
	return 0;
}
```

`LoadCatalogDirectory` ersetzt den prozessweiten Katalogbaum. Eine Bibliothek oder ein Standardbibliotheks-Wurzelverzeichnis kann `MergeCatalogDirectory` verwenden, um einen benachbarten `localization/`-Baum hinzuzufügen; vorhandene Message-IDs bleiben erhalten, sofern kein Überschreiben angefordert wird. Core-Sprach- und Katalogoperationen sind threadsicher, `VeroScriptSession` selbst ist jedoch nicht intern threadsicher. Hosts sollten festlegen, wann Sprachwechsel zulässig sind, damit gemeinsam genutzte Prozesse die Anzeigesprache nicht mitten in einer Anfrage umstellen. Siehe [Lokalisierung von Diagnosen](../../../../../../../VeroScript/Resources/Docs/User/de-DE/localization.md) für Message-IDs, Platzhalter und englische Fallback-Regeln.

## Langlebige Sessions

`VeroScriptSession` ist für einen Editor, ein Spiel oder ein Host-Tool gedacht, das Skripte über mehrere Läufe hinweg besitzt. Eine Session kann:

- Module laden, ausführen, neu laden und zurücksetzen;
- native Funktionen, Host-Typen, Felder, Eigenschaften, Methoden, Operatoren und generische Host-Typ-Templates registrieren;
- Ausgabe-, Diagnose-, Aufruf-Interzeptor- und Mutations-Callbacks installieren;
- VM-, Mixed- oder JIT-Ausführung wählen und Bytecode-Caching konfigurieren;
- kooperative Instruktions-/Zeitlimits, Abbruch und Standardbibliotheks-Fähigkeiten festlegen;
- zustandserhaltendes Hot Reload explizit aktivieren.

Session-Aufrufe sind nicht intern synchronisiert. Der Host sollte einen einzelnen Steuerungsthread für `Load`, `Run`, `Reload` und `Clear` verwenden und Reloads anfordern, während keine Ausführung aktiv ist.

Eine typische langlebige Session sieht wie folgt aus:

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptSession.h"

#include <iostream>
#include <string>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::VeroScriptSession session(host);

	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	std::string configError;
	if (!session.ApplyConfig(config, &configError))
	{
		std::cerr << configError << '\n';
		return 1;
	}

	const VeroScript::FRunResult load = session.LoadFile("main.vs");
	if (!load.bSuccess)
	{
		return load.ExitCode;
	}

	const VeroScript::FRunResult run = session.Run();
	return run.ExitCode;
}
```

<a id="apply-config-result"></a>

`ApplyConfig` gibt bei einer abgelehnten Konfiguration `false` zurück und kann den Grund über `OutError` melden. Prüfen Sie dies vor dem Laden oder Ausführen. Validierungsablehnungen treten auf, bevor die Konfiguration übernommen wird; Allokations- oder Callback-Kopierausnahmen können sich nach teilweisen Änderungen fortpflanzen und garantieren daher keinen Rollback.

`IEngineHost` muss die Session überleben und empfängt `print`- sowie Diagnosezeilen-Callbacks. Schließen Sie Registrierungen über `RegisterNative`, `RegisterHostType` und `RegisterHostMember` vor `Load` ab, damit der Compiler Host-Deklarationen auflösen kann. Die Registry überlebt `Reload` und `Clear`; lesen Sie sie über `GetBindingCatalog` aus oder exportieren Sie sie mit `ExportBindingsToFile` für IDE-, LSP- und DAP-Konsumenten.

Die Session stellt außerdem `CompileFile`/`CommitCompiledFile`, `ReloadCompiledModule`, `LoadPackage` und `ReloadPackage` bereit. Damit können Editoren, Paket-Loader und Hot-Update-Systeme Kompilierung und Übernahme trennen. Verifizieren Sie `CanonicalSignedBytes` eines Pakets, bevor Sie eine Vertrauensgrenze überschreiten.

`BuildPackage`/`ReadPackage` sowie `LoadPackage`/`ReloadPackage` der Session arbeiten auf Core-Images (`.vslib` oder einem rohen kompilierten Anwendungs-Image). Eine Standard-ZIP-Datei `.vsapp` ist ein äußerer Anwendungscontainer; verwenden Sie für dieses Format den Application-Dienst sowie `LoadApplication`/`ReloadApplication`. Speichern Sie kein rohes Core-Anwendungs-Image mit der Endung `.vsapp`, um es als Standardcontainer zu behandeln.

## Bindungsgrenze

Skripte können nur Host-Funktionen oder -Member aufrufen, die der Host registriert hat und die der Compiler auflösen kann. Bindungsbeschreibungen müssen Parameter- und Rückgabeinformationen zusammen mit Host-Typ-, Container-Element- oder Schlüssel-/Werttypinformationen angeben. Doppelte Namen, Null-Callbacks und Konflikte mit Builtins werden abgelehnt.

Wertkopien von Host-Structs erfordern einen geeigneten Clone-Callback. Host-Objekt-Handles folgen den durch die Host-Registrierung festgelegten Lebensdauer- und Besitzregeln. Die vollständige Bindungs-API wird durch die öffentlichen `VeroScriptCpp`-Header definiert.

Die öffentliche Aufruf- und Erweiterungsoberfläche umfasst außerdem:

- `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `ConstructObject`, `GetField`/`SetField` sowie Zugriff auf globale Variablen;
- Rückschreiben veränderbarer `ref`-Argumente, ohne Rückschreiben bei Fehler oder Exit;
- `RetainCallable`/`InvokeCallable`, um einen Skript-Funktionswert über einen nativen Callback hinaus aufzubewahren;
- `SetInstanceCallInterceptor`, `SetMutationCallback` und `ApplyClassDefaults`;
- `RegisterGenericHostTypeTemplate`/`InstantiateGenericHostType`, Typaliase, externe Serialisierung und Objekt-Referenzaufzählung;
- `SetJitPolicy`, `SetJitCacheLimits`, `GetJitCacheStats`, `GetLastJitStats`: Die Wiederverwendung erfordert eine ausgewählte Factory, eine effektive Richtlinie ungleich VM sowie `FJitPolicy::bReuseSessionCode`. Berechtigte Aufrufe von `Run`, `CallFunction`, `CallMethod` und vorgehaltenen Callables teilen sich einen Generations-Cache und ein Kompilierungskontingent. Ein Wert von Null für `MaxCompileAttempts` oder `MaxCachedEntries` bedeutet unbegrenzt, nicht deaktiviert. Persistente Sessions und stabile Callbacks können Code wiederverwenden; native Kataloge müssen über `IHostBindingCatalog::GetRevision()` eine Laufzeitrevision veröffentlichen. Gesteuerte native Ausführung kann Code wiederverwenden, wenn das Backend alle erforderlichen Steuerungsfähigkeiten bereitstellt; die Session bewahrt diesen Fähigkeitskontext über VMs hinweg. Änderungen an Konfiguration, Richtlinie, Backend, Modul oder Bindungen invalidieren vorgehaltenen Code; ein fehlgeschlagener Reload behält das vorherige Programm bei. Die Standardwerte betragen 8 MiB ausführbaren Code und 32 MiB vorgehaltene Nutzdaten. `GetJitCacheStats` meldet die abgeschlossene Generationsabrechnung; `GetLastJitStats` beschreibt den letzten Aufruf, nicht den prozessweiten Speicherverbrauch.

`VeroScriptSession` ist nicht intern threadsicher. Verwenden Sie den Erstellungs-Thread für gewöhnliche Session-Aufrufe und die abschließende Zerstörung. Host-Callbacks können auf VM-Worker-Threads laufen, synchronisieren Sie daher externen Zustand. Standardmäßig setzt `RetainCallable` `bOwnerThreadOnly = true`: Der Aufruf des vorgehaltenen Callables auf einem anderen Thread schlägt fehl, selbst wenn der Host den Zugriff serialisiert. Um threadübergreifende Aufrufe zu erlauben, übergeben Sie explizit `false` als zweites Argument an `RetainCallable` und serialisieren Sie extern jeden Zugriff auf die Session, einschließlich Ausführung, Konfiguration, Reload und Zerstörung.

Skriptbereinigung ist ebenfalls eine aktive Session-Operation: Das Zurücksetzen oder Ersetzen eines Programms, das Deaktivieren von Hot Reload, das Freigeben eines vorgehaltenen Callables und das Zerstören der Session können Skript-Destruktoren und Host-Callbacks auslösen. Diese Callbacks dürfen nicht erneut APIs aufrufen, die dieselbe Session ausführen oder verändern. `RetainCallable` lehnt während der Bereinigung außerdem neue Wurzeln ab. Planen Sie weitere Session-Arbeit erst nach Rückkehr der Bereinigung ein; gewöhnliche Ausführungs-Callbacks dürfen weiterhin Callable-Werte aufbewahren.

## Beobachtbarkeit des nativen JIT

`FJitStats::CostModelVmFallbacks` ist die Teilmenge von `Fallbacks`, die bewusst auf der VM belassen wurde, weil ein gültiger kompilierter Pfad voraussichtlich langsamer wäre. Dies ist weder ein Kompilierungsfehler noch eine Semantikänderung. `FJitStats::NativeTypedLoopExecutions` zählt Aufrufe nativer typisierter Schleifen-Kernel, einschließlich Aufrufen, die einen quellcodesichtbaren Laufzeitfehler melden. Es handelt sich nicht um einen Erfolgszähler. Beide sind Beobachtungen des jeweils letzten Laufs; Null beweist nicht, dass ein Ziel oder Feature nicht verfügbar ist.

<a id="threads-and-hot-reload"></a>

## Threads und Hot Reload

Der Host ist dafür verantwortlich, Thread-Grenzen zwischen VM-Ausführung, Session-Steuerung und nativen Callbacks zu koordinieren. Hot Reload ist opt-in. Kompatible Closures einschließlich ihres erfassten `this` können migriert werden, wenn Funktionsidentität sowie Namen und Typen der Captures kompatibel bleiben. Hinzugefügte oder entfernte Captures, geänderte Capture-Typen, nicht neu zuordbare Funktionen, aktive Kanäle und inkompatible Typänderungen werden abgelehnt. Vom Host vorgehaltene Callable-Handles laufen ab, wenn ihre Registrierungsgeneration erfolgreich ersetzt wird; die Bereinigung bewahrt Graphen, die mit lebenden globalen Variablen oder Wertwurzeln geteilt werden. Native Nebeneffekte bleiben außerhalb der Skriptzustandstransaktion.

Bei aktiviertem zustandserhaltendem Hot Reload können kompatible globale Variablen, Objekte und Container-Identitäten migriert werden; neu hinzugefügte Felder erhalten Sprach-Standardwerte. Ein Reload kompiliert, validiert und migriert vor dem Commit, und ein Initialisierungsfehler belässt das letzte funktionierende Modul verfügbar. Das Deaktivieren von Hot Reload oder der Aufruf von `Clear` gibt vorgehaltene Werte regulär frei, einschließlich Referenzzyklen. Hot Reload überspringt den Bytecode-Cache, sodass `Reload` den aktuellen Quellcode neu kompiliert.

Für die stabile sprachübergreifende C-ABI siehe [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md). Für In-Memory-Einstiegspunkte im Browser und unter WebAssembly siehe [WebAssembly/WASM SDK](../../../../../../Platform/WebAssembly/Resources/Docs/User/de-DE/index.md).

## Kontingente für vorgehaltene Bytes

Ein Wert von Null für `MaxNativeBytes` oder `MaxRetainedPayloadBytes` erlaubt keine vorgehaltenen Bytes in der jeweiligen Kategorie; diese Byte-Grenzwerte unterscheiden sich von den unbegrenzten Null-Richtlinienbudgets.

## Explizite Auswahl des JIT-Backends

Ohne installierte Modulumgebung wählen Core und das C++ SDK keine konkrete JIT-Implementierung automatisch aus. Verwenden Sie `LoadJitBackend` aus `VeroScriptJitBackendLoader.h`, um eine Backend-Datei oder ein Verzeichnis zu laden, und weisen Sie die gemeinsame Factory `FEngineConfig::JitBackendFactory` zu. Sessions akzeptieren `SetJitBackendFactory` oder `SetJitBackendPath`. Ein leerer Pfad entfernt das Backend; ein fehlgeschlagenes Laden behält das aktuelle Backend und den Cache bei.

Stream-Überladungen von `RunSource` / `RunFile` können eine JIT-Factory gefolgt von einer VM-Factory entgegennehmen; kürzere Überladungen liefern keinen Interpreter. Verwenden Sie `FStreamEngineHost` mit `FEngineConfig` für pfadbasierte Auswahl oder Standardwerte der Modulumgebung gemäß [Auswahl des Service-Backends](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection). `Vm` und die interpretierten Teile von `Mixed` benötigen eine verfügbare VM-Factory; explizites `Jit` benötigt zusätzlich eine JIT-Factory. Ein konfigurierter Host kann diese aus seiner Modulumgebung auflösen oder explizite Factories erhalten. Debugging und zustandserhaltendes Hot Reload erfordern eine geeignete VM. Statisches Core AOT kann `Mixed` ohne dynamische JIT-Factory nutzen, interpretierte Initialisierung und Fallback erfordern jedoch weiterhin eine VM.

Das Installieren einer Debug-Brücke gibt vorgehaltenen Session-JIT-Code frei. Wenn die Brücke später keinen Debugger mehr zurückgibt, können nachfolgende Aufrufe erneut mit der ausgewählten Factory kompilieren. Das Trennen bricht das Skript nicht ab und zerstört die Session nicht. Die öffentlichen Layouts von Core und C++ haben sich geändert; bauen Sie native Konsumenten mit passenden SDKs neu.

## Kooperativer Abbruch

Konfigurieren Sie ein gemeinsames `FExecutionControl` über `ApplyConfig` oder `SetExecutionControl`. `Session::RequestCancel()` darf auf einem Protokoll-Thread laufen, auch während der Besitzer diese Steuerung an einem Leerlaufpunkt ersetzt. Es bricht einen gemeinsamen Snapshot der aktuellen Steuerung ab; Null ist eine No-Op, und ein Abbruch wird nicht auf eine andere Steuerung übertragen. `GetExecutionControl()` ist eine entliehene Referenz des Besitzer-Threads. Der Abbruch ist kooperativ und kann keinen nativen Callback unterbrechen. Setzen Sie das Token vor der Wiederverwendung zurück. Warten Sie Abbruchaufrufer und Ausführungen ab, bevor Sie die Session zerstören; das Trennen eines Debuggers bleibt eine getrennte Operation.

Sessions, die dasselbe `FExecutionControl`-Token teilen, teilen auch dessen Abbruchzustand. Warten Sie den Abschluss früherer Abbruchaufrufe ab, bevor Sie `Reset()` aufrufen und das Token wiederverwenden, damit eine alte Anforderung nicht die nächste Ausführung abbricht, die dieses Token wiederverwendet.

## Verwalteter Speicher in einem C++-Host

Binden Sie `VeroScriptMemory.h` für die Core-Funktionen `Memory::*` ein. `FEngineConfig::MemoryLimits` gilt sowohl für konfiguriertes `RunSource` als auch für `RunFile`. `MaxBufferBytes` begrenzt die Kapazität eines einzelnen besessenen Puffers; `MaxRetainedBytes` begrenzt das gemeinsame Budget für besessene und entliehene Regionen. Das Pro-Region-Limit gilt auch für die Länge einer externen Region. Null bedeutet für diese beiden Grenzwerte unbegrenzt.

Eine Session besitzt einen einzelnen Speicherkontext über Ausführungs-VMs hinweg. Verwenden Sie `GetMemoryContext()`, `SetMemoryLimits()` und `GetMemoryStats()` auf dem Besitzer-Thread. Das Ändern von Grenzen erfordert ruhende Ausführung; eine abgelehnte Reduzierung lässt die alten Grenzen unverändert. Ein abgelehntes Speicherlimit in `ApplyConfig` lässt ebenfalls die übrigen Ausführungseinstellungen unverändert. Worker teilen das Budget und verwenden ihre eigenen Thread-Domains. Verwenden Sie innerhalb eines nativen Callbacks das entliehene `FNativeCallContext::MemoryServices` für Kontext, Arbeitsprüfungen, Binding Catalog und Argumentadressen dieser Ausführung. Behalten Sie diese Dienste nach dem Callback nicht bei. `Capabilities.bAllowMemoryAddress` steuert den Adresszugriff; eine Rohadresse hält Bytes nicht am Leben. Prüfen Sie vor dem Freigeben einer Adresse über einen eigenen nativen Callback `MemoryAddressesAllowed()`; direkte Host-Aufrufe von Core-Speicherfunktionen liegen weiterhin in der Verantwortung des Hosts.

`Clear` und Reload bewahren den Kontext. Kompatibles Hot Reload bewahrt Regionsidentitäten; eine fehlgeschlagene Ersatz-Initialisierung stellt das alte Programm wieder her. Die Zerstörung der Session führt die Skriptbereinigung aus, bevor die Zugriffsdomain geschlossen wird. Schließen Sie den entliehenen Kontext nicht manuell und behalten Sie seine Referenz nach Zerstörung der Session nicht bei. Ein erworbener Lease hält Bytes bis zu `Memory::ReleaseLease` am Leben, auch nach Zerstörung der Session; die Freigabe ist threadsicher, der Host muss jedoch nativen Zugriff vor der Freigabe abschließen oder synchronisieren. Der Besitzer einer externen Region und die Daten ihres Freigabe-Callbacks müssen alle Regionsaliase und Leases überleben, und ihr Callback darf keine Ausnahmen werfen.

Siehe das SDK-Beispiel `CppMinimal/memory.cpp` und die Core-[Speicherreferenz](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md). Laufzeit-Speicheroperationen und Regionstypen werden in eigenständiger C++-AOT-Ausgabe nicht unterstützt; der Emitter meldet einen Fehler. Ein ungenutzter Import von `memory.vs` oder `core.vs` bleibt unterstützt.

Die Übergabe von `false` an `RetainCallable` überträgt nicht die Speicherdomain der Session. Selbst bei extern serialisiertem Zugriff erfordern Regionsoperationen weiterhin den Besitzer-Thread der Session; ein Callable, das auf einem anderen Thread auf eine Region zugreift, schlägt mit `diag.memory_wrong_thread` fehl. Skript-Worker verwenden ihre eigenen Speicherdomains.

## Öffentliche Modul-Makros

`Defines` und `PredefinedMacros` initialisieren jedes Modul unabhängig voneinander. Engine und Session verwenden den Core-Modul-Loader: Explizite Importe machen `#export define`-Makros sichtbar, und `export import` leitet sie weiter (die ältere Schreibweise `#define_export` wird in 0.8.1 zur Kompilierzeit abgelehnt). Gewöhnliches `#define` bleibt privat; `ImplicitImportPaths` macht nur Deklarationen sichtbar. `SourceOverlays` folgt denselben Regeln. Siehe die [Präprozessor-Referenz](../../../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/preprocessor.md).

Nach dem Bearbeiten einer Makro-Abhängigkeit laden Sie eine Datei-Session mit `Reload()` neu und führen sie erneut aus, um die Initialisierung abzuschließen, oder laden den aktualisierten Quellcode mit `LoadSource()`. Bei aktiviertem Hot Reload migriert `Reload()` kompatiblen globalen Zustand; `LoadSource()` ersetzt das Modul und setzt dessen Zustand zurück. Die öffentliche Makroschnittstelle ändert das Bytecode-Layout: Bauen Sie bereitgestellte `.vslib`/`.vsapp`-Dateien mit diesem Core neu und kompilieren Sie native Konsumenten gegen die passenden Core- und C++-SDKs neu.

## Compile-Zeit-Annotationsverarbeitung

Konfigurieren Sie Engine und Session über `FEngineConfig::AnnotationProcessing`; die Session bietet zusätzlich `SetAnnotationProcessing`/`GetAnnotationProcessing`. Frieren Sie die Prozessor-Registry mit `Freeze()` ein und halten Sie sie unveränderlich. Factories erzeugen unabhängige Prozessoren für jede Deklarationsvorbereitung. Halten Sie deren native Bibliotheken und Callback-Captures am Leben. Konfigurieren Sie `FCppCodegenBackend` für C++ AOT über `FCodegenOptions::AnnotationProcessing`.

Prozessoren laufen synchron auf dem kompilierenden Thread. Vorbereitungs-Callbacks dürfen dieselbe Session nicht ausführen oder verändern; solche wiedereintretenden Operationen werden abgelehnt. Abbruch propagiert die Core-Ausnahme `FAnalysisCancelled`. Abbruch oder Kompilierungsfehler bewahren das aktive Programm. `FRunResult::Diagnostics` behält Warning/Information/Hint bei, und der Fehlerstream meldet sie ebenfalls; nicht-fatale Diagnosen verwandeln Erfolg nicht in Fehlschlag. Ergebnisse von `RunSource`/`RunFile` enthalten Kompilierungs- und Ausführungsdiagnosen.

Verwenden Sie `ReadDependency` für externe Eingaben, die die Generierung beeinflussen. Cache-Treffer bereiten Deklarationen dennoch zuerst vor; Prozessoridentität, Konfiguration, generierter Inhalt und Abhängigkeiten gehen in den Cache-Schlüssel ein. Setzen Sie `Cacheable=false` für Prozessoren, deren Ergebnisse nicht reproduzierbar sind. Benutzerdefinierte Budgets gelten auch für importierte Bibliotheken mit generierten Deklarationen. Siehe `VeroScriptAnnotationProcessing.h` und `VeroScriptProgramPreparation.h` im Core sowie den baubaren SDK-Konsumenten in `CppMinimal/main.cpp`.

## Konsolenintegration des Hosts

`IEngineHost` kann `QueryConsole` und `ExecuteConsole` mithilfe der Typen in `VeroScriptConsole.h` implementieren. Standardimplementierungen melden keine Terminalfähigkeiten. `HasConsoleTextOutput`/`WriteConsoleText` aktivieren exakte Textausgabe ohne Zeilenumbruch; `FlushConsoleText` schließt ausstehenden Text ab. `FStreamEngineHost` leitet diese Operationen an seinen zugrunde liegenden Stream weiter. Callback-Hosts müssen Worker-Aufrufe synchronisieren und bis zum Abschluss der Bereinigung am Leben bleiben. Die VM stellt geänderten Stil und geänderte Sichtbarkeit an Ausführungsgrenzen wieder her. Der Terminalzustand ist gemeinsam genutzt: Koordinieren Sie vollständige Farb-/Text-/Cursor-Sequenzen über Tasks hinweg.

Die Terminalschnittstelle fügt virtuelle Methoden hinzu. Kompilieren Sie beim Upgrade den Host und zugehörige native Erweiterungen mit Core-/C++-SDK-Bibliotheken aus demselben Build neu. Bei Verwendung von JIT stellen Sie ebenfalls das passende Backend bereit.

## Allgemeine Compile-Verarbeitung

Engine und Session leiten `FEngineConfig::CompileProcessing` weiter; die Session bietet außerdem `SetCompileProcessing`/`GetCompileProcessing`. C++ AOT verwendet `FCodegenOptions::CompileProcessing`. Frieren Sie `FCompileProcessorRegistry` vor dem Kompilieren ein. Jede Kompilierung besitzt ihre Prozessorinstanzen über `RawSource`, `ActiveSource`, `Types`, `Members` und `Bodies` hinweg; vorbereitete AOT-Emission verwendet akzeptierte Generierungen wieder. Callbacks laufen auf dem kompilierenden Thread und dürfen dieselbe Session nicht erneut betreten.

Verwenden Sie `ReadDependency` für Generierungseingaben und `Cacheable=false` für nicht-deterministische Prozessoren. Generierung, Abhängigkeiten, Annotationsdefinitionen, Kommentaraufbewahrung und Budgets gehen in die Identität des Bytecode-Caches ein; die Verarbeitung läuft vor einem Cache-Treffer dennoch ab. Eine fehlgeschlagene oder abgebrochene Ersetzung behält das aktive Session-Programm bei. `CompileProcessing` und die ältere `AnnotationProcessing`-Registry teilen sich Core-Transaktionen und Budgets. Bei reinen Annotations-Hosts erhöht das Anheben des älteren Operations-/Quellcodebudgets auch den unveränderten allgemeinen Standardwert; eine explizit konfigurierte allgemeine Registry oder ein explizites Budget bleibt maßgeblich.

Annotationsnamen unterscheiden standardmäßig zwischen Groß- und Kleinschreibung. Um ASCII-Schreibvarianten zu akzeptieren, übergeben Sie `false` als letztes Argument an `RegisterAnnotation` oder setzen `FAnnotationDefinition::CaseSensitive=false` in `CompileProcessing.AnnotationDefinitions`. Die Session nutzt ihre Bindungs-Registry, eine unveränderliche Modulumgebung ihren veröffentlichten Katalog, und C++ AOT akzeptiert den Katalog über `FCodegenOptions::Bindings`. Die Richtlinie steuert Prozessor-Abonnements und Laufzeit-Reflection; `annotation_info.matches_name()` und `annotation_definition_info.case_sensitive()` legen sie offen. Die Schreibweise im Quellcode bleibt erhalten. Argumentnamen und Metadatenschlüssel bleiben exakt. `@` ist signifikant für `matches_name()` und `find_annotations()`; `has_annotation()` akzeptiert auch Namen ohne `@`. Überlappende groß-/kleinschreibungssensitive und -insensitive Registrierungen werden abgelehnt, und Richtlinienänderungen invalidieren Bytecode-Caches. Diese Reflection-Abfragen erfordern die Core-Laufzeit (VM, Mixed oder gehostetes JIT); eigenständiges C++ AOT lehnt sie ab.

`CommentRetention` steuert aufbewahrte Quellcodekommentare; Laufzeitabfragen auf Annotationen und Kommentare stehen über die VM zur Verfügung. Bauen Sie native Konsumenten und binäre Skriptpakete nach dieser Änderung am Quellcode-Metadatenformat gegen passende Core-/C++-Bibliotheken neu. Siehe `VeroScriptCompileProcessing.h`, `VeroScriptSourceMetadata.h` und das SDK-Beispiel `CppMinimal/main.cpp`.

Verwenden Sie beim Aktualisieren von Core-/C++-SDKs ein frisches Build-Verzeichnis oder bauen Sie alle nativen Objekte neu. Führen Sie bei lokalisiertem MSVC und Ninja unter Windows in der Developer Command Prompt vor sowohl der CMake-Konfiguration als auch den Builds `chcp 65001` aus, damit das erkannte Include-Präfix und die Compilerausgabe dieselbe Codierung verwenden. Andernfalls können Header-Änderungen von Ninja unbemerkt bleiben.

### Deklarationen inspizieren

<a id="declaration-inspection"></a>

Verwenden Sie `VeroScriptCompile::InspectFile(path, options)` für Deklarationen und Diagnosen. Verwenden Sie `InspectSource(source, fileLabel, options, mode)` für Quellcode im Speicher oder die Überladung von `InspectFile`, die einen Modus entgegennimmt. Übergeben Sie dieselben Compile-Optionen und dieselbe Modulumgebung wie der Host. Importe, Vorverarbeitung und Compile-Erweiterungen nehmen in beiden Modi teil.

`Declarations` ist der Standard. Nach Prüfung von `bSuccess` lesen Sie die Deklarationen mit `GetDeclarations()`. Wählen Sie `EDeclarationInspectionMode::FullCompile`, um gewöhnliche Funktionsrümpfe zu prüfen und `CompiledModule` aus derselben Vorbereitung zu erhalten.

Um erfolgreiche Inspektionsergebnisse wiederzuverwenden, setzen Sie `FCompileOptions::bTrackInputSnapshot`. Halten Sie die Compile-Optionen und einen etwaigen Build-Plan deckungsgleich. Prüfen Sie vor der Wiederverwendung, dass das optionale `InputSnapshot` vorhanden ist und `InputSnapshot->AreInputsCurrent()` `true` zurückgibt.

## Skript-Compile-Erweiterungen

`FEngineConfig::ScriptCompileExtensions` konfiguriert Compiler-Skripte; die Session stellt `SetScriptCompileExtensions`/`GetScriptCompileExtensions` bereit. Konfigurieren Sie `Roots`, optionales `RegistrationEntry`, `Configuration`, Quellcode-Overlays und Standardbibliothekspfade vor dem Laden. `import compiler "builder.vs";` im Quellcode ist standardmäßig aktiviert; `bAllowSourceImports=false` deaktiviert diesen Einstiegspfad. Stellen Sie die passende `compiler.vs` mit dem SDK bereit.

Erweiterungen laufen in einer isolierten VM auf dem kompilierenden Thread und bewahren ihren Zustand über Phasen hinweg. Generierter Geschäftscode läuft im ausgewählten Backend. Geschäftsbindungen stehen Erweiterungen nicht automatisch zur Verfügung; stellen Sie explizit reine Compiler-`Bindings` bereit und halten Sie sie während der gesamten Kompilierung am Leben. Compiler-Callbacks dürfen dieselbe Session nicht ausführen oder verändern. Gebundene native Callbacks unterliegen weiterhin der Host-Autorisierung.

Ein leeres `ExecutionControl` der Erweiterung erbt das Laufzeit-Token von Engine/Session. In der Session folgt es `SetExecutionControl`; ein explizit übergebenes Token bleibt unabhängig, selbst wenn es anfangs mit dem Laufzeit-Token identisch ist. Setter wirken auf nachfolgende Kompilierungen/Reloads. `MaxInstructions`, `TimeoutMilliseconds`, Pfad- und Brückengrenzen der Erweiterung sind von den Geschäftsausführungsgrenzen getrennt; der Abbruch ist kooperativ und kann native Callbacks nicht unterbrechen.

Erweiterungsidentität, Konfiguration, Quellen, generierte Ergebnisse und deklarierte Abhängigkeiten gehen in die Cache-Validierung ein. Lesen Sie Generierungseingaben über Compiler-Abhängigkeitsdienste; zusätzliche native Bindungen deaktivieren die Wiederverwendung, sofern sie nicht explizit mit einer stabilen `BindingConfiguration` als deterministisch deklariert werden. Eine fehlgeschlagene Erweiterungskompilierung oder ein fehlgeschlagener Reload bewahrt das aktive Session-Programm. Bauen Sie nach einem Upgrade alle nativen Konsumenten und binären Skriptpakete mit passenden Core-/C++-SDK-Bibliotheken neu. Der SDK-Konsument `CppMinimal` testet Session- und AOT-Erweiterungspfade.

`GetScriptCompileExtensions` gibt die konfigurierten Optionen zurück und behält ein geerbtes Null-Control bei. Das Auslesen der Optionen, Ändern unabhängiger Felder und erneute Setzen bewahrt die Vererbung.

## Modulumgebungen und native Erweiterungen

Setzen Sie `FEngineConfig::ModuleEnvironment` vor dem Prüfen, Laden oder Ausführen auf einen unveränderlichen Snapshot von `FModuleEnvironment::Create`. Engine und Session verwenden dessen Modulzuordnung, Abhängigkeitsbereiche, Ressourcen, Compiler-Richtlinien und native Verträge. Ein zugeordnetes Speichermodul kann mit seinem kanonischen Pfad `veroscript-module:/...` an `CheckFile`/`RunFile`/`LoadFile` übergeben werden. Importe werden durch den Snapshot autorisiert; die Installation importiert Deklarationen nicht automatisch.

Wenn die Umgebung `Bindings` bereitstellt, legen `GetBindingCatalog`, der Bindungsexport und die Session-Debug-Ansicht diesen Katalog offen. Erstellen Sie kombinierte Bindungen vor der Veröffentlichung der Umgebung mithilfe einer einzelnen Staging-Registry (oder der Basis-Registry von `FNativeExtensionRegistry`), um Typ-IDs zu bewahren. Die Session lehnt kollidierende lokale Bindungen und nachfolgende Registrierungen ab; `GetBindingRegistry` wirft `std::logic_error`, solange die veröffentlichte Umgebung den Katalog besitzt. Eine Umgebung ohne Katalog kann weiterhin lokale Session-Registrierungen nutzen.

Eine Umgebung kann nicht ersetzt werden, solange eine Session ein geladenes Programm besitzt. Beenden Sie die Ausführung, rufen Sie `Clear` auf, wenden Sie dann die neue Konfiguration an und laden Sie erneut. Eine durch Validierung abgelehnte Konfiguration bewahrt das vorherige Programm und die Einstellungen; ein Kompilierungsfehler bewahrt das aktive Programm. Ausnahmen aus `ApplyConfig` folgen dessen [Konfigurationsergebnis-Vertrag](#apply-config-result). Callbacks und entkommene native Objekte behalten ihren Erweiterungscode bei; geben Sie Tasks, Callable-Handles und Objekte frei, bevor Sie Host-Ressourcen entladen. Laden Sie native Bibliotheken über die explizite API `VeroScriptNativeExtensionLoader.h`; bauen Sie Konsumenten und native Module mit dem passenden Core-/C++-SDK und gemeinsamer CRT neu. JIT-Backends behalten ihr separates Ladeprotokoll bei.

Der aktuelle Kompilierungspfad für Umgebungen nutzt die Core-Vorbereitung direkt und verwendet nicht den persistenten Bytecode-Cache von Session/Engine. Reines Skript-AOT unterstützt den Snapshot; Programme, die Laufzeitverträge für native Pakete erfordern, werden abgelehnt, bis ein Ziel-Laufzeitadapter bereitgestellt wird.

`GetModuleEnvironment` behält den aktuellen Snapshot bei; das entliehene `ModuleEnvironment` der Debug-Ansicht legt zugeordnete Speicherquellen und Provider-Verträge offen. Explizite Quellcode-Overlays haben Vorrang. Diese beschreiben Kompilierungseingaben, keine eingefrorene Kopie des geladenen Hauptquellcodes; der Host veröffentlicht weiterhin tatsächliche `LoadSource`-Revisionen.

## Die gemeinsame C++-Host-Bibliothek verwenden

<a id="shared-cpp-host"></a>

Die optionale Bibliothek `VeroScriptCppHost` ist für Windows-, Linux- und macOS-Builds verfügbar. Eine Desktop-C++-Distribution, die mit `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON` gebaut wurde, enthält die Bibliothek und den passenden Ausführungsvertrag in ihrer Komponente `Runtime`. Um Ihr Paket zu prüfen, suchen Sie in dieser Komponente nach `lib/cmake/VeroScriptCppHost/VeroScriptCppHostConfig.cmake`. Android- und iOS-C++-SDKs verwenden das statische Layout.

Aktivieren Sie beim Bauen aus dem Quellcode dieselbe Option bei verfügbarem Bytecode-VM-Target und installieren Sie anschließend die Komponenten `VeroScriptExecutionContract` und `VeroScriptCppHost` in dasselbe Präfix. Setzen Sie `CMAKE_PREFIX_PATH` Ihres Host-Projekts auf das entpackte oder installierte `Runtime`-Verzeichnis oder auf Ihr Installationspräfix aus dem Quellcode-Build. Ersetzen Sie `my_host` durch Ihr bestehendes Target. Stellen Sie unter Windows das `bin`-Verzeichnis des gewählten Präfixes beim Start für den Host bereit, damit er die DLL und ihre Laufzeitabhängigkeiten laden kann.

```cmake
find_package(VeroScriptCppHost CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCppHost)
```

Binden Sie `VeroScriptCppHost.h` ein und rufen Sie `CreateCppHostSession(host)` mit Ihrem `IEngineHost` auf. Prüfen Sie auf ein Null-Ergebnis, auch wenn die SDK-ABI-Identität abweicht. Rufen Sie auf dem Erstellungs-Thread `Configure` vor dem Laden von Quellcode auf. Die Bibliothek liefert ihre gelinkte Bytecode-VM als Fallback, wenn Sie die VM-Auswahl offenlassen. Verwenden Sie `LoadSource`, `Run` und `CallFunction` über `ICppHostSession`.

Eine unabhängige native Erweiterung kann das Header-only-Target `VeroScript::VeroScriptExecutionContract` linken. Übergeben Sie deren Pfad und Registrierungsoptionen als `FCppHostExtension` an `CreateEnvironment` und verwenden Sie die resultierende Umgebung in Ihrer Konfiguration. Verwenden Sie denselben SDK-Build, C++-Sprachmodus und dieselbe Laufzeit für Host, Bibliothek und Erweiterungen. Halten Sie `IEngineHost` und die Bibliothek während der Nutzung am Leben. Rufen Sie `Release()` auf dem Erstellungs-Thread auf und geben Sie alle zurückgegebenen Werte, Umgebungen und Dienste frei, bevor Sie die Bibliothek entladen.

## Exakte Numerik-APIs

`SetNumericLimits`/`GetNumericLimits` an der Session konfigurieren `FNumericLimits`. `VeroScriptNumerics.h` stellt unveränderliche `FBigInteger`/`FRational` sowie geprüfte `Numerics::Try*`-Operationen mit `FNumericOperationContext` (`Limits`/`Work`) bereit. Null wählt endliche Standardwerte; Arbeit/Abbruch, Fehler und unveränderte Ausgaben im Fehlerfall bleiben explizit. Eigenständiges Quellcode-AOT lehnt Core-Exaktnumerik-Operationen derzeit ab.

## Begrenzte Bereinigung nach Unterbrechung

<a id="bounded-interruption-cleanup"></a>

Ein Instruktionslimit, ein Timeout oder ein Abbruch beendet die gewöhnliche Ausführung. Der Kern führt die `finally`-Blöcke betretener Gültigkeitsbereiche und erforderliche Skript-Destruktoren mit einer separaten gemeinsamen Reserve von **16.384 logischen Instruktionen und 50 ms** aus. Synchrone verschachtelte Aufrufe und temporäre Bereinigungs-VMs teilen sich diese Reserve. Das ursprüngliche erschöpfte Limit oder Abbruch-Token lehnt die Bereinigung nicht sofort ab; bestehende Berechtigungen bleiben wirksam. Die Bereinigung kann keine Tasks starten, nicht auf Konsoleneingaben warten und den ursprünglichen Fehler nicht durch `exit` ersetzen.

Die erste Beendigung bleibt der primäre Fehler. Sekundäre Fehler erscheinen in `FRunResult.Diagnostics` und `VeroScriptVm::GetCleanupDiagnostics()`. Nach erfolgreicher Bereinigung darf der Host Limits aufheben oder das Abbruch-Token zurücksetzen und erneut aufrufen. Geschäftsänderungen werden nicht zurückgerollt.

Eine unvollständige Bereinigung, ein unbehandelter Bereinigungsfehler oder die Erschöpfung der Reserve setzt `VeroScriptVm::RequiresReset()` und `VeroScriptSession::RequiresReset()` auf `true`. Tritt eine Unterbrechung innerhalb eines bereits laufenden `finally` oder Destruktors auf, wird die unvollständige Bereinigung nicht erneut abgespielt und erfordert ein Zurücksetzen. Weitere Ausführungen und Operationen auf vorgehaltenem Zustand schlagen mit `diag.execution_state_reset_required` fehl. Rufen Sie `Session.Clear()` auf und laden Sie ein neues Programm. `Clear` gibt unvollendete Skriptbereinigung in diesem unbrauchbaren Zustand auf, während nativer Besitz freigegeben wird; das Host-Abbruch-Token wird nicht zurückgesetzt. Verwerfen Sie eigenständige VMs und vorgehaltenen Core-Zustand vor der Wiederverwendung. Die Frist ist kooperativ und kann einen blockierenden Host-Callback nicht gewaltsam unterbrechen. VM, Mixed, JIT und anwendbare AOT-Pfade teilen diesen Core-Vertrag. Wenn ein fehlgeschlagener Reload die Wiederherstellung unvollständig lässt oder externe Wurzeln `Clear()` verhindern, prüfen Sie `RequiresReset()` und `IsLoaded()` nach `Clear` und erstellen Sie die Session neu, wenn sie sich nicht zurücksetzen lässt. Setzen Sie die Ausführung in der unbrauchbaren Instanz nicht fort.

## Argumente für die Session-Backend-Auswahl

`VeroScriptSession::SetVmBackendPath` / `SetJitBackendPath`

Diese Session-Setter akzeptieren eine kompatible Datei bzw. ein Verzeichnis oder eine installierte Backend-ID, wenn die bereitgestellte Modulumgebung ihren Resolver anbietet. `auto` fordert Umgebungskandidaten an; für die VM kann dabei der vorgehaltene Produkt-Fallback verwendet werden. `none` oder ein leerer nativer String deaktiviert die Auswahl; `""` wird auf diese leere Anforderung abgebildet. Bei einer neuen Session erlaubt das Weglassen einer Backend-Einstellung die Umgebungsauswahl; es unterscheidet sich vom expliziten Löschen dieser Einstellung. Beim Neukonfigurieren einer bestehenden Session bewahrt das Weglassen der VM-Auswahl deren Ausführungsdomain. Eine fehlgeschlagene explizite Auswahl behält das vorherige Backend bei. Nehmen Sie die Einstellung auf dem ruhenden Erstellungs-Thread vor; VM-Änderungen müssen vor der Ausführung erfolgen, da die Domain nach `Clear`/Reload eingefroren bleibt. Die JIT-Auswahl bleibt von der Ausführungsrichtlinie VM/Mixed/JIT unabhängig.

Einheitliche automatische, explizite und deaktivierte Auswahlregeln sind unter [Auswahl des Service-Backends](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

`BytecodeVm::Configure(FEngineConfig&)` liefert `FallbackVmBackendFactory`; explizite `VmBackendFactory` / `VmBackendPath` haben Vorrang. Eine Session bewahrt den Produkt-Fallback, sodass `SetVmBackendPath("auto")` ihn vor der Ausführung wiederherstellen kann.

## Persistente Ausführung und Reload-Abschluss

Gewöhnliche Funktionen in einer persistenten Session können deren ausgewähltes Mixed-/JIT-Backend verwenden. Vorgehaltene Initialisierungsbereiche, Debugging und begrenzte Bereinigung behalten den VM-Pfad bei. Nicht unterstützte native Operationen fallen weiterhin vor dem Einstieg zurück; Instruktions-, Zeit-, Abbruch-, Berechtigungs- und Aufruftiefenregeln bleiben unverändert.

Unterstützte abgefangene Methodenrümpfe nutzen ebenfalls die Backend-Fähigkeitsaushandlung; verschachtelte Aufrufe über `Proceed` behalten Interzeption, Referenz-Rückschreiben und Ausführungssteuerungen bei. Interzeptor-Fehler ohne vom Host angegebene Position verwenden den Aufrufort; explizite Positionen und ursprüngliche Rumpffehler bleiben erhalten.

Das direkte Weiterreichen des ursprünglichen `Proceed`-Ergebnisses bewahrt dessen bestehende Wert-Rückgabe-Kopiergrenze, einschließlich Structs, nativer Werttypen und fester Arrays. Ein ersetztes oder entliehenes Ergebnis erhält weiterhin die reguläre Typvalidierung und Wertkopie. Methoden, die eine Referenz zurückgeben, behalten Referenzsemantik bei.

Stabile native Bindungen und Callbacks können Generationscode wiederverwenden. `IHostBindingCatalog::GetRevision()` veröffentlicht eine Laufzeit-Bindungsrevision; Null hält benutzerdefinierte Kataloge mit nativen Callbacks nicht berechtigt. `FHostBindingRegistry` aktualisiert sie automatisch. Verwenden Sie `InvalidateRuntimeBindings()`, wenn externe Änderungen Callback-Code oder Lebensdauerbesitz betreffen. Gewöhnliche veränderbare Daten, die von einem Callback gelesen werden, erfordern keine Revision. Verändern Sie einen Katalog nicht während der Ausführung. Session-Callback-Setter invalidieren vorgehaltenen Code; jeder Aufruf erhält seine aktuellen Callbacks und Dienste.

`RetainMigratableValue(value, root, error)` fügt einen vom Host gehaltenen Graphen explizit dem regulären globalen Migrationsgraphen hinzu. Kompatible Objekt-, Container-, Alias-, Zyklus- und Closure-Regeln werden geteilt. `root.Read()` liefert Null, solange eine Ersatz-Initialisierung aussteht, und arbeitet nach erfolgreichem Commit oder abgeschlossenem Rollback weiter. Kopierte Roh-Handles dürfen während des Stagings nicht verwendet werden und werden nicht automatisch umgezogen. Gewöhnliche Wurzeln blockieren weiterhin eine Ersetzung, Generationswurzeln laufen weiterhin ab, und `Load`/`Clear` erfordern die Freigabe migrierbarer Wurzeln. Quellcode-Reload erfordert `SetHotReloadEnabled(true)`; transaktionale Paket-/Anwendungs-Reloads nutzen diesen Migrationsdienst ebenfalls.

Für explizites Anwendungs-Reload rufen Sie `PrepareReloadApplication` auf dem ruhenden Besitzer-Thread auf. Es initialisiert den Kandidaten ohne Aufruf von `main` und meldet `Prepared`, sobald er bereit ist. Rufen Sie `CommitReload` auf, um ihn zu veröffentlichen, oder `RollbackReload`, um das vorherige Programm wiederherzustellen. Gewöhnliche Ausführung, Lesezugriffe auf vorgehaltene Werte und Konfigurationsänderungen sind bis zum Abschluss ausgesetzt.

Die Überladung mit `FReloadMigration` ordnet kanonische alte Namen neuen Namen für Typen, globale Variablen und Funktionen zu. Jede Zuordnung ist eins-zu-eins. Geben Sie Modulqualifizierung und Überladungssignaturen an, sofern vorhanden. `HostKeys` indiziert vorgehaltene Host-Schlüssel in derselben Transaktion neu. Verwenden Sie getrennte Handles desselben registrierten Typs und Schlüsselprotokolls und halten Sie deren Hashes während der Validierung stabil.

<a id="selective-root-retirement"></a>

Um bestimmte Wurzeln beim Veröffentlichen eines Ersatzes auszumustern, rufen Sie `PrepareReloadApplication(app, migration, retire)` mit einem `std::vector<FValueRoot>` lebender Wurzeln auf, die über `RetainMigratableValue` auf dieser Session vorgehalten werden. Bis zum Abschluss sind Lesezugriffe ausgesetzt. `CommitReload` invalidiert die ausgewählten Wurzeln einschließlich Kopien desselben Handles. Nach einem erfolgreichen `RollbackReload` können die Wurzeln wieder mit ihren vorherigen Werten gelesen werden. Die Überladungen mit einem und zwei Argumenten migrieren alle berechtigten Wurzeln, ohne welche zur Ausmusterung auszuwählen. Hält eine separate Wurzel denselben Wert, folgt jene Wurzel weiterhin den regulären Migrationsregeln.

Lesen Sie `GetReloadStatus()` auf dem Besitzer-Thread. `OperationId` ist unabhängig von `PreviousGeneration`, `CandidateGeneration`, `CurrentGeneration` und `CommittedGeneration`. Rollback stellt die aktive Generation wieder her. Spätere Kandidaten erhalten frische Generationsnummern. `Rejected` lässt das aktuelle Programm unberührt; `Pending` bedeutet bereitgestellt; `RolledBack` bedeutet, die Wiederherstellung ist abgeschlossen; `Applied` bedeutet, die Initialisierung wurde committet; `AppliedWithErrors` bedeutet, dass spätere Geschäftsausführung oder die Bereinigung auszumusternder Werte fehlgeschlagen ist. `ResetRequired` stimmt mit `RequiresReset()` überein und verbietet weitere Ausführung; erstellen Sie die Session neu, wenn Rollback oder Bereinigung nicht abgeschlossen werden können. Der Snapshot beschreibt die zuletzt akzeptierte Reload-Anforderung. Ein Skript-Rollback macht native Host-Nebeneffekte nicht rückgängig.

Core-, C++-Einbettungs- und Application-Quellcode unterstützen C++17- und C++20-UTF-8-Pfade über `PathUtil::FromUtf8` / `ToUtf8`. Lassen Sie normale `char8_t`-Unterstützung aktiviert. Bauen Sie native Backends und Module gegen die passende Core-Implementierung neu, auch wenn Produktversionsstrings übereinstimmen.

### Vorbereitetes Reload validieren

<a id="prepared-reload-validation"></a>

Verwenden Sie diesen Ablauf mit einem Session-SDK, dessen `VeroScriptSession.h` `ValidatePreparedReload` deklariert. Nachdem `PrepareReloadApplication` erfolgreich war, können Sie auf dem ruhenden Besitzer-Thread einen Validator an `ValidatePreparedReload` übergeben. Lesen Sie Kandidaten-Metadaten und dessen Generation mit `FPreparedReloadView::GetModule()` und `GetGeneration()`. Verwenden Sie `VisitGlobal` für einen globalen Wert. Verwenden Sie einen qualifizierten Namen, wenn ein unqualifizierter Name mehrdeutig ist. `VisitClassDefaults` wertet die Feldinitialisierer und Standardblöcke einschließlich derer von Basisklassen auf einem temporären, losgelösten Prototyp unter den Ausführungsbeschränkungen des vorbereiteten Reloads aus.

Die Ansicht und die Modulreferenz sind während des Validators gültig. Werte und Prototypreferenzen sind während ihrer Besucher gültig. Kopieren Sie alle benötigten einfachen Daten vor der Rückkehr. Behandeln Sie entliehene Skriptwerte schreibgeschützt und belassen Sie sie bei der Session. Ein Wertbesucher darf andere globale Variablen lesen. Rufen Sie `VisitClassDefaults` erst auf, nachdem jeder aktive Besucher zurückgekehrt ist.

Ein erfolgreicher Validator belässt den Kandidaten im Zustand `Prepared` für ein explizites `CommitReload` oder `RollbackReload`. Eine Rückgabe von `false`, eine Ausnahme oder eine fehlgeschlagene Prototypauswertung lehnt den Kandidaten ab und rollt ihn zurück. Prüfen Sie die Diagnosen und `GetReloadStatus()`. Rollback stellt die aktive Generation wieder her und aktiviert Lesezugriffe auf deren überlebende Generationswurzeln erneut. Commit mustert alte Generationswurzeln aus und schließt migrierbare Wurzeln ab. Erstellen Sie die Session neu, wenn `RequiresReset()` wahr ist.

## Host-gesteuerte Coroutinen

<a id="host-driven-coroutines"></a>

Wählen Sie ein VM-Backend, das `VmCoroutineCapability` bereitstellt, bevor Sie Coroutinen aktivieren. Rufen Sie auf dem Besitzer-Thread der Session vor dem Laden des Programms `SetCoroutinesEnabled(true)` auf. `StartCoroutine(name, arguments, handle)` startet eine freie Funktion und akzeptiert Argumentwerte ohne entliehenen Ausführungsspeicher. Verwenden Sie `ResumeCoroutine(handle)` und `GetCoroutineState(handle)` auf demselben Thread. Verwenden Sie `CancelCoroutine(handle)` oder `CancelCoroutines()` zum Abbrechen. Schließen Sie aktive Coroutinen ab, bevor Sie ein anderes Programm laden oder neu laden.

Lesen Sie `FCoroutineResult.State` und `Execution`. `Yielded` pausiert bei `yield`. `Value.Read()` liefert Null für ein leeres `yield` und einen Wertzeiger für `yield false`. `Waiting` zeigt ein noch nicht abgeschlossenes `await` an. Ein Fortsetzen, solange der Task noch aussteht, liefert `Waiting`. `Completed`, `Cancelled` und `Failed` beenden den Aufruf.

Der Start erfasst die Ausführungslimits und das Abbruch-Token. Instruktionen akkumulieren sich über Fortsetzungen hinweg, und die Frist läuft während der Unterbrechung weiter. Eine Unterbrechung nutzt die [begrenzte Bereinigung](#bounded-interruption-cleanup). Wenn `RequiresReset()` wahr zurückgibt, folgen Sie dem Rücksetzverfahren, bevor Sie die Session wiederverwenden.

## Host-Klassenvererbung und Objektprototypen

`FHostBindingRegistry::SetTypeBase(derived, base, errorId)` erfasst Vererbung zwischen zwei registrierten Host-Klassen desselben Providers. Zyklen werden abgelehnt. Um einer Skriptklasse zu erlauben, von einer Host-Klasse zu erben, aktivieren Sie separat `SetTypeInheritable` für diesen Host-Typ. Richten Sie die Registry ein, bevor Sie Skripte kompilieren, die diese Typen verwenden.

`CreateObjectPrototype` initialisiert losgelösten Feldspeicher und überspringt die Host-Subclass-Factory. Verwenden Sie `ApplyClassDefaults` auf dem Prototyp, wenn Klassen-Standardblöcke benötigt werden. Während `CreateObjectStorage` kann die Subclass-Factory über ihren Callback-Kontext `ConstructionReceiver->FillFromPrototype` aufrufen. Verwenden Sie ein kompatibles Feldlayout-Präfix aus derselben Session und Programmgeneration. Die Empfängeransicht ist nur während des Callbacks gültig.

## Containerfelder beobachten und Host-Schlüssel ersetzen

`ObserveContainerField(object, field, error)` meldet Mutationen über Aliase des gemeinsam genutzten Containers als Mutationen dieses Felds, solange dessen Besitzer lebt. Rufen Sie es auf dem ruhenden Besitzer-Thread der Session auf. Ein gemeinsam genutzter Container kann jeweils nur einen beobachteten Feldbesitzer haben. Feste Arrays behalten Wertsemantik bei.

`RemapHostKeyIdentity(current, replacement, error)` indiziert einen gespeicherten Host-Schlüssel in persistenten Containern neu. Dies erfordert eine ruhende geladene Session ohne aktive Coroutinen oder ausstehenden Rollback. Bewahren Sie beide Schlüsselnutzdaten während der Validierung auf. Gewöhnliche Referenzen auf das alte Objekt bleiben unberührt. Verwenden Sie einen Ersatz desselben registrierten Typs und Schlüsselprotokolls. Eine Schlüsselkollision lehnt die Änderung vor der Veröffentlichung ab.

## Bytecode-Cache-Schlüssel (`CPP-01`) und Optionen für inkrementelle Kompilierung

- **Datei-Bytecode-Cache (`vs-env-vsbc-v2`)**: Der Datei-Cache-Schlüssel des C++ SDK (`vs-env-vsbc-v2`) umfasst die vollständige effektive Compile-Richtlinie (Defines, vordefinierte Makros, Import-/Stdlib-Wurzeln, Richtlinien für zirkuläre Importe und Projektzugriff sowie aktive Compile-Erweiterungen), und sein `vs-env-proof-v1`-Sidecar zeichnet `ver=3` (`CompileInputProofVersion = 3`; ältere `ver=2`-Einträge werden automatisch ungültig und neu kompiliert) auf. Erzeugt die Kompilierung Warnungen, fällt die Engine auf die Kompilierung aus dem Quellcode zurück, sodass Warnungen über zwischengespeicherte Läufe hinweg niemals stillschweigend verloren gehen (`CPP-01`).
- **Inkrementelle Wiederverwendung und parallele Kompilierung (`FCompileReuseSession` / `FCompileOptions`)**: `FCompileOptions` hängt `MaxParallelCompileThreads`, `IncrementalCacheDirectory` und `IncrementalCacheMaxBytes` (Standard 64 MiB) strikt am Ende mit Standardwerten an und bewahrt so Aggregate-Initialisierung sowie die C-Interop-ABI `0x102`. Jede `VSIC v3`-Cache-Abweichung, jeder ältere `VSIC v1`/`v2`-Shard, jede Beschädigung, jeder Prozessor mit `Cacheable = false`, jede Warnung oder jedes nicht beschreibbare Verzeichnis fällt stillschweigend auf In-Memory-Kompilierung zurück.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/embedding.md) · [de-DE](embedding.md) · [es-ES](../es-ES/embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](../it-IT/embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](../pt-BR/embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
