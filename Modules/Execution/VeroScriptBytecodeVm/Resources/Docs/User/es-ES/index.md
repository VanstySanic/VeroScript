# Bytecode VM

`VeroScriptBytecodeVm` es el intérprete de bytecode con ID de backend `vs-bytecode` y nombre de distribución `vs-bytecode-vm`. Seleccionar un intérprete es independiente de elegir la política de ejecución `Vm`, `Mixed` o `Jit`. Un host Core/C++ sin procesar no tiene ningún intérprete implícito.

## Usar el Runtime instalado

Conserva el Runtime completo correspondiente, incluido `Vm/`. La selección automática usa primero los candidatos habilitados del entorno instalado seleccionado; el intérprete incluido actúa como respaldo del producto cuando no existe ningún candidato automático de VM utilizable. La selección explícita o la deshabilitación tienen prioridad y no se sustituyen por ese respaldo. Los comandos siguientes seleccionan el ID incluido o un directorio descomprimido compatible. Instala un `.vspkg` en el entorno elegido antes de seleccionar su ID de backend. La instalación por sí sola no sustituye un dominio de ejecución congelado; los ID personalizados requieren compatibilidad de paquetes y el entorno seleccionado.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

## Integrar el SDK estático

En un destino de host CMake existente llamado `app`, busca ambos paquetes SDK coincidentes y enlaza ambos destinos. A continuación, configura explícitamente cada VM sin procesar antes de la ejecución. Enlazar la biblioteca por sí solo no la selecciona. Los hosts C++ de Session/Engine configuran `FEngineConfig` o usan la API de selección explícita correspondiente.

```cmake
find_package(VeroScript 0.7.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include <sstream>

std::ostringstream output;
VeroScript::VeroScriptVm vm(output);
VeroScript::BytecodeVm::Configure(vm);
```

## Selección y compatibilidad

Un dominio congela su intérprete cuando se confirma la ejecución; `Clear()` y la recarga de Session preservan esa elección. Una configuración fallida preserva la selección anterior. Usa una nueva Session para cambiar un intérprete congelado. La compilación que ejecuta procesadores de script también necesita una VM explícita; el análisis/compilación ordinaria sin esos procesadores no la necesita. Haz coincidir los encabezados del SDK, Core, compilador/runtime, arquitectura e identidad del backend; las cadenas de versión coincidentes por sí solas no establecen compatibilidad binaria. Los productos estáticos móviles/Web proporcionan su propio ensamblado explícito en lugar de cargar una biblioteca de escritorio.

[C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md) · [CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md)

Las reglas unificadas de selección automática, explícita y deshabilitada están documentadas en [Selección de backends de servicio](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

`BytecodeVm::Configure(FEngineConfig&)` establece los campos de respaldo del producto. La sobrecarga de Session usa `SetFallbackVmBackendFactory`, preservando elecciones explícitas y candidatos del entorno. Por el contrario, `Configure(vm)` sobre un `VeroScriptVm` sin procesar llama directamente a `SetVmBackendFactory`; la VM de bajo nivel no resuelve candidatos instalados por sí misma. Esta distinción también se aplica al ejemplo del SDK estático anterior.

<!-- docs-navigation -->

---

[Usuario](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
