# Installierte Umgebungen aus C++ nutzen

Linken Sie das passende SDK und verwenden Sie absolute Stammpfade. `Load` liefert einen unveränderlichen installierten Snapshot mit Leases; `BuildCoreEnvironment` bereitet Module, Dienste und Ausführungs-Resolver vor. Übergeben Sie dieselbe Umgebung an Kompilierung und Ausführung. Die Installation allein importiert keine Deklarationen und startet keine Ausführung. Wenn eine Engine oder Session die Umgebung nutzt, folgen ausgelassene Backend-Wahlen deren Standardwerten und automatischen Kandidaten; explizite Angaben haben Vorrang.

Speichern Sie die folgenden Dateien als `CMakeLists.txt` und `main.cpp` im selben Verzeichnis. Setzen Sie beim Konfigurieren `CMAKE_PREFIX_PATH` auf das passende installierte Core-SDK und erstellen Sie anschließend das Target `package-manager-embed`.

Prüfen Sie vor dem Konfigurieren unter Linux die [Voraussetzungen für PackageManager](../../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md#linux-package-manager-prerequisites).

```cmake
cmake_minimum_required(VERSION 3.25)
project(PackageManagerEmbed LANGUAGES CXX)
find_package(VeroScript 0.8.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptPackageManager 0.8.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
add_executable(package-manager-embed main.cpp)
target_link_libraries(package-manager-embed PRIVATE
	VeroScript::VeroScriptPackageManager VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptPackageManager.h"
#include "VeroScriptCompile.h"
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include <iostream>
int main(int argc, char** argv)
{
	if (argc < 3 || argc > 4)
	{
		std::cerr << "Use absolute project root, entry script and optional stdlib directory paths\n";
		return 2;
	}
	using namespace VeroScript::Packages;
	FPackageManager Manager;
	FEnvironmentInput Input;
	Input.Root = argv[1];
	FDiagnostic Error;
	std::shared_ptr<const FInstalledEnvironment> Installed;
	if (!Manager.Load(Input, Installed, Error))
	{
		std::cerr << Error.Code << ": " << Error.Message;
		return 1;
	}
	FCoreEnvironmentOptions Options;
	Options.EntryRoot = argv[1];
	if (argc == 4)
	{
		Options.StdlibSearchPaths = {argv[3]};
	}
	std::shared_ptr<const VeroScript::FModuleEnvironment> Environment;
	if (!Installed->BuildCoreEnvironment(Options, Environment, Error))
	{
		std::cerr << Error.Code << ": " << Error.Message;
		return 1;
	}
	VeroScript::FCompileOptions Compile;
	Compile.ScriptCompileExtensions.VmBackendFactory = VeroScript::BytecodeVm::CreateFactory(VeroScript::GetVmHostServices());
	Compile.ModuleEnvironment = Environment;
	auto Code = VeroScript::VeroScriptCompile::CompileFile(argv[2], Compile);
	if (!Code.bSuccess)
	{
		std::cerr << Code.Error.Message;
		return 1;
	}
	VeroScript::VeroScriptVm Vm(std::cout);
	VeroScript::BytecodeVm::Configure(Vm);
	std::string Failure;
	if (!Vm.SetModuleEnvironment(Environment, Failure))
	{
		std::cerr << Failure;
		return 1;
	}
	if (!Vm.Execute(*Code.Module, VeroScript::ERunMode::Script))
	{
		std::cerr << Vm.GetError().Message;
		return 1;
	}
	return Vm.GetProcessExitCode();
}
```

Das Beispiel akzeptiert absolute Pfade für Projektstamm und Einstiegsskript sowie als drittes Argument ein optionales absolutes Standardbibliotheksverzeichnis. Für Importe wie `core.vs` oder `compiler.vs` übergeben Sie das passende Verzeichnis `assets/stdlib` des Core-SDKs; fügen Sie es vor `BuildCoreEnvironment` zu `FCoreEnvironmentOptions.StdlibSearchPaths` hinzu, damit die Umgebung es autorisiert. Das Installieren einer Erweiterung stellt die Standardbibliothek nicht automatisch bereit.

`Combine(base, overlay)` erfolgt explizit und lädt nichts herunter, schreibt keine Lock-Dateien um und führt keine Prozessoren aus. Führen Sie bestehende native Bindings und Prozessoren vor der Veröffentlichung über `BaseBindings`/`BaseProcessors` zusammen; `PrepareBindings` liefert erforderliche konkrete native generische Typen. Fügen Sie danach keine abweichende private Session-Registry hinzu. Leeren oder ersetzen Sie eine Session, bevor Sie eine andere Umgebung anwenden.

`entries.native` deklariert `id`/`path`/`linkage`/`roles`; die Analyse erfordert außerdem `catalog` und `componentVersion`. `AnalysisOnly` führt keine Ziel-Factories aus. Statische Module benötigen die Abfrage `StaticExtensions` des Hosts und eine konsistente `ContentIdentity`. Objekte, Callbacks und Provider behalten ihre Eigentümer. Native und GUI-Dienstimplementierungen bleiben vertrauenswürdige Host-Integrationen.

`LoadDeployment` liest eine validierte Offline-Closure ohne SDK, Cache oder Netzwerk. Die Quellkompilierung mit `entries.compiler` benötigt ihre Compile-Umgebung; `RuntimeOnly` registriert diese Prozessoren nicht, aber generierter portabler Bytecode kann ausgeführt werden. Ein Host-Reload erstellt einen neuen Snapshot und schaltet einen ruhenden Konsumenten um; laufende Sessions werden nicht verändert.

[SDK-Beispiel](../../../Examples/Embed/main.cpp) · [C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md)

## Aus einer Liste über C++ installieren

Setzen Sie innerhalb einer bestehenden Host-Funktion `FRequest.RequirementFiles` und rufen Sie `Execute` auf. Pfade verwenden `Environment.WorkingDirectory`, nicht den ausgewählten Projektstamm; verschachtelte Dateien und lokale Distributionen beziehen sich auf ihre enthaltende Datei. Verwenden Sie dieses Feld nur mit `Install`. Das folgende Fragment setzt dasselbe gültige lokale Beispiel und dieselbe `requirements.txt` wie der Leitfaden für Abhängigkeitslisten voraus. Ersetzen Sie beide absoluten Workspace-Pfade.

```cpp
using namespace VeroScript::Packages;
FRequest Request;
Request.Operation = EOperation::Install;
Request.Environment.WorkingDirectory = "/absolute/workspace";
Request.Environment.Root = "/absolute/workspace/app";
Request.Options.Offline = true;
Request.RequirementFiles = {"requirements.txt"};
FResult Result;
FDiagnostic Error;
if (!FPackageManager{}.Execute(Request, Result, Error))
{
	std::cerr << Error.Code << ": " << Error.Message << " " << Error.Field;
}
```

## VM- und Richtlinie für installierte Compiler

Dieses Beispiel linkt und wählt explizit das statische SDK `VeroScriptBytecodeVm`. Um stattdessen einen installierten Interpreter zu verwenden, rufen Sie `FInstalledEnvironment::LoadVmBackend(id, factory, error)` auf und übergeben diese Factory nach Erfolg an den Ausführungs-Host. Das Installieren eines Backends wählt es nicht automatisch für eine reine Core-VM aus. Halten Sie Factory- und Umgebungseigentümer während der Ausführung am Leben.

`FCoreEnvironmentOptions.ScriptCompileExtensions` liefert die vertrauenswürdige Richtlinie für installierte Compile-Erweiterungen. Deren Wurzeln stammen aus `entries.compiler`; vom Aufrufer angegebene Wurzeln ersetzen diese Einträge nicht. Der Core kombiniert diese Richtlinie mit jeder Kompilierungsanfrage, behält die strengeren endlichen Budgets bei und bildet die Schnittmenge der zulässigen Quellwurzeln. Übergeben Sie eine VM-Factory oder einen Pfad für Compile-Skripte, niemals beides. Installations-Hooks nutzen eine separate geregelte Domäne. Desktop-SDK-Hosts wählen ein Backend über `FClientOptions.VmBackendFactory` oder `VmBackendPath`. Desktop-Paketbefehle verwenden standardmäßig das Backend in `Vm/` neben der ausführbaren Datei. Überschreiben Sie dies mit `--vm-backend=<file-or-directory>`. Relative Pfade beginnen im Startverzeichnis. Mobile- und Web-Hosts mit statischer VM können diesen Standard weiterhin verwenden. Verwenden Sie `auto` oder `vs-bytecode` für das mitgelieferte Backend. Verwenden Sie `none`, um die Hook-VM zu deaktivieren. Erfordert die Transaktion einen Hook, wählen Sie ein verfügbares Backend und versuchen Sie es erneut. Verwenden Sie `./none` für einen Pfad mit diesem Namen.

Vereinheitlichte Regeln für automatische, explizite und deaktivierte Auswahl sind unter [Auswahl von Service-Backends](../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/de-DE/index.md) · [en-US](../en-US/embedding.md) · [de-DE](embedding.md) · [es-ES](../es-ES/embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](../it-IT/embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](../pt-BR/embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
