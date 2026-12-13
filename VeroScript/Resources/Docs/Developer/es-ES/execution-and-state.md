# Ejecución, estado y paquetes del núcleo

[Backends de VM reemplazables](vm-backends.md)

## Estado de la VM

Consulte [Backends de VM reemplazables](vm-backends.md#vm-provider-assembly).

## Metadatos de bytecode y flujo de control

El bytecode transporta los metadatos necesarios para preservar el comportamiento del código fuente y de los paquetes: indicadores de parámetros por referencia, nombres y tipos de captura de cierres, estado de funciones solo de declaración o abstractas, tablas de interfaces y enumeraciones, propiedad de archivos de depuración, regiones de excepciones, rangos `finally`, rangos de inicializadores globales y propiedad de componentes de paquetes. Los códigos de operación de referencia, las conversiones comprobadas y opcionales, `throw` y la limpieza de regiones protegidas son operaciones semánticas, no optimizaciones intercambiables de la VM. La serialización, la recarga en caliente, la reflexión y las herramientas deben mantener alineados los metadatos asociados con las tablas ejecutables.

## Trabajadores y sincronización

Las variables globales de script y los campos estáticos de clase están aislados por trabajador nativo. El registro de tareas de un trabajador y sus identificadores de tarea son locales al trabajador. `channel<T>` es la capacidad sincronizada explícita entre trabajadores; las devoluciones de llamada del host y el estado nativo alcanzable requieren sincronización proporcionada por el host. Un trabajador no puede usar un identificador de tarea de otro trabajador como si fuera local.

## Paquetes y recarga

La carga de paquetes valida los metadatos del módulo y la forma de entrada de aplicación o biblioteca. La recarga de sesión es opcional y prepara una sustitución antes de confirmarla. Las recargas respaldadas por archivos, por módulo compilado y por paquete tienen entradas distintas. Una recarga fallida debe conservar el módulo en funcionamiento anterior y exponer un diagnóstico estructurado.

## Depuración y diagnósticos

Las ubicaciones de depuración, los marcos de pila, las variables, los puntos de interrupción, la evaluación y los motivos de detención son contratos de datos públicos consumidos por Tooling y DAP. Los identificadores de diagnóstico, los rangos de origen y los argumentos de sustitución son datos de máquina estables; los mensajes localizados son presentación.

## Gobernanza de ejecución

`FExecutionLimits` contiene un límite de instrucciones y un tiempo límite real; cero significa ilimitado para ese campo. `FExecutionControl` es un objeto de control compartido y seguro para hilos. Un host puede invocar `RequestCancel` mientras `Run` está activo, y la VM observa la solicitud en puntos cooperativos de ejecución. La cancelación nunca detiene a la fuerza una devolución de llamada nativa o gestionada que ya está en curso, por lo que el estado de la devolución de llamada del host sigue requiriendo su sincronización habitual.

`FScriptCapabilities` es la política de efectos secundarios de la biblioteca estándar. La política puede restringir operaciones de archivos, entorno, consola y tareas. La configuración predeterminada es permisiva; cuando un host proporciona restricciones, la ruta de ejecución debe hacerlas cumplir antes de que pueda ejecutarse cualquier entrada JIT. Se trata de una política de seguridad, no simplemente de una sugerencia de optimización. `FEngineConfig` transporta estos límites, el control y las capacidades junto con las superposiciones de origen y el `EExecutionBackend` solicitado.

Los límites de ejecución, el control de cancelación activo y las capacidades restringidas utilizan la ruta del intérprete cuando es necesario para su cumplimiento. La conexión de depurador, los rangos de inicialización retenidos y la limpieza acotada utilizan `Vm`; el backend solicitado sigue siendo un valor de configuración y no debe notificarse como el backend efectivo en los diagnósticos.

## Limpieza reentrante y transferencias de excepciones

La liberación de valores puede invocar destructores de script que vuelvan a entrar en la ejecución y reubiquen el almacenamiento de marcos de llamada. Conserve los índices de marco a través de estas llamadas y vuelva a adquirir las referencias de marco después. Las lecturas de operandos de bytecode deben permanecer por encima de `StackBase` del marco actual; la limpieza de desenrollado entre marcos libera explícitamente los operandos guardados.

Un retorno o excepción pendiente pertenece a su continuación `finally` envolvente. Los bucles y las excepciones capturadas localmente dentro de `finally` conservan esa transferencia; una transferencia que abandona la región libera los valores sustituidos mediante la ruta normal de propiedad. Una excepción de limpieza no capturada puede reemplazar una excepción de script en propagación, mientras que una excepción capturada dentro de un destructor debe preservar la excepción externa. Un fallo de ejecución y la reutilización de la VM deben liberar los objetos de excepción pendientes. Verifique estos casos en `VeroScriptExceptionTests`, incluidos los modos de depurador y límite de instrucciones; la ejecución gobernada debe seguir contando y comprobando `throw` de forma independiente.

## Servicios numéricos

`VeroScriptNumerics.h` suministra valores inmutables `FBigInteger`/`FRational` y operaciones transaccionales `noexcept` `Numerics::Try*`. `FNumericError` utiliza metadatos fijos; los fallos de asignación no asignan cadenas de error. La copia, el movimiento, el intercambio y la destrucción no asignan memoria y los valores movidos quedan en cero. Los valores inmutables pueden compartirse entre hilos del host; cada operación necesita su propio contexto y devolución de llamada de trabajo sincronizada.

`FNumericOperationContext` combina `FNumericLimits` con una devolución de llamada de trabajo prestada y síncrona. Un límite cero selecciona un valor predeterminado finito: 65.536 bits de valor (máximo estricto 1.048.576), 1 MiB de entrada/salida, 16 MiB de memoria temporal y 16.777.216 unidades de trabajo por operación. La memoria temporal mide el almacenamiento de trabajo nativo solicitado, incluidas las salidas pendientes; no es el montón de la VM ni el RSS del proceso. Las operaciones rechazadas conservan las salidas.

Establezca límites antes de la ejecución mediante `VeroScriptVm::SetNumericLimits`, `FEngineConfig::NumericLimits` o `VeroScriptSession::SetNumericLimits`. Los trabajadores heredan los límites. El trabajo numérico participa en el presupuesto activo de instrucciones, tiempo límite y cancelación, incluida la inicialización global. `VeroScriptNumericBindings.h` convierte valores verificados de Core hacia/desde `FValue` y proporciona la interfaz de servicio nativa. C Interop expone `VS_INTEROP_CAP_NUMERICS`, `vs_interop_numeric_parse`/`to_text`/`convert`, consultas de tipo verificado y un ajustador de límites de sesión; las cadenas conservan su longitud explícita. La correspondencia directa a `BigInteger`/`Fraction` específica de cada lenguaje no es automática. El AOT independiente rechaza las operaciones numéricas en tiempo de ejecución.

Los ganchos de paquete utilizan los mismos servicios con `Packages::FLimits::HookNumericLimits` antes de la inicialización. El formato de paquete, el protocolo de registro y las reglas numéricas JSON no cambian.

```cpp
#include "VeroScriptNumerics.h"

VeroScript::FNumericOperationContext context;
VeroScript::FNumericError error;
VeroScript::FBigInteger value;
bool parsed = VeroScript::Numerics::TryParse("18446744073709551616", value, context, error);
```

## variant / FValueRoot

Consulte [SDK de Interop — variant](../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#exported-value-lifetime).

`FVariantTypeDescriptor` es validado por la VM antes del empaquetado. `Variant::Box` y `Variant::Snapshot` reutilizan la clonación normal. Las cajas no exponen almacenamiento mutable de carga útil. `VisitValueGraph` incluye cajas, objetos, cierres y contenedores; el retiro nunca invoca script en un hilo finalizador. Reserve ranuras de resultado antes de ejecutar devoluciones de llamada o clonar cargas útiles y luego confirme sin asignar memoria. La actividad externa vacía los valores retirados tras la ejecución. Un cierre de sesión solicitado dentro de una devolución de llamada finaliza el desmontaje después de la llamada activa.

La VM admite la semántica completa. Mixed/asmjit recurren de forma segura a la VM para instrucciones de `variant` no soportadas. El bytecode portátil y los paquetes conservan declaraciones e instrucciones. El AOT independiente de C++, C# y Python rechaza explícitamente las dependencias de `variant` antes de generar salida. El depurador expone hijos de solo lectura `$present`, `$type` y `$value`; `type<variant>().kind()` devuelve `"variant"`.
Los puntos seguros de llamada protegen los argumentos prestados y los receptores durante la ejecución. Al salir mantienen vivos los valores de retorno, objetos construidos y resultados de argumentos escribibles hasta que el llamador pueda retenerlos; los préstamos de solo entrada terminan con la llamada. Un fallo al vaciar los valores retirados convierte una llamada por lo demás exitosa en un fallo en tiempo de ejecución; un error de ejecución existente sigue siendo primario. El cierre informa los fallos de limpieza a través del flujo de diagnóstico del host.

## Raíces nativas de devoluciones de llamada asíncronas

Una llamada nativa activa puede retener funciones y capturas mediante `IScriptCallInvoker::RetainForGeneration`. Almacene su `FValueRoot`, nunca el invocador prestado, la VM ni `Args`. El retiro puede producirse en otro hilo; el acceso y la limpieza del lenguaje permanecen en el hilo propietario. Las exportaciones ordinarias y las raíces de finalización protegen el mismo grafo vivo.

Los puntos seguros nativos vacían las raíces de finalización; `DrainGeneration` conserva las raíces ordinarias de préstamo del host. El trabajo de los destructores cuenta contra el presupuesto de ejecución activo, la cancelación y el plazo absoluto. Las sesiones persistentes conservan raíces para su generación. El retorno de nivel superior de una VM directa, la sustitución, la recarga o el cierre las invalidan. Las exportaciones ordinarias siguen bloqueando la sustitución. Un fallo de compilación conserva la generación anterior; la invalidación iniciada tras comenzar la migración no se deshace mediante reversión.

## Cachés de preparación y servicios de ejecución JIT

`VeroScriptProgramPreparation::TryGetCacheInputFingerprint` admite una búsqueda anticipada en caché únicamente cuando la entrada analizada no necesita ejecución de procesadores, reproducción de paquetes ni validación de enlaces con el host. Combine esta huella digital con las huellas completas de origen y resolución del cargador y con la identidad de compilación del compilador. Una búsqueda declinada utiliza la preparación normal y la validación de dependencias del programa preparado. Los metadatos de origen y los límites efectivos de evaluación de constantes participan en esta identidad.

`ICompiledFunctionServices::ExecuteBlock` amortiza el límite nativo-Core para una secuencia acotada de instrucciones. Cada instrucción sigue realizando sus comprobaciones normales de presupuesto, tiempo límite, cancelación y permisos; un salto, retorno o fallo finaliza la secuencia. Esto no habilita ejecución gobernada sin comprobación ni cambia la política predeterminada `Mixed` gobernada.

Las cachés JIT prestadas, no retenidas y de trabajadores aislados preparan primero la entrada; los destinos alcanzados siguen siendo elegibles para compilación. Las cachés retenidas reutilizan una preparación completada únicamente para los mismos requisitos de ejecución. Las rutas no soportadas o no rentables continúan a través de la VM.

Estos cambios de servicios C++ requieren recompilar Core, los backends y los consumidores del SDK desde fuentes coincidentes.

La entrada de módulo completo sigue respetando el presupuesto configurado de compilación anticipada.

`FJitCompiledFunction::bPreferVmForExecution` permite que un backend publique una preferencia de VM independiente de la entrada. Core aplica las preferencias en caché antes de activar los servicios del backend; las estadísticas de respaldo, las comprobaciones normales de VM y el despacho independiente de funciones llamadas siguen disponibles.

## Limpieza acotada tras interrupción

Consulte [Integración C++ — Limpieza acotada tras interrupción](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md#bounded-interruption-cleanup).

## Propiedad de la caché de compatibilidad de tipos

`VeroScriptVm::IsActiveObjectTypeAssignableTo` almacena en caché la compatibilidad exacta de clases e interfaces canónicas por módulo y `ProgramGeneration`. Esta memoria caché pertenece a cada contexto de ejecución y se borra al cambiar de módulo o generación o cuando alcanza su límite de 4096 entradas. Los programas inmutables propios permiten reutilización fuera de llamadas activas. Los programas prestados almacenan en caché solo durante la ejecución y se borran entre llamadas en `BeginExecutionGovernance`; los alias y nombres no canónicos conservan la resolución autorizada de metadatos. Preserve estas condiciones de propiedad e invalidación al optimizar llamadas JIT, copias de valores o consultas del host.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/execution-and-state.md) · [de-DE](../de-DE/execution-and-state.md) · [es-ES](execution-and-state.md) · [fr-FR](../fr-FR/execution-and-state.md) · [it-IT](../it-IT/execution-and-state.md) · [ja-JP](../ja-JP/execution-and-state.md) · [ko-KR](../ko-KR/execution-and-state.md) · [pt-BR](../pt-BR/execution-and-state.md) · [ru-RU](../ru-RU/execution-and-state.md) · [zh-CN](../zh-CN/execution-and-state.md) · [zh-TW](../zh-TW/execution-and-state.md)
