# Consumir ambientes instalados em C++

Vincule o SDK correspondente e use raízes absolutas. `Load` retorna um instantâneo instalado imutável com concessões; `BuildCoreEnvironment` prepara módulos, serviços e resolvedores de execução. Forneça o mesmo ambiente à compilação e à execução. A instalação por si só não importa declarações nem inicia a execução. Quando um Engine/Session usa o ambiente, escolhas de backend omitidas seguem seus padrões e candidatos automáticos; escolhas explícitas têm prioridade.

Salve os arquivos a seguir como `CMakeLists.txt` e `main.cpp` no mesmo diretório. Defina `CMAKE_PREFIX_PATH` para o Core SDK instalado correspondente ao configurar e, em seguida, compile o alvo `package-manager-embed`.

Antes de configurar no Linux, verifique os [pré-requisitos do PackageManager](../../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md#linux-package-manager-prerequisites).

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

O exemplo aceita caminhos absolutos de raiz do projeto e de script de entrada, além de um diretório absoluto opcional da biblioteca padrão como terceiro argumento. Para importações como `core.vs` ou `compiler.vs`, passe o diretório `assets/stdlib` do Core SDK correspondente; adicione-o a `FCoreEnvironmentOptions.StdlibSearchPaths` antes de `BuildCoreEnvironment` para que o ambiente o autorize. Instalar uma extensão não implanta a biblioteca padrão automaticamente.

`Combine(base, overlay)` é explícito e não faz download, não reescreve travas nem executa processadores. Mescle vínculos/processadores nativos existentes por meio de `BaseBindings`/`BaseProcessors` antes de publicar; `PrepareBindings` fornece os tipos genéricos nativos concretos necessários. Não adicione um registro privado de Session diferente depois. Limpe ou substitua uma Session antes de aplicar um ambiente diferente.

`entries.native` declara `id/path/linkage/roles`; a análise também exige `catalog` e `componentVersion`. `AnalysisOnly` não executa fábricas de destino. Módulos estáticos precisam da consulta `StaticExtensions` do host e de um `ContentIdentity` consistente. Objetos, callbacks e provedores retêm seus proprietários. Implementações nativas/GUI de serviço continuam sendo integrações confiáveis do host.

`LoadDeployment` lê um fechamento offline validado sem SDK/cache/rede. A compilação de código-fonte com `entries.compiler` precisa de seu ambiente de compilação; `RuntimeOnly` não registra esses processadores, mas bytecode portável gerado pode ser executado. O recarregamento pelo host cria um novo instantâneo e alterna um consumidor ocioso; ele não modifica sessões em execução.

[Exemplo de SDK](../../../Examples/Embed/main.cpp) · [C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md)

## Instalar a partir de uma lista em C++

Dentro de uma função existente do host, defina `FRequest.RequirementFiles` e chame `Execute`. Caminhos usam `Environment.WorkingDirectory`, não a raiz do projeto selecionada; arquivos aninhados e distribuições locais usam seu arquivo contêiner. Use este campo apenas com `Install`. O fragmento abaixo pressupõe o mesmo exemplo local válido e `requirements.txt` do guia de lista de dependências. Substitua ambos os caminhos absolutos do espaço de trabalho.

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

## Política de VM e compilador instalado

Este exemplo vincula e seleciona explicitamente o SDK estático `VeroScriptBytecodeVm`. Para usar um interpretador instalado em vez disso, chame `FInstalledEnvironment::LoadVmBackend(id, factory, error)` e, após o sucesso, passe essa fábrica ao host de execução. Instalar um backend não o seleciona para uma VM Core bruta. Mantenha os proprietários da fábrica e do ambiente vivos durante a execução.

`FCoreEnvironmentOptions.ScriptCompileExtensions` fornece a política confiável para extensões de compilação instaladas. Suas raízes vêm de `entries.compiler`; raízes fornecidas pelo chamador não substituem essas entradas. O Core combina essa política com cada solicitação de compilação, preservando os orçamentos finitos mais rígidos e fazendo a interseção das raízes de código-fonte permitidas. Forneça uma fábrica ou caminho de VM para scripts de compilação, e nunca ambos. Ganchos de instalação usam um domínio governado separado. Hosts SDK desktop selecionam um backend com `FClientOptions.VmBackendFactory` ou `VmBackendPath`. Comandos de pacote desktop usam por padrão o backend em `Vm/` ao lado do executável. Substitua-o com `--vm-backend=<file-or-directory>`. Caminhos relativos começam no diretório de inicialização. Hosts móveis e Web compilados com VM estática podem continuar usando esse padrão. Use `auto` ou `vs-bytecode` para o backend fornecido. Use `none` para desativar a VM de gancho. Se a transação exigir um gancho, selecione um backend disponível e tente novamente. Use `./none` para um caminho com esse nome.

Regras unificadas de seleção automática, explícita e desativada estão documentadas em [Seleção de backend de serviço](../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md) · [en-US](../en-US/embedding.md) · [de-DE](../de-DE/embedding.md) · [es-ES](../es-ES/embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](../it-IT/embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
