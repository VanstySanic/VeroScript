# Documentación para desarrolladores — VS Code

Las responsabilidades compartidas de editor/nativo y el mantenimiento localizado se mantienen en [Integración común de editores](../../../../../../../../Resources/Docs/Developer/es-ES/editors.md).

Mantén Core, Tooling, VM, JIT y proveedores GUI procedentes de una configuración nativa de fuente/compilación coincidente, incluido el modo de lenguaje C++; la misma versión de producto por sí sola no demuestra compatibilidad de ABI. Los casos de integración del SDK cubren receptores genéricos estáticos, de manejador y de tipos anidados mediante autocompletado y hover. Las instantáneas opcionales `GetLastJitDiagnostics` pertenecen a la API de host de C++ y no se exponen en el protocolo de cable LSP/DAP actual.

Usa `vscode.l10n.t` para mensajes de interfaz en tiempo de ejecución. La [guía compartida de localización](../../../../../../../../Resources/Docs/Developer/es-ES/editors.md#vscode-localization) describe las fuentes de traducción y los archivos generados. Conserva los ID de mensaje, los índices de argumentos y las referencias del manifiesto.

Usa Node.js 22.18.0+ y VS Code de escritorio 1.106.0+. Ejecuta los comandos siguientes desde este directorio de módulo. Las pruebas unitarias verifican la configuración y los recursos de interfaz; las pruebas de integración necesitan Electron/VS Code de escritorio y el Runtime actual. Los entornos de prueba de protocolo de dominio no ejecutan código VM. Revisa package:contents y las licencias del VSIX; la aceptación nativa, los hosts remotos y los dominios de aplicación reales requieren sus propios informes.

```sh
npm ci
npm run typecheck
npm run build
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
```

Ejecuta las suites de Extension Host de escritorio de una en una. Las ventanas simultáneas de pruebas de VS Code pueden competir por el foco del editor usado por los casos de aceptación de autocompletado, deshacer y Enter.

Las pruebas nativas de argv permiten 180 segundos por llamada CLI y evitan macros de host no utilizadas, manteniendo el reenvío de argumentos independiente de la compilación en frío completa de GUI. La configuración de macros sigue cubierta por pruebas dedicadas de configuración/protocolo; la compilación GUI real tiene sus propias puertas de aceptación. Estos presupuestos de prueba no cambian los plazos de LSP o depuración. Normaliza las rutas de entornos de prueba JIT antes de comparar los argumentos reales del proceso.

[Estándares](../../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

## Integración de host y protocolo de dominio

C++, UE y otros hosts deben proporcionar un punto de conexión DAP TCP compatible y enlaces reales. El RunDapTcp del ejemplo de integración usa VeroScriptDapTcp::Run con Stdio.LiveBindings. El host es propietario de los tiempos de vida de enlaces, hilos de ejecución y tiempo de vida del listener tras la desconexión. El complemento depura la VM de script; el código nativo usa su depurador correspondiente. Se admite iniciar una nueva sesión de script en un host en ejecución; la conexión a dominio necesita un puente preparado por el host; una VM JIT que ya está ejecutándose no puede asumirse. Configura metadatos coincidentes de bindingCatalogPaths para la edición y mantén importaciones, macros y versiones de biblioteca estándar coherentes con el host. Los metadatos no registran callbacks ejecutables del host en el Runtime local. El comando deja las opciones de compilación al host; anúlalas explícitamente en launch.json cuando sea necesario. Guarda por tu cuenta las dependencias exclusivas del host fuera de los ámbitos configurados de fuente/importación. Las direcciones de conexión se resuelven en el host de extensión, incluidas las sesiones remotas.

El host debe proporcionar IVeroScriptLiveDebugDomain y declarar veroscriptSupportsDomainAttach: true en initialize. Las declaraciones ausentes o falsas detienen la conexión sin recurrir al modo programa; el plazo inicial de conexión/inicialización es de 10 segundos. La salida registra la identidad del host/dominio y revisiones opacas de fuente/enlaces; no se proporcionan comparación automática de fuentes ni sincronización con LSP. La edición de variables sigue veroscriptCanSetVariable, y las solicitudes no compatibles de pausa/edición fallan explícitamente. La desconexión envía terminateDebuggee: false, y la pérdida de conexión finaliza la sesión sin reconexión automática. El host es propietario de la cancelación, tiempos de vida y planificación de puntos seguros, prepara el puente antes de la ejecución y serializa las llamadas depuradas para el único contexto activo actual. La integración real con host UE requiere validación por separado.

Los indicadores del host también controlan la ejecución paso a paso, la evaluación de expresiones y los puntos de interrupción condicionales; los indicadores omitidos significan no compatible. El complemento actualiza las capacidades correspondientes de VS Code donde estén disponibles y rechaza explícitamente las solicitudes no compatibles. Los puntos de interrupción ordinarios siguen disponibles. Stop/disconnect sigue preservando la propiedad del host sobre la cancelación, incluso cuando el host informa veroscriptCanTerminate. Los eventos `terminated` del host siguen permitiendo el handshake final `disconnect` del editor con `terminateDebuggee: false`. Las operaciones pendientes fallan una sola vez, las respuestas tardías y los eventos de terminación duplicados se ignoran, y un transporte cerrado confirma la desconexión final localmente.

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/Developer/es-ES/workspace-and-debug.md)

## Contrato de inspección de memoria

Mantén los campos DAP `memoryReference` y `veroMemory` como cadenas decimales opacas, incluidos valores que excedan el rango entero seguro de JavaScript. Los hijos de inspección de Variables son de solo lectura y usan manejadores acotados a la detención. Reenvía las capacidades del host; no infieras compatibilidad con `readMemory`/`writeMemory` a partir de metadatos. Las pruebas de integración cubren edición/ejecución/comprobación/depuración nativa de memoria y reenvío de metadatos de dominio; los entornos de prueba de dominio no validan una VM real del host.

## Planificación del cliente y DAP bidireccional

Las ráfagas de eventos del editor comparten una única reconciliación del estado más reciente del documento. Los eventos que llegan durante la reconciliación y las solicitudes explícitas de reinicio permanecen pendientes para la siguiente pasada, incluso tras una pasada fallida. El DAP de dominio añade eventos locales y renumera los mensajes salientes; las respuestas a solicitudes inversas deben mapear `request_seq` de vuelta a la secuencia original del host, incluidas respuestas fuera de orden. Los entornos de prueba de protocolo verifican este mapeo sin realizar lanzamientos de terminal ni sesiones de depuración hijas.

## Integración nativa de fuentes de módulo

`ModuleSources` aplica conversores de URI en la frontera del cliente de lenguaje y llama al `moduleSourceMethod` anunciado. Los URI del editor conservan su URI de cable original, tiempo de vida del servidor y huella de compilación; solo se devuelve el URI original. Las vistas de solo lectura nunca se convierten en superposiciones fuente ni en destinos de edición escribibles. Rechaza instantáneas ausentes, retiradas, canceladas o modificadas, incluidos cambios mientras se espera respuesta. Los símbolos y diagnósticos de módulo permanecen con su cliente propietario. Los reinicios automáticos crean un nuevo tiempo de vida de fuente incluso cuando el objeto cliente y la huella de compilación no cambian.

Establece `VEROSCRIPT_TEST_MODULE_LSP` en el ejecutable absoluto `VeroScriptModuleEnvironmentToolingTests` para el entorno de pruebas nativo de entorno fijo. Establece `VEROSCRIPT_TEST_READER_PROJECT` en la ruta absoluta de un proyecto Reader preparado para verificar diagnósticos GUI y navegación a definiciones contra el Runtime candidato seleccionado y paquetes instalados. Los entornos de prueba no establecidos se omiten.

El servidor de lenguaje del Runtime descubre los entornos de paquetes instalados. El cliente pasa únicamente su propia carpeta de espacio de trabajo o una lista vacía explícita para un archivo fuera del espacio de trabajo. Anuncia `experimental.veroscriptModuleEnvironment.dynamicModuleSources` y reenvía eventos de archivos de entrada de paquetes para servidores que acepten esa capacidad. Las respuestas para fuentes dinámicas se emparejan por URI, proyecto, generación y huella de compilación. Un cambio en `veroscript.lsp.environmentPath` reinicializa el cliente afectado para que el directorio seleccionado surta efecto. `sourceReference` de DAP continúa mediante el manejo estándar de VS Code.

La ayuda de firmas nativa es propietaria de la coincidencia de nombres de anotaciones, la grafía canónica y el análisis de parámetros, incluidas etiquetas multilínea, genéricos anidados y literales con comas. Reenvía sus resultados a través del SDK. Las pruebas de integración cambian la política `caseSensitive` del mismo catálogo de enlaces sin sustituir el cliente, y aplican ediciones `source.organizeImports` mediante VS Code comprobando rangos exactos, preservación de CRLF e idempotencia.

## Presentación de variables y tipos numéricos exactos

Preserva el `presentationHint` completo de cada variable DAP, especialmente `attributes: ["readOnly"]`, a través del SDK y del puente de dominio. `supportsSetVariable` y `veroscriptCanSetVariable` describen operaciones de sesión; no hacen escribible cada variable. Las comprobaciones nativas siguen teniendo autoridad. Los casos de regresión cubren hijos inmutables de `variant`, cargas útiles anidadas, hijos de relojes y variables locales ordinarias editables, además del reenvío de sugerencias con ambos valores de capacidad de edición de dominio.

Los tipos numéricos exactos conservan nombres nativos y valores textuales. Las pruebas contextuales de TextMate cubren `std::bigint`, `std::rational` y `std::numeric::rounding_mode` sin reservar sus nombres hoja como palabras clave. Los casos de prueba nuevos o editados permanecen sin verificar hasta que se ejecuten la comprobación de tipos y las puertas reales de Extension Host/VSIX con herramientas coincidentes; los informes anteriores no validan fuentes nativas más recientes.

## API de herramientas de complementos

`Public/api.d.ts` define la API 1 de herramientas. `getToolchain(scopeUri, sourceFile?)` resuelve el mismo Runtime, marcadores del compilador, entorno, backend/argumentos de ejecución y ámbitos de código fuente que la extensión base. El archivo fuente opcional expande variables de archivo mientras que el URI de ámbito selecciona la configuración del espacio de trabajo. La resolución puede consultar la versión de la CLI, así que invócala solo para ejecución explícita. `compileArguments` no contiene comando, entrada ni backend de ejecución; los clientes añaden su propio contrato de comando. GUI check/compile fuerzan VM y omiten módulos JIT. Mantén las declaraciones `Public` en el empaquetado VSIX; preserva las exportaciones existentes `ready`/`snapshot` usadas por las pruebas de regresión. Valida esta API en un Extension Host real y un VSIX instalado usando el Runtime coincidente; la ejecución nativa GUI tiene sus propias puertas de aceptación.

La implementación del intérprete reside en el módulo independiente BytecodeVm. Conserva el Runtime empaquetado completo, incluido `Vm/`, en los entornos de prueba del editor reubicados. El inicio nativo de LSP/DAP proporciona su fábrica predeterminada; este editor no añade ningún campo nuevo al protocolo ni infiere una fábrica de host personalizada. Los casos de regresión del SDK cubren hover/autocompletado/firmas/definiciones de capturas de función inferidas, rangos UTF-16 y hover de receptor activo tras una edición incompleta.

Al reubicar el entorno de pruebas de módulo nativo, establece también `VEROSCRIPT_TEST_VM_BACKEND` en la ruta absoluta del módulo VM nativo coincidente dentro del directorio `Vm/` del Runtime. Esto anula la ruta de VM en tiempo de compilación del entorno de pruebas; los programas ordinarios LSP/DAP del Runtime conservan su fábrica nativa predeterminada.

Regenera los iconos de archivo con el [generador compartido de iconos](../../../../../../../../Resources/Assets/icons/README.md#regeneration). Las compilaciones copian el [PNG compartido de producto de 256px](../../../../../../../../Resources/Assets/icons/veroscript-icon-256.png) en el icono de visualización de la extensión.

Utiliza el editor declarado en `package.json`; la dependencia GUI debe coincidir con la identidad de la extensión base. Distribuye el README raíz como página Details de la extensión, sin enlaces a archivos excluidos del repositorio. Solo `extension/readme.md` está exento del filtro de documentación de paquetes funcionales. La publicación en Marketplace requiere acceso a ese editor registrado y haber superado las puertas de aceptación; un cambio en el manifiesto no registra al editor.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
