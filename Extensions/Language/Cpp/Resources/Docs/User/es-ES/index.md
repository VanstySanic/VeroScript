# SDK de C++

El SDK de C++ es la superficie de integración nativa de VeroScript. Contiene la
API de integración del entorno de ejecución y las herramientas de código fuente orientadas a C++. La ABI C que utilizan
Python, C#, Rust y otros adaptadores se documenta por separado en el
[SDK de Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md).

## Elegir un módulo

| Módulo | Para qué usarlo |
| --- | --- |
| [Integración](embedding.md) | Comprobar, cargar, ejecutar, invocar, recargar y configurar VeroScript desde un host C++. |
| [Bindings de host](bindings.md) | Describir y registrar funciones nativas, tipos de host, miembros, operadores y tipos genéricos de host. |
| [AOT](aot.md) | Generar código fuente C++17 a partir de VeroScript para una compilación nativa. |
| [Frontend de C++](frontend.md) | Analizar el subconjunto de C++17 admitido en el AST público compartido. |
| [BindGen](bindgen.md) | Generar un catálogo de bindings y referencias de API legibles a partir de declaraciones de C++. |
| [Transpiler](transpiler.md) | Convertir el subconjunto de C++17 admitido en código fuente VeroScript y mapas de código fuente. |

El frontend es compartido por BindGen y Transpiler. Acepta deliberadamente un
subconjunto acotado de declaraciones y código fuente, y falla de forma segura con diagnósticos cuando una
construcción no puede preservar su semántica. BindGen describe una superficie nativa
existente; Transpiler convierte la semántica del código fuente; ninguna de las dos herramientas es un compilador general de C++.

## Orden de integración

Para una aplicación anfitriona, sigue este orden:

<a id="explicit-vm-selection"></a>

Antes de la ejecución, selecciona una VM compatible mediante `FEngineConfig::VmBackendFactory`/`VmBackendPath` o la API de selección de Session. Enlazar únicamente el SDK de C++ no selecciona ningún intérprete. Los procesadores de compilación de scripts también necesitan una VM. Consulta [VeroScriptBytecodeVm](../../../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/es-ES/index.md) para conocer los objetivos del SDK y la configuración necesarios.

1. Elige `VeroScriptEngine` para tareas puntuales o `VeroScriptSession` para un
   módulo y estado de ejecución persistentes.
2. Registra las funciones y tipos de host antes de cargar un módulo.
3. Ejecuta `CheckSource`/`CheckFile` antes de `RunSource`/`RunFile` cuando el host pueda
   informar por separado de los errores de validación.
4. Exporta y valida el catálogo de bindings cuando la superficie del host vaya a ser consumida
   por un IDE, un LSP, un paquete o un verificador estático.
5. Trata los callbacks y la ejecución en hilos worker como puntos de entrada concurrentes del host;
   sincroniza el estado perteneciente al host.

## Límites de hilos y salida

Las variables globales de script y los campos estáticos de clase están aislados por hilo worker nativo.
Usa `channel<T>` cuando el script necesite un mecanismo explícito de compartición
sincronizada. Los callbacks nativos, interceptores de instancias, observadores de mutación y
símbolos de host AOT pueden ejecutarse de forma concurrente cuando se alcanzan desde workers. Mantén vivo su
estado capturado y `UserData` durante toda la ejecución y proporciona la
sincronización necesaria en el lado del host.

El paquete AOT se reconstruye intencionadamente como una única unidad de traducción. Su
archivo de entrada, fragmentos del entorno de ejecución, fragmentos del programa y manifiesto son una distribución
de código fuente, no bibliotecas enlazables de forma independiente. Esto preserva plantillas,
el enlazado interno y el orden de inicialización global.

## Memoria gestionada

API de host: `VeroScriptSession::GetMemoryContext()` / `VeroScript::Memory`. Consulta la referencia de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md) para ver propiedad, cuotas, expiración de vistas y concesiones.

## Idioma de los diagnósticos de las herramientas de código fuente

El frontend de C++ y las herramientas C++ BindGen/Transpiler emiten actualmente su ayuda, errores de argumentos y diagnósticos de declaración en inglés. Las CLI de BindGen/Transpiler no aceptan `--lang`; seleccionar un idioma de diagnóstico en tiempo de ejecución no traduce los mensajes de estas herramientas. Los códigos de diagnóstico y las ubicaciones de código fuente siguen siendo adecuados para el procesamiento programático.

## Entorno de módulos y backends

Cuando un entorno de módulos proporcionado dispone de resolutores de ejecución, Engine/Session puede heredar sus elecciones automáticas de backend. Las fábricas y archivos/directorios explícitos siguen teniendo prioridad; el ensamblado de `VeroScriptVm` sin procesar sigue siendo explícito. Consulta [Selección de backends de servicio](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
