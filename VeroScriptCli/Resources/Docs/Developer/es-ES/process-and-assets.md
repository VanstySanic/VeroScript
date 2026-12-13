# Contrato de procesos y recursos de la CLI

## Puntos de entrada

`VeroScriptCli` es una capa delgada de procesos para `veroscript`, `veroscript-lsp` y
`veroscript-dap`. El punto de entrada ordinario despacha las operaciones de compilación, comprobación, ejecución y
paquetes. El código de REPL y vigilancia añade la orquestación interactiva de código fuente y cambios de archivos.
Los puntos de entrada LSP y DAP delegan el comportamiento del lenguaje en Tooling.

La CLI no debe duplicar la semántica del compilador, la VM, el depurador ni el espacio de trabajo.
Los nombres de subcomandos, opciones, variables de entorno, códigos de salida, ID de diagnóstico
y formatos de salida son tokens de compatibilidad y no se localizan.

## Resolución de recursos

La resolución distingue entre raíces de código fuente, raíces del SDK, directorios `bin`, directorios de la biblioteca
estándar y directorios de localización. Un ejecutable y sus
recursos en tiempo de ejecución deben provenir de una instalación compatible. El respaldo mediante variables de entorno
y `PATH` es un comportamiento de descubrimiento, no permiso para mezclar instalaciones.

## Comportamiento del proceso

Stdout, stderr, el manejo de líneas de diagnóstico, los flujos de entrada, la cancelación de procesos
y la propagación de códigos de salida deben permanecer estables para consumidores de IDE, SDK y shell.
El entramado LSP/DAP pertenece a las implementaciones de transporte de Tooling; la CLI solo gestiona
el inicio y la terminación del proceso.

## Límite Unicode del proceso

El punto de entrada `wmain` de Windows convierte los argumentos UTF-16 a UTF-8 una sola vez antes de llamar a `VeroScript::Cli::Run`. Mantenga vivas las cadenas propietarias y el arreglo de punteros de argumentos durante toda la llamada. Las operaciones de archivos utilizan los auxiliares de rutas UTF-8. `VeroScriptUnicodeCliTests` cubre rutas de código fuente e importación no ASCII, argumentos de scripts y ejecución de paquetes en modos VM, mixto y con preferencia por JIT. La visualización en terminal y la decodificación de tuberías siguen siendo responsabilidad del consumidor.

## Contrato de registro y despacho

Core expone `VeroScriptCommandLine.h`; la CLI gestiona el registro, el analizador de argumentos y el despacho. `Create` nativo adquiere `INativeExtensionHost::GetService("veroscript.cli", "0.1.1", error)`, convierte el servicio coincidente a `ICommandLineExtensionService` y registra de forma síncrona un descriptor `FCommandLineModule` propio. El registro se cierra antes del despacho; una declaración fallida invalida el lote. Un módulo de rol combinado debe tolerar la ausencia de servicio CLI en anfitriones que no sean CLI. Cada módulo debe declarar al menos un comando u opción; declarar cualquier opción requiere una devolución de llamada Configure.

Los ID y nombres son letras ASCII, dígitos, guiones bajos o guiones sensibles a mayúsculas y minúsculas, de como máximo 64 caracteres, sin guion inicial ni final. Los comandos y opciones de Core están reservados. El registro acepta como máximo 256 módulos y 256 comandos más opciones por módulo; las descripciones, el uso y las etiquetas de valores rechazan caracteres de control y están limitados a 8192 bytes. Las opciones requieren por defecto un valor y no son repetibles; una marca presente suministra una cadena vacía y una opción ausente no tiene entrada en el mapa. Utilice `--name=value` cuando el valor se parezca a otra opción.

Las devoluciones de llamada Configure validan y almacenan el estado una sola vez en orden de ID de módulo antes de la ejecución ordinaria o el despacho de comandos; solo se suministran los valores del módulo propietario. No deben ejecutar scripts. La ayuda omite la configuración y la ejecución de comandos, aunque la carga y el registro nativos siguen ocurriendo. Las devoluciones de llamada Run reciben argumentos UTF-8 intactos, etiqueta de idioma, flujos y el entorno seleccionado. Mantenga los ciclos de vida del contexto y estado prestados acotados al despacho; no retenga referencias fuertes hacia el entorno propietario del registro. Espere a los trabajadores antes de que regrese Destroy nativo. El anfitrión retiene el código, captura excepciones de devoluciones de llamada y valida los códigos de salida en 0..255. Los comandos nativos bloqueantes gestionan su propia cancelación.

El [ejemplo de código fuente de NativeModule](../../../Examples/NativeModule/README.md) demuestra la compilación con SDK coincidente y la integración de paquetes. `VeroScriptCliModulesTests` y `VeroScriptCliRegistryTests` cubren el análisis, los conflictos de nombres, Unicode, los ciclos de vida, la habilitación/deshabilitación y los límites de argumentos.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/process-and-assets.md) · [de-DE](../de-DE/process-and-assets.md) · [es-ES](process-and-assets.md) · [fr-FR](../fr-FR/process-and-assets.md) · [it-IT](../it-IT/process-and-assets.md) · [ja-JP](../ja-JP/process-and-assets.md) · [ko-KR](../ko-KR/process-and-assets.md) · [pt-BR](../pt-BR/process-and-assets.md) · [ru-RU](../ru-RU/process-and-assets.md) · [zh-CN](../zh-CN/process-and-assets.md) · [zh-TW](../zh-TW/process-and-assets.md)
