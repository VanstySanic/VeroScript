# Austauschbare VM-Backends

<a id="vm-provider-assembly"></a>

Der Kern besitzt Programme, Werte, logische Frames, Sprachoperationen, Ausführungssteuerung und Dispatch. Der vollständige Bytecode-Interpreter gehört zu `VeroScriptBytecodeVm` unter `Modules/Execution/VeroScriptBytecodeVm`. Seine Backend-ID lautet `vs-bytecode`, sein Paketname `vs-bytecode-vm`. Der reine Kern wählt weder eine VM noch ein JIT implizit aus. Die Runtime bindet explizit die offizielle dynamische Bibliothek unter `Vm/` ein; statische Produkte für Interop, Web und Mobilgeräte injizieren ihre VM explizit.

## Statische Zusammenstellung

```cmake
find_package(VeroScript 0.8.1 CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptBytecodeVm.h"
#include "VeroScriptVm.h"

auto factory = VeroScript::BytecodeVm::CreateFactory(VeroScript::GetVmHostServices());
VeroScript::VeroScriptVm vm(output);
std::string error;
if (!vm.SetVmBackendFactory(factory, error))
{
	throw std::runtime_error(error);
}
```

## Dynamische Zusammenstellung

```cpp
if (!vm.SetVmBackendPath("./Vm", error))
{
	throw std::runtime_error(error);
}
```

```text
veroscript --vm-backend vs-bytecode app.vs
veroscript --vm-backend ./custom-vm app.vs
veroscript --vm-backend ./Vm/VeroScriptVmBytecode.dll app.vs
```

Die Auswahl gehört zu einer Ausführungsdomäne und friert ein, sobald die Skriptausführung beginnt. `Session.Clear()` taut sie nicht wieder auf. Jeder aktive Kontext besitzt eine eigene Instanz; synchroner Wiedereintritt nutzt dieselbe aktive Instanz. Das offizielle Backend kann eine vollständig inaktive Instanz in derselben Domäne und demselben Thread wiederverwenden. Eine fehlgeschlagene Konfiguration bewahrt die vorherige Auswahl; ein Fehler vor dem Eintritt bleibt korrigierbar.

Skript-Kompilierungsprozessoren erfordern ebenfalls eine explizite Ausführungsauswahl: `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` oder `.VmBackendPath`. Parsen, gewöhnliche Kompilierung und Analyse ohne Ausführung von Prozessoren benötigen keine VM. Worker und isolierte Abbau-Kontexte erben die Auswahl und bestehende Steuerungsregeln.

## Eigenständiger Build und SDK

Der Ausführungsvertrag besteht ausschließlich aus Headern und linkt kein Core-Binärartefakt. Backends rufen Sprachoperationen über Dienste auf, die ihr tatsächlicher Core-Eigentümer bereitstellt. Hosts linken Core plus eine statische VM oder linken Core und laden eine dynamische VM. Ein kombiniertes SDK kann beides enthalten; bloßes Linken führt keine Registrierung durch.

```text
cmake --install <build> --component VeroScriptExecutionContract --prefix <sdk>
cmake --install <build> --component VeroScriptBytecodeVmSdk --prefix <sdk>
cmake -S Modules/Execution/VeroScriptBytecodeVm -B <vm-build> -DCMAKE_PREFIX_PATH=<sdk>
```

## Ausführungs- und Veröffentlichungsbeschränkungen

`EExecutionBackend::Vm`/`Mixed`/`Jit` bleibt eine separate Richtlinie. Standardmäßig wird kein JIT ausgewählt. Eine fehlende VM oder Fähigkeit meldet einen Fehler, ohne Argumente doppelt vorzubereiten oder einen Fallback zu verbergen. Grenzwerte, Abbruch, Berechtigungen und gemeinsame begrenzte Bereinigung behalten Core-Semantik. Unvollständige Bereinigung oder ein ungültiger Backend-Zustand erfordern ein Zurücksetzen der Session. Die Produktversion ist `0.8.1`; Binärdateien müssen außerdem zu Fingerabdrücken öffentlicher Header, Compiler, STL, CRT, Plattform und Layouts passen. Windows verwendet passende `/MD`-Einstellungen; iOS/Web nutzen statische Zusammenstellung. Desktop-Tests ersetzen nicht die Validierung mit mobiler Toolchain und auf Zielgeräten.

Die eigenständige Distribution bietet ein portables ZIP-/tar-Archiv sowie ein installierbares `.vspkg` mit seinem Manifest im Archiv-Stammverzeichnis. Installieren Sie Letzteres mit `veroscript install ./vs-bytecode-vm-0.8.1-<target>.vspkg --path=<project>`. Die Installation verzeichnet den Dienst `vm` und die ID `vs-bytecode`; sie verändert keine bestehende Ausführungsdomäne. Ein portabel entpacktes Archiv kann direkt per Datei oder Verzeichnis ausgewählt werden.

## Kompilierung ohne VM

```cmake
find_package(VeroScript 0.8.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript)
```

```cpp
#include "VeroScriptCompile.h"

auto compiled = VeroScript::VeroScriptCompile::CompileSource(
	"int answer(){return 42;}", "answer.vs");
// compiled.bSuccess / compiled.Error / compiled.Module
```

GUI- und andere C++-SDK-Hosts übergeben ihre gewählte VM über `FEngineConfig`; Markup-Skripte verwenden `Gui::FMarkupScriptOptions::Engine`. Adapter bewahren diese Auswahl; das reine C++-SDK wählt kein Backend implizit aus. Eigenständige Repository-Modultests können explizit `-DVEROSCRIPT_TEST_VM_LIBRARY=<matching dynamic backend file>` übergeben.
