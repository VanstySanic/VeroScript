# Backends de VM reemplazables

<a id="vm-provider-assembly"></a>

Core es propietario de los programas, valores, marcos lógicos, operaciones del lenguaje, gobernanza y despacho. El intérprete completo de bytecode pertenece a `VeroScriptBytecodeVm` en `Modules/Execution/VeroScriptBytecodeVm`. Su identificador de backend es `vs-bytecode`; el nombre de su paquete es `vs-bytecode-vm`. Pure Core no selecciona implícitamente ni una VM ni un JIT. Runtime ensambla explícitamente la biblioteca dinámica oficial en `Vm/`; los productos estáticos Interop, Web y móvil inyectan explícitamente su VM.

## Ensamblado estático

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

## Ensamblado dinámico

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

La selección pertenece a un dominio de ejecución y queda congelada cuando se confirma la ejecución del script. `Session.Clear()` no la descongela. Cada contexto activo tiene una instancia independiente; la reentrada síncrona utiliza la misma instancia activa. El backend oficial puede reutilizar una instancia completamente inactiva dentro del mismo dominio e hilo. Una configuración fallida conserva la elección anterior; un fallo antes de la entrada sigue siendo corregible.

Los procesadores de compilación de scripts también requieren una elección de ejecución explícita: `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` o `.VmBackendPath`. El análisis sintáctico, la compilación ordinaria y el análisis que no ejecutan procesadores no necesitan ninguna VM. Los trabajadores y los contextos aislados de limpieza heredan la selección y las reglas de gobernanza existentes.

## Compilación independiente y SDK

El contrato de ejecución es solo de encabezados y no enlaza ningún binario de Core. Los backends invocan las operaciones del lenguaje a través de servicios proporcionados por su propietario Core real. Los hosts enlazan Core junto con una VM estática, o enlazan Core y cargan una VM dinámica. Un SDK combinado puede contener ambos; enlazar por sí solo no realiza ningún registro.

```text
cmake --install <build> --component VeroScriptExecutionContract --prefix <sdk>
cmake --install <build> --component VeroScriptBytecodeVmSdk --prefix <sdk>
cmake -S Modules/Execution/VeroScriptBytecodeVm -B <vm-build> -DCMAKE_PREFIX_PATH=<sdk>
```

## Restricciones de ejecución y publicación

`EExecutionBackend::Vm`/`Mixed`/`Jit` sigue siendo una política independiente. No se selecciona ningún JIT de forma predeterminada. La ausencia de VM o de capacidad informa de un error sin preparar argumentos dos veces ni ocultar un respaldo. Los límites, la cancelación, los permisos y la limpieza acotada compartida conservan la semántica de Core. Una limpieza incompleta o un estado de backend no válido requiere restablecer `Session`. La versión de producto es `0.8.1`; los binarios también deben coincidir en huellas de encabezados públicos, compilador, STL, CRT, plataforma y diseños. Windows utiliza ajustes `/MD` coincidentes; iOS/Web utilizan ensamblado estático. Las pruebas de escritorio no sustituyen la validación de cadenas de herramientas y dispositivos móviles.

La distribución independiente proporciona un archivo portátil ZIP/tar y un `.vspkg` instalable con su manifiesto en la raíz del archivo. Instale este último con `veroscript install ./vs-bytecode-vm-0.8.1-<target>.vspkg --path=<project>`. La instalación registra el servicio `vm` y el identificador `vs-bytecode`; no cambia un dominio de ejecución existente. Una extracción portátil puede seleccionarse directamente por archivo o directorio.

## Compilación sin VM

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

GUI y otros hosts del SDK de C++ pasan la VM seleccionada mediante `FEngineConfig`; los scripts de marcado utilizan `Gui::FMarkupScriptOptions::Engine`. Los adaptadores conservan esa elección; el SDK de C++ sin procesar no selecciona un backend implícitamente. Las pruebas de módulos del repositorio independiente pueden suministrar explícitamente `-DVEROSCRIPT_TEST_VM_LIBRARY=<matching dynamic backend file>`.
