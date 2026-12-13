# ABI de WebAssembly, artefactos y contrato de publicación

## Tres superficies públicas

`VeroScriptWebAssembly.h` es la fachada de C++, `VeroScriptWebAssemblyC.h` es la ABI de C de WebAssembly, y el envoltorio y las declaraciones de TypeScript conforman el SDK para navegador. Mantén coherentes los campos comunes de resultado, los nombres de backend, las etiquetas de idioma y el comportamiento de entrada entre estas superficies. La ABI nativa independiente de Interop no define la ABI de WebAssembly.

## Nombres y compatibilidad

Utiliza el módulo y destino CMake `VeroScriptWebAssembly`, el espacio de nombres C++ `VeroScript::WebAssembly` y el punto de entrada TypeScript `veroscript-webassembly.ts`. El archivo del SDK es `VeroScriptWebAssemblySDK`; el instalador es `VeroScriptWebAssemblyInstaller`. Preserva los nombres de ABI de C `vero_web_*`, `VeroWeb*` y `VERO_WEB_*` en la versión de ABI `0.1.1`. El perfil de instalador `web`, el componente `web-sdk` y el ID de producto `dev.veroscript.web` identifican los registros de instalación existentes.

## Artefactos y verificación de publicación

Publica el conjunto completo de ocho archivos: pares interactivo y rápido `.mjs`/`.wasm`, envoltorio `.ts`/`.d.ts` y ambas declaraciones `.d.mts` del motor. Los archivos de la biblioteca estándar y de localización están integrados en el sistema de archivos virtual. Comprueba los tipos de los enlaces y declaraciones, audita el inventario completo y ejercita el SDK generado en Chromium sin interfaz gráfica, incluidas entrada interactiva, Web Workers y terminación de Workers. La auditoría de artefactos aplica presupuestos de descarga de Release de 17 MiB para Wasm interactivo y 11 MiB + 64 KiB para Wasm rápido. Son límites de publicación, no límites de ABI; superar solo una comprobación de código fuente no establece aceptación en navegador.

La línea base actual incluye numéricos exactos y ámbitos de tipos anidados, locales y genéricos.

El producto Web ensambla estáticamente `VeroScriptBytecodeVm`. Las comprobaciones de código fuente, las extensiones del compilador, las ejecuciones directas y los programas reutilizables usan este intérprete seleccionado explícitamente.

Ambos motores Wasm admiten capturas inicializadas, clausuras `mutable` y variables `static` locales a través de Core. Las capturas por valor son de solo lectura por defecto; los valores de función copiados comparten su entorno, mientras que una nueva evaluación de lambda crea un nuevo entorno. Las variables estáticas locales se inicializan en el primer uso y reintentan tras un fallo de inicialización. Cada ejecución de programa comienza desde cero, incluidas sus variables estáticas locales; esto también se aplica a las ejecuciones interactivas. La ABI Web y la API de TypeScript no cambian.

## ABI y localización

La versión semántica del runtime, la versión de la ABI de WebAssembly, la versión de bytecode, los indicadores de capacidad y el idioma seleccionado son valores independientes. Descubre las etiquetas BCP 47 de catálogo disponibles en tiempo de ejecución. No traduzcas identificadores de API, campos de protocolo, ID de diagnóstico ni versiones, y no derives el comportamiento de un número fijo de idiomas.

## Capacidades de programa y entrada

Mantén sincronizadas las exportaciones de la ABI de C, las declaraciones de TypeScript y la detección de capacidades. La compatibilidad de compilar una vez requiere exportaciones de compilar, ejecutar y destruir; la ejecución interactiva de programas requiere además la exportación interactiva Asyncify. Una exportación aditiva ausente significa que la capacidad no está disponible; nunca fabriques un manejador de programa.

Las matrices de contexto fuente contienen cantidades coincidentes de rutas UTF-8 y códigos fuente, prestadas únicamente durante la llamada. Los manejadores de programa pertenecen a su runtime creador y no pueden moverse entre instancias de runtime. El JSON de resultado transporta diagnósticos, salida, política de backend solicitada, tiempos y contadores JIT. La verificación de publicación debe cubrir reutilización de manejadores, estado nuevo por ejecución, destrucción, suspensión interactiva y selección de idioma.

<a id="web-execution-policy"></a>

Los módulos publicados no seleccionan ningún backend JIT. `vm` interpreta bytecode; `mixed` sigue siendo el valor predeterminado y también ejecuta mediante la VM. `jit` devuelve el diagnóstico estructurado `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory` antes de ejecutar inicializadores de aplicación o `main`, o solicitar entrada. Los niveles de ejecución JIT nativa pertenecen a `Modules/Execution/VeroScriptAsmJit`; los módulos Web ni incluyen ni cargan dinámicamente ese backend JIT. Los llamadores existentes que usaban `jit` deben seleccionar `vm` o `mixed`. Los nombres de política y los ID de ABI de C permanecen estables; `result.backend` registra la política solicitada y todos los contadores JIT son cero.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/release-contract.md) · [de-DE](../de-DE/release-contract.md) · [es-ES](release-contract.md) · [fr-FR](../fr-FR/release-contract.md) · [it-IT](../it-IT/release-contract.md) · [ja-JP](../ja-JP/release-contract.md) · [ko-KR](../ko-KR/release-contract.md) · [pt-BR](../pt-BR/release-contract.md) · [ru-RU](../ru-RU/release-contract.md) · [zh-CN](../zh-CN/release-contract.md) · [zh-TW](../zh-TW/release-contract.md)
