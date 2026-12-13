# Consumare ambienti installati da C++

Collegare l'SDK corrispondente e usare radici assolute. `Load` restituisce uno snapshot installato immutabile con lease; `BuildCoreEnvironment` prepara moduli, servizi e resolver di esecuzione. Fornire lo stesso ambiente alla compilazione e all'esecuzione. La sola installazione non importa dichiarazioni né avvia l'esecuzione. Quando un Engine/Session usa l'ambiente, le scelte di backend omesse seguono i suoi valori predefiniti e i candidati automatici; le scelte esplicite hanno la priorità.

Salvare i file seguenti come CMakeLists.txt e main.cpp nella stessa directory. Impostare CMAKE_PREFIX_PATH sull'SDK Core installato corrispondente durante la configurazione, quindi compilare il target package-manager-embed.

Prima di configurare su Linux, verificare i [prerequisiti di PackageManager](../../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md#linux-package-manager-prerequisites).

```cmake
cmake_minimum_required(VERSION 3.25)
project(PackageManagerEmbed LANGUAGES CXX)
find_package(VeroScript 0.7.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptPackageManager 0.7.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.7.1 EXACT CONFIG REQUIRED)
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

L'esempio accetta percorsi assoluti per la radice del progetto e lo script di ingresso, più una directory assoluta opzionale della libreria standard come terzo argomento. Per importazioni come core.vs o compiler.vs, passare la directory assets/stdlib dell'SDK Core corrispondente; aggiungerla a FCoreEnvironmentOptions.StdlibSearchPaths prima di BuildCoreEnvironment in modo che l'ambiente la autorizzi. L'installazione di un'estensione non distribuisce automaticamente la libreria standard.

Combine(base, overlay) è esplicita e non scarica, riscrive lock né esegue processori. Unire i binding/processori nativi esistenti tramite BaseBindings/BaseProcessors prima della pubblicazione; PrepareBindings fornisce i tipi generici nativi concreti richiesti. Non aggiungere in seguito un registro privato di Session diverso. Ripulire o sostituire una Session prima di applicare un ambiente diverso.

`entries.native` dichiara `id/path/linkage/roles`; l'analisi richiede anche `catalog` e `componentVersion`. `AnalysisOnly` non esegue le factory di target. I moduli statici necessitano della query `StaticExtensions` dell'host e di una `ContentIdentity` coerente. Oggetti, callback e provider conservano i propri proprietari. Le implementazioni dei servizi nativi/GUI restano integrazioni host fidate.

LoadDeployment legge una chiusura offline validata senza SDK/cache/rete. La compilazione da sorgente con entries.compiler necessita del proprio ambiente di compilazione; RuntimeOnly non registra quei processori, ma il bytecode portatile generato può essere eseguito. Il ricaricamento dell'host costruisce un nuovo snapshot e commuta un consumer inattivo; non muta le sessioni in esecuzione.

[Esempio SDK](../../../Examples/Embed/main.cpp) · [C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md)

## Installare da un elenco tramite C++

All'interno di una funzione host esistente, impostare `FRequest.RequirementFiles` e chiamare `Execute`. I percorsi usano `Environment.WorkingDirectory`, non la radice del progetto selezionata; i file annidati e le distribuzioni locali usano il file contenitore. Usare questo campo solo con Install. Il frammento seguente presuppone lo stesso esempio locale valido e requirements.txt della guida agli elenchi di dipendenze. Sostituire entrambi i percorsi assoluti dello spazio di lavoro.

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

## Policy VM e compilatore installato

Questo esempio collega e seleziona esplicitamente l'SDK statico `VeroScriptBytecodeVm`. Per usare invece un interprete installato, chiamare `FInstalledEnvironment::LoadVmBackend(id, factory, error)` e, in caso di successo, passare quella factory all'host di esecuzione. L'installazione di un backend non lo seleziona per una VM Core grezza. Mantenere vivi i proprietari della factory e dell'ambiente durante l'esecuzione.

`FCoreEnvironmentOptions.ScriptCompileExtensions` fornisce la policy fidata per le estensioni di compilazione installate. Le loro radici provengono da `entries.compiler`; le radici fornite dal chiamante non sostituiscono quelle voci. Core combina questa policy con ciascuna richiesta di compilazione, preservando i budget finiti più restrittivi e intersecando le radici sorgente consentite. Fornire una factory VM o un percorso per gli script di compilazione, mai entrambi. Gli hook di installazione usano un dominio governato separato. Gli host SDK desktop selezionano un backend con `FClientOptions.VmBackendFactory` o `VmBackendPath`. I comandi pacchetto desktop usano per impostazione predefinita il backend in `Vm/` accanto all'eseguibile. Sostituirlo con `--vm-backend=<file-or-directory>`. I percorsi relativi partono dalla directory di avvio. Gli host Mobile e Web compilati con una VM statica possono continuare a usare tale impostazione predefinita. Usare `auto` o `vs-bytecode` per il backend fornito. Usare `none` per disabilitare la VM degli hook. Se la transazione richiede un hook, selezionare un backend disponibile e riprovare. Usare `./none` per un percorso con quel nome.

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione del backend di servizio](../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/it-IT/index.md) · [en-US](../en-US/embedding.md) · [de-DE](../de-DE/embedding.md) · [es-ES](../es-ES/embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](../pt-BR/embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)