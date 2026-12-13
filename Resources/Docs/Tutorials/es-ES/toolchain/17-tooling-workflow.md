# Flujo de trabajo con Tooling: conectar un editor y un depurador

Este tutorial conecta un proyecto con el servidor de lenguaje y el adaptador de depuración de VeroScript. Primero verificarás la CLI, luego darás al servidor de lenguaje la misma configuración del proyecto, probarás las funciones del editor y, por último, iniciarás una sesión DAP.

## Paso 1: establecer una línea base funcional con la CLI

Usa la CLI y la VM de una misma versión de Runtime, junto con el servidor de lenguaje coincidente y un cliente compatible con LSP y DAP. Guarda los dos archivos siguientes en el mismo directorio de trabajo con permisos de escritura. Ejecuta los comandos del terminal desde ese directorio y ábrelo como espacio de trabajo en el editor.

### hello.vs

```VeroScript
import "lesson-utils.vs";

namespace Lesson
{
	int twice(int value)
	{
		return value * 2;
	}
}

int main(string[] args)
{
	std::chrono::now();
	int value = Lesson::twice(lessonSeed());
	print("value={}, argc={}", value, len(args));
	return 0;
}
```

### lesson-utils.vs

```VeroScript
export int lessonSeed()
{
	return 21;
}
```

```powershell
veroscript --version
veroscript --check hello.vs
veroscript --vm-backend=vs-bytecode --backend=vm hello.vs red blue
```

La comprobación tiene éxito sin ejecutar el script. La ejecución imprime `value=42, argc=2` y termina con código cero.

Si la comprobación falla, corrige el proyecto o la instalación antes de configurar el editor. El servidor de lenguaje usa el mismo análisis orientado al compilador, por lo que un resultado distinto suele indicar diferencias en rutas, macros o catálogos.

## Paso 2: iniciar el servidor de lenguaje

Configura el editor para lanzar el ejecutable `veroscript-lsp` de versión coincidente por entrada y salida estándar. El editor envía `initialize`, espera la respuesta y luego envía `initialized`. Usa la raíz del proyecto como raíz del espacio de trabajo.

Añade los campos siguientes a los `params` de la solicitud `initialize` junto con las capacidades del espacio de trabajo y del cliente. Inicia el servidor en el directorio de la lección para que `.` designe ese directorio. Si el editor lo inicia en otra ubicación, usa la ruta absoluta del directorio, por ejemplo `C:/work/project` en Windows. En otro proyecto, establece `stdlibPath` solo cuando necesites apuntar el servidor a un directorio separado de la biblioteca estándar.

```json
{
	"locale": "en-US",
	"initializationOptions": {
		"veroscript": {
			"importPaths": [
				"."
			]
		}
	}
}
```

Si el cliente admite el registro dinámico de archivos vigilados, el servidor solicita observadores para `**/*.vs` y `**/*.vslib` después de `initialized`. En caso contrario, configura esos patrones en el cliente o envía notificaciones `workspace/didChangeWatchedFiles` explícitamente.

Abre un documento `.vs` y deja que el editor envíe `didOpen`. El servidor mantiene en memoria el búfer abierto, de modo que los archivos importados pueden analizarse antes de guardarse. Usa notificaciones incrementales `didChange`; las versiones obsoletas del documento se ignoran.

## Paso 3: probar la asistencia del editor

Abre el archivo `hello.vs` que guardaste en el paso 1.

1. Introduce temporalmente un error de sintaxis o tipo y confirma que se publican diagnósticos; después deshaz el error.
2. Sustituye `std::chrono::now();` por `std`, sitúa el cursor a continuación, invoca el autocompletado y acepta el espacio de nombres; inserta `std::`. Escribe `ch` y acepta `chrono`; inserta `chrono::` para que puedas inspeccionar sus miembros. Termina la línea como `std::chrono::now();` para que el ejemplo siga siendo válido. El autocompletado de espacios de nombres añade `::` solo cuando no sigue ya uno al rango reemplazado.
3. Sustituye temporalmente `Lesson::twice(lessonSeed())` por `Lesson::tw` y solicita autocompletado. Si el cliente anuncia `textDocument.completion.completionItem.snippetSupport`, comprueba el marcador de parámetro para `twice`. Restaura la llamada original antes de continuar.
4. Pasa el cursor sobre un segmento de espacio de nombres, una función o un tipo e inspecciona su detalle resuelto.
5. Ve a la definición de `lessonSeed` desde su llamada en `hello.vs` y comprueba que abre `lesson-utils.vs`. Encuentra `Lesson` y `main` en los símbolos del documento; luego busca `Lesson::twice` con `workspace/symbol` y resuelve un resultado con `workspaceSymbol/resolve`.
6. Resuelve un elemento de autocompletado para inspeccionar su documentación Markdown cuando esté disponible. Abre el enlace de la línea `import "lesson-utils.vs";`.
7. Solicita tokens semánticos y luego solicita un delta de tokens semánticos con el identificador del resultado anterior.
8. Prepara un renombrado sobre `Lesson`, renómbralo a `Practice` y comprueba que su declaración y la llamada cualificada cambian juntas.
9. Formatea el documento, luego formatea un rango seleccionado y comprueba que la edición cubre líneas completas. Prueba `source.formatDocument`. Para probar `source.organizeImports`, duplica una vez la línea `import` y comprueba que la acción elimina el duplicado. Guarda ambos archivos antes de ejecutar de nuevo `veroscript --check hello.vs`.

Los autocompletados de genéricos e invocables pueden usar fragmentos LSP cuando proceda. El servidor envía fragmentos solo cuando el cliente anuncia `textDocument.completion.completionItem.snippetSupport`; las demás inserciones usan texto plano. Los espacios de nombres de la biblioteca estándar son objetivos útiles de autocompletado y navegación, pero no se pueden renombrar. Las acciones de código incluyen formateo completo y eliminación conservadora de importaciones duplicadas exactas; ninguna acción reescribe código no relacionado.

## Paso 4: añadir metadatos del anfitrión cuando el proyecto usa enlaces

Sigue este paso si trabajas con un proyecto que usa enlaces del anfitrión. Con los dos archivos de la lección puedes pasar directamente al paso 5.

Exporta u obtén los catálogos de enlaces usados por el anfitrión y añádelos a `initializationOptions.veroscript.bindingCatalogPaths` en el mismo orden que usa el proyecto. El servidor fusiona los catálogos y suministra sus funciones, tipos, miembros, anotaciones, plantillas genéricas y documentación al autocompletado, información emergente, símbolos y análisis.

Edita un catálogo mientras el servidor está en ejecución. En la siguiente solicitud se recarga y se vuelven a analizar los documentos abiertos. Recuerda que un catálogo solo describe la interfaz del anfitrión; el anfitrión debe seguir registrando la implementación en tiempo de ejecución.

## Paso 5: cambiar el idioma de los diagnósticos

Establece la etiqueta BCP 47 deseada en `initialize.locale` antes de abrir documentos:

```json
{
	"locale": "zh-CN"
}
```

Reinicia el servidor de lenguaje con el nuevo `locale`. Introduce el mismo error temporal del paso 3 y compara el código de diagnóstico y el mensaje traducido. El código permanece igual y las traducciones faltantes recurren a `en-US`. Corrige el error y guarda el archivo antes de depurar.

## Paso 6: iniciar el depurador

Elige un transporte en el cliente DAP. Usa entrada y salida estándar cuando el cliente lance el adaptador con este comando desde el directorio de la lección:

```powershell
veroscript --debug hello.vs
```

Para un cliente iniciado por separado, arranca el adaptador TCP desde el directorio de la lección y conecta el cliente a `127.0.0.1:4711`:

```powershell
veroscript --debug --dap-port=4711 hello.vs
```

Para preestablecer argumentos del script con el transporte de entrada y salida estándar, usa el comando siguiente en lugar del primero:

```powershell
veroscript --debug hello.vs red blue
```

En el cliente, lanza `hello.vs` con el directorio de la lección como `cwd`. Coloca un punto de interrupción en la línea `print` y usa `["red", "blue"]` como `args` de lanzamiento, u omite `args` si los preestableciste en la CLI. Cuando la ejecución se detenga en el punto de interrupción, continúa y comprueba que aparece `value=42, argc=2` en la salida de depuración. La secuencia de solicitudes y opciones se describe en la [referencia de depuración](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md).

Para una solicitud DAP `launch` o `attach`, usa `program` o `source` en línea y pasa `args` para `main(string[] args)`. Usa `input` para la entrada estándar del script, `env` para anulaciones de entorno, `cwd` para el directorio de trabajo y `stdlibSearchPaths` para las raíces de la biblioteca estándar. La entrada del script es independiente del flujo del protocolo DAP. Las rutas relativas usan `cwd`, o `workspace` cuando no se suministra directorio de trabajo.

La depuración, los rangos de inicialización retenidos y la limpieza acotada usan la ruta de la VM para que los puntos de interrupción, la ejecución paso a paso y las variables sean estables. Mide el rendimiento con una ejecución normal sin depuración.

Los argumentos `initialize` de DAP aceptan un `locale` BCP 47 para diagnósticos y mensajes de error. Los clientes deben ramificar según los campos de éxito y error de DAP y no según el texto traducido del mensaje.

Los puntos de interrupción de línea de origen usan `setBreakpoints`. No se admiten puntos de interrupción de excepción ni de función; sus solicitudes fallan explícitamente, por lo que un cliente no debe mostrar esas clases de punto de interrupción como activas.

Tras `configurationDone`, un anfitrión en red confirma la solicitud y ejecuta la VM en un worker de ejecución. Usa `pause` para solicitar una pausa cooperativa de una VM en ejecución; el evento `stopped` resultante tiene el motivo `pause`. Usa `continue`, `next`, `stepIn` o `stepOut` para reanudar, y usa `terminate` para solicitar la cancelación. El protocolo sigue respondiendo mientras la VM se ejecuta. `disconnect` termina por defecto un programa lanzado pero no uno al que se ha conectado de forma remota; en un anfitrión TCP multisesión, `terminateDebuggee=false` deja el puerto de escucha disponible.

Durante la ejecución, `std::console::write` y `std::console::error` producen salida sin salto de línea. Llama a `std::console::flush()` para hacer visible de inmediato un fragmento de progreso. El adaptador reenvía la salida estándar y la salida de error como eventos de salida DAP independientes antes de que finalice el proceso.

Finaliza una sesión LSP con `shutdown` seguido de `exit`; finaliza la sesión DAP a través del cliente para que el adaptador pueda liberar el proceso depurado.

## Ejercicios

1. Añade una ruta de importación y haz que un módulo se resuelva de forma idéntica en la CLI y en LSP.
2. Envía una versión `didChange` anterior después de una más reciente y confirma que el búfer más reciente permanece activo.
3. Añade un catálogo de enlaces y verifica que una función documentada del anfitrión aparezca en el autocompletado y en la información emergente.
4. Cambia `initialize.locale` a otro idioma empaquetado y confirma que los códigos de diagnóstico y los resultados del script no cambian.
5. Envía `workspace/didChangeWatchedFiles` tras modificar en disco un módulo importado y confirma que se actualizan los diagnósticos de los documentos abiertos.

Para el contrato del protocolo, lee la [referencia del servidor de lenguaje](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/lsp.md).
Para la capa pública de consultas, lee la [referencia del módulo Tooling](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/index.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/17-tooling-workflow.md) · [de-DE](../../de-DE/toolchain/17-tooling-workflow.md) · [es-ES](17-tooling-workflow.md) · [fr-FR](../../fr-FR/toolchain/17-tooling-workflow.md) · [it-IT](../../it-IT/toolchain/17-tooling-workflow.md) · [ja-JP](../../ja-JP/toolchain/17-tooling-workflow.md) · [ko-KR](../../ko-KR/toolchain/17-tooling-workflow.md) · [pt-BR](../../pt-BR/toolchain/17-tooling-workflow.md) · [ru-RU](../../ru-RU/toolchain/17-tooling-workflow.md) · [zh-CN](../../zh-CN/toolchain/17-tooling-workflow.md) · [zh-TW](../../zh-TW/toolchain/17-tooling-workflow.md)
