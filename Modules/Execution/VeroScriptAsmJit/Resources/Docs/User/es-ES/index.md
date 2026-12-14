# Backend JIT opcional

## Selección y compatibilidad

AsmJit es un backend JIT opcional, distribuido por separado del Runtime. Elige una política de ejecución de forma independiente al backend. La [referencia de backend de CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md#cli-backend-policy) define las opciones heredadas del proyecto, `auto`, `none`, los ID/rutas explícitos y el comportamiento de respaldo. Esta guía cubre el paquete AsmJit, la compatibilidad nativa y la carga manual.

Con un JIT compatible instalado y habilitado en `MyProject`, estos comandos usan la opción heredada y solicitan explícitamente la selección automática, respectivamente:

```text
veroscript --path ./MyProject --backend=jit ./MyProject/main.vs
veroscript --path ./MyProject --jit-backend=auto --backend=mixed ./MyProject/main.vs
```

Para el despliegue manual desde un archivo portable, descarga el archivo funcional desde `Release/Modules/Execution/Jit/<target>/<version>/archives/` y extráelo por separado del Runtime. No se proporciona ningún instalador independiente. Elige la biblioteca o el directorio extraído explícitamente. Una cadena de versión coincidente por sí sola no demuestra compatibilidad: usa un backend que coincida con el Core, la arquitectura, el compilador, la biblioteca estándar y la configuración de runtime del host. Un backend portable seleccionado puede optimizar sin emitir código máquina nativo.

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
veroscript --jit-backend="/path/to/backend-library" --backend=jit main.vs
```

## Rutas y sustitución

Estas reglas del cargador de archivos y directorios se aplican a rutas explícitas, por separado de la selección automática o por ID del entorno de módulos. Un archivo de biblioteca fija un único módulo. Un directorio busca en su raíz y hasta dos niveles secundarios en orden lexicográfico UTF-8 de ruta; gana el primer candidato compatible y utilizable. Los nombres en Windows comienzan por `VeroScriptJit`; los nombres en Linux/macOS comienzan por `libVeroScriptJit`. Se aceptan como máximo 4096 candidatos. Las entradas secundarias ilegibles se omiten. Las rutas relativas usan el directorio de trabajo actual. El cargador de rutas no busca en variables de entorno, el registro ni ubicaciones predeterminadas implícitas. Cambia la selección solo en estado inactivo; si falla, se conserva la selección anterior. Una ruta vacía en las API de integración lo deshabilita.

## API de integración

C++ usa `SetJitBackendPath`; C usa `vs_interop_session_set_jit_backend` y `vs_interop_session_get_jit_backend_info`; C# usa `SetJitBackend` y `GetJitBackendInfo`; Python usa `set_jit_backend` y `get_jit_backend_info`. Elige la política de ejecución por separado. El módulo permanece cargado mientras las fábricas, instancias, workers o artefactos ejecutables retenidos lo necesiten.

El nombre oficial del paquete y el prefijo del archivo de publicación son `vs-asmjit` (por ejemplo `vs-asmjit-0.8.1-win-x64.zip`). El ID de backend de servicio usado para la selección por nombre sigue siendo `asmjit`.

<a id="jit-execution-diagnostics"></a>

## Inspeccionar la ejecución JIT

Antes de la ejecución en un host C++, establece `Diagnostics.MaxFunctions` en un valor positivo y aplica la política con `SetJitPolicy`. Establece también `MaxSites` para recopilar resultados de bucles tipados acotados y llamadas directas. Tras la ejecución, lee `VeroScriptSession::GetLastJitDiagnostics()` o `VeroScriptVm::GetJitDiagnostics()` para una VM gestionada directamente. `MaxFunctions` tiene valor predeterminado cero. Si `DroppedRecords` es distinto de cero, trata la instantánea como parcial.

## Ejecución nativa controlada y AOT estático

<a id="controlled-native-execution"></a>

Los límites de ejecución, la cancelación, los permisos, los marcos y los valores siguen siendo propiedad de Core. Las funciones no compatibles o no instrumentadas recurren al respaldo antes de la entrada; los errores nunca repiten una función. Controlled Mixed JIT es opcional mediante `FJitPolicy::bEnableControlledMixed` (ABI de C `enable_controlled_mixed`, C# `EnableControlledMixed`, Python `enable_controlled_mixed`); la línea base nativa inicial por paso puede ser más lenta que la VM. El modo Jit explícito es independiente de esa política. `ControlledNativeExecutions` / `AotExecutions` cuentan las entradas nativas reales.

Consulta [Integración móvil experimental — Ejecución nativa controlada y AOT estático](../../../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md#mobile-jit-selection).

Las reglas unificadas de selección automática, explícita y deshabilitada están documentadas en [Selección de backends de servicio](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

## Optimizaciones de puntos críticos de AsmJit en 0.6.1 (`JIT-01`)

En destinos con AsmJit habilitado, 0.6.1 amplía la ruta rápida de despacho polimórfico dinámico a argumentos escalares locales (`int`, `uint`, `int64`, `uint64`, `float`, `double`), introduce una caché de métodos de transformación directa indexada por tipo en tiempo de ejecución (`FDirectI32TransformMethodCache`) y optimiza las secuencias indirectas de lectura-modificación-escritura (RMW) de arreglos que comparten el mismo índice para eliminar comprobaciones redundantes de límites/tipo y reducciones de módulo. Estas optimizaciones se aplican estrictamente al backend AsmJit manteniendo una paridad semántica del 100 % entre VM, Mixed y JIT.

<!-- docs-navigation -->

---

[Documentación para usuarios](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
