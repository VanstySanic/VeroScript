# Consumir entornos instalados desde C++

Enlace el SDK coincidente y use raíces absolutas. `Load` devuelve una instantánea instalada inmutable con concesiones; `BuildCoreEnvironment` prepara módulos, servicios y resolvedores de ejecución. Proporcione el mismo entorno a la compilación y a la ejecución. La instalación por sí sola no importa declaraciones ni inicia la ejecución. Cuando un Engine/Session utiliza el entorno, las selecciones de backend omitidas siguen sus valores predeterminados y candidatos automáticos; las selecciones explícitas tienen prioridad.

Guarde los archivos siguientes como `CMakeLists.txt` y `main.cpp` en el mismo directorio. Establezca `CMAKE_PREFIX_PATH` en el SDK de Core instalado coincidente al configurar y luego compile el objetivo `package-manager-embed`.

Antes de configurar en Linux, revise los [requisitos previos de PackageManager](../../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md#linux-package-manager-prerequisites).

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

El ejemplo acepta rutas absolutas de la raíz del proyecto y del script de entrada, además de un directorio absoluto opcional de biblioteca estándar como tercer argumento. Para importaciones como `core.vs` o `compiler.vs`, pase el directorio `assets/stdlib` del SDK de Core coincidente; añádalo a `FCoreEnvironmentOptions.StdlibSearchPaths` antes de `BuildCoreEnvironment` para que el entorno lo autorice. Instalar una extensión no despliega la biblioteca estándar automáticamente.

`Combine(base, overlay)` es explícito y no descarga, reescribe archivos de bloqueo ni ejecuta procesadores. Fusione enlaces y procesadores nativos existentes mediante `BaseBindings`/`BaseProcessors` antes de publicar; `PrepareBindings` suministra los tipos genéricos nativos concretos requeridos. No añada después un registro de sesión privado diferente. Borre o reemplace una sesión antes de aplicar un entorno diferente.

`entries.native` declara `id/path/linkage/roles`; el análisis también requiere `catalog` y `componentVersion`. `AnalysisOnly` no ejecuta fábricas de destino. Los módulos estáticos necesitan la consulta `StaticExtensions` del host y un `ContentIdentity` coherente. Los objetos, callbacks y proveedores retienen a sus propietarios. Las implementaciones de servicios nativos y de GUI siguen siendo integraciones de host de confianza.

`LoadDeployment` lee un cierre sin conexión validado sin SDK, caché ni red. La compilación desde código fuente con `entries.compiler` necesita su entorno de compilación; `RuntimeOnly` no registra esos procesadores, pero el bytecode portable generado puede ejecutarse. La recarga del host construye una nueva instantánea y conmuta un consumidor inactivo; no muta sesiones en ejecución.

[Ejemplo de SDK](../../../Examples/Embed/main.cpp) · [C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md)

## Instalar desde una lista mediante C++

Dentro de una función host existente, establezca `FRequest.RequirementFiles` y llame a `Execute`. Las rutas utilizan `Environment.WorkingDirectory`, no la raíz del proyecto seleccionada; los archivos anidados y las distribuciones locales usan su archivo contenedor. Use este campo solo con `Install`. El fragmento siguiente asume el mismo ejemplo local válido y `requirements.txt` de la guía de listas de dependencias. Reemplace ambas rutas absolutas del espacio de trabajo.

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

## Política de VM y compilador instalado

Este ejemplo enlaza y selecciona explícitamente el SDK estático `VeroScriptBytecodeVm`. Para usar en su lugar un intérprete instalado, llame a `FInstalledEnvironment::LoadVmBackend(id, factory, error)` y, tras el éxito, pase esa fábrica al host de ejecución. Instalar un backend no lo selecciona para una VM de Core directa. Mantenga vivos a los propietarios de la fábrica y del entorno durante la ejecución.

`FCoreEnvironmentOptions.ScriptCompileExtensions` proporciona la política de confianza para extensiones de compilación instaladas. Sus raíces proceden de `entries.compiler`; las raíces suministradas por el llamador no reemplazan esas entradas. Core combina esta política con cada solicitud de compilación, conservando los presupuestos finitos más estrictos e intersecando las raíces fuente permitidas. Proporcione una fábrica de VM o una ruta para los scripts de compilación, nunca ambas. Los ganchos de instalación utilizan un dominio gobernado separado. Los hosts del SDK de escritorio seleccionan un backend con `FClientOptions.VmBackendFactory` o `VmBackendPath`. Los comandos de paquetes de escritorio usan de forma predeterminada el backend en `Vm/` junto al ejecutable. Anúlelo con `--vm-backend=<file-or-directory>`. Las rutas relativas parten del directorio de lanzamiento. Los hosts móviles y web compilados con una VM estática pueden seguir usando ese valor predeterminado. Use `auto` o `vs-bytecode` para el backend suministrado. Use `none` para deshabilitar la VM de ganchos. Si la transacción requiere un gancho, seleccione un backend disponible y reintente. Use `./none` para una ruta con ese nombre.

Las reglas unificadas de selección automática, explícita y deshabilitada se documentan en [Selección de backends de servicio](../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/es-ES/index.md) · [en-US](../en-US/embedding.md) · [de-DE](../de-DE/embedding.md) · [es-ES](embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](../it-IT/embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](../pt-BR/embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
