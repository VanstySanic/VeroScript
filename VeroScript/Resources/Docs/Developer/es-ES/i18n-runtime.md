# Contrato en tiempo de ejecución de i18n de aplicaciones

El núcleo es propietario de los valores, las raíces de contexto atómicas, las instantáneas inmutables de proveedores y los diagnósticos normales de llamadas nativas. La internacionalización de aplicaciones nunca muta la configuración regional de diagnósticos. ICU, los formatos de archivos de recursos y la actualización de la GUI son responsabilidades externas.

## API pública

- [`VeroScriptI18n.h`](../../../../Public/VeroScriptI18n.h): `FI18nArgument`, `FI18nArguments`, `FI18nConfiguration`, `FI18nText`, `FI18nContext`, `FI18nSnapshot`, `FI18nVersion`.
- `CreateContext(config, services, out, error)`; `CaptureSnapshot()`; `TryLookup`, `TryResolve`, `TryFormat`; `ToScriptValue` / `FromScriptValue` validan la identidad del envoltorio del núcleo.
- `FI18nServices::Publish` publica atómicamente ambas vistas inmutables. `PublishResources` / `PublishFormatter` conservan la última versión de la otra vista. `Acquire` devuelve una instantánea propia. Utilice una vista nueva cuando cambie el contenido de recursos o configuración. Volver a publicar la misma vista omitiendo el propietario conserva su fijación de módulo existente; los punteros compartidos con alias nulo que poseen un bloque de control son fijaciones válidas.
- `ConfigureAndSetServices` intercambia atómicamente la configuración y la referencia de servicio. No muta de forma transaccional un servicio compartido por otros contextos. Los métodos `Set*` fusionan respecto a los últimos valores de los demás campos.
- Resolutor: un idioma normalizado exacto por llamada, `Found` / `NotFound` / `Failed`. Las plantillas encontradas vacías son válidas. Solo el núcleo ejecuta la cadena explícita de respaldo.
- Formateador: inmutable, invocable de forma concurrente, `SupportsFormat` y `Format`; la solicitud transporta argumentos tipados originales, idioma solicitado, idioma coincidente, configuración regional efectiva de formato y opciones tipadas. Reserve `literal` / `vero.named` para el núcleo.
- `FI18nWork`: comprobación prestada de la operación actual y límite de salida (cero significa ilimitado). Compruebe la cancelación durante trabajos largos del proveedor y haga cumplir el presupuesto de salida antes de asignar memoria de salida. El núcleo comprueba antes y después de las devoluciones de llamada, pero no puede interrumpir a la fuerza una llamada nativa bloqueante.
- Los valores y las instantáneas poseen sus datos. No se retiene contexto de devolución de llamada, VM, vistas de solicitud prestadas ni `FI18nWork`. La mutación de un valor nativo ordinario se sincroniza externamente; los métodos de contexto y servicio son seguros para hilos. Los valores personalizados y los proveedores deben ser inmutables y seguros para lecturas concurrentes.
- Los propietarios de módulos de proveedor o personalizados sobreviven a las devoluciones de llamada y a los destructores virtuales; pase un propietario explícito para código cargado dinámicamente. No forme ciclos fuertes contexto/servicio -> proveedor -> contexto/servicio. Utilice referencias débiles.
- La recursión `Try*` sobre el mismo contexto se rechaza por hilo. Las lecturas y actualizaciones de configuración siguen siendo posibles desde un proveedor; la operación activa fija su instantánea inicial y su valor de texto incluso si una devolución de llamada sustituye o restablece las variables de valor del llamador. Las entradas `string_view` prestadas deben permanecer válidas hasta el retorno; la salida de error no debe poseer las cadenas de entrada. No vuelva a entrar en una VM en ejecución.
- La igualdad de versiones incluye la identidad del contexto, la revisión de configuración, la revisión de recursos y la revisión del formateador. El agotamiento de revisiones produce un fallo; no existe desbordamiento cíclico ni significado persistente o entre procesos.
- Fallo estructurado: `FI18nError::Status`, `Diagnostic` propio, dominio/clave/idioma/nombre. Un resultado `NotFound` del resolutor no debe tener error; los fallos requieren un estado distinto de `Ok` y un diagnóstico. Las devoluciones de llamada exitosas no deben devolver error.
- `FNativeCallContext::DiagnosticOutput` es una salida prestada para un `FScriptError` propio; los puentes de VM y JIT preservan el identificador y los argumentos y aplican el punto de llamada actual. `I18nServices` es un acceso prestado al servicio de la llamada actual. Los contextos creados desde script capturan la selección de servicio propietaria, no la VM.
- Configure `VeroScriptVm::SetI18nServices`, o `FEngineConfig::I18nServices` / `I18nLimits` en Engine/Session de C++. Los trabajadores heredan la selección y el presupuesto, y usan sus propios controles de ejecución. Los contextos existentes conservan su referencia de servicio tras un cambio de configuración del host.

## Compilación y ejecución

El analizador sintáctico y el compilador consumen el catálogo común `StandardLibrary::GetBindingCatalog`; las entradas canónicas de memoria preceden a i18n. El código de operación relativo al núcleo existente conserva su nombre interno `CallMemory` y ahora indexa este catálogo común. No se introduce ningún nuevo código de operación ni alternativa de `FValue`. `Memory::UsesRuntimeMemory` excluye las entradas de i18n. La carga de bytecode y paquetes comprueba el mismo catálogo; las cargas útiles activas de contexto, proveedor y personalizadas son valores en tiempo de ejecución y no se serializan en una biblioteca.

AsmJit rechaza antes de la entrada las llamadas relativas al núcleo no soportadas, permitiendo el respaldo de VM establecido sin volver a ejecutar una devolución de llamada. Los valores estándar utilizan los protocolos ordinarios de clonación e igualdad del host; la igualdad general de valores no requiere un hash de clave. La igualdad de claves en mapas y conjuntos sigue requiriendo un protocolo de hash válido.

Los métodos ordinarios con nombre del host admiten sobrecargas por tipo de parámetro. Las API de script conservan `text::message_key(domain,key)` / `text::message(domain,key,args)` y `format` / `format_with`; el formateo tipado no invoca implícitamente la implementación posicional solo de cadenas `std::format`.

## Validación

`VeroScriptI18nTests` cubre precisión escalar, datos propios/COW, proveedores, versiones, publicación concurrente, reentrada, límites de cancelación y salida, genéricos/contenedores/`Attribute` de script, herencia de trabajadores, ida y vuelta de bytecode y bibliotecas, VM/Mixed/JIT y puentes de diagnóstico. La parte JIT se ejecuta cuando se proporciona un backend compatible. `VeroScriptI18nExample` enlaza Core y un SDK de Bytecode VM coincidente.

[Ejemplo del SDK de I18n](../../../Examples/I18n/README.md) · [API de usuario](../../User/es-ES/standard-library/i18n.md).

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · Idioma: [en-US](../en-US/i18n-runtime.md) · [de-DE](../de-DE/i18n-runtime.md) · [es-ES](i18n-runtime.md) · [fr-FR](../fr-FR/i18n-runtime.md) · [it-IT](../it-IT/i18n-runtime.md) · [ja-JP](../ja-JP/i18n-runtime.md) · [ko-KR](../ko-KR/i18n-runtime.md) · [pt-BR](../pt-BR/i18n-runtime.md) · [ru-RU](../ru-RU/i18n-runtime.md) · [zh-CN](../zh-CN/i18n-runtime.md) · [zh-TW](../zh-TW/i18n-runtime.md)
