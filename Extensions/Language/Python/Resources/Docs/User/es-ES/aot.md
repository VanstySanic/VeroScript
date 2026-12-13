# Python AOT

`veroscript aot --target=python` convierte un programa VeroScript verificado en tiempo de compilación en un programa Python legible. El programa generado contiene su pequeño tiempo de ejecución de compatibilidad y no carga la VM de VeroScript, `VeroScriptInterop` ni la extensión `veroscript`.

## Frontera de tiempo de ejecución

El programa generado requiere un CPython 3.11–3.15 proporcionado por el usuario. Se ejecuta con el intérprete del usuario y no empaqueta ningún SDK de Python, enlaces del host ni biblioteca nativa de VeroScript. Por lo tanto, este backend es adecuado para entrega de código fuente cuando el entorno de destino permite ejecutar Python, no para integrar el tiempo de ejecución de VeroScript dentro de un proceso Python existente.

El programa generado conserva la aritmética comprobada, las conversiones, el flujo de control, las importaciones, los módulos fuente de la biblioteca estándar, las excepciones y el modelo de concurrencia admitido de VeroScript. Los trabajadores generados utilizan hilos del sistema operativo; las variables globales y los campos estáticos del script se inicializan a partir de instantáneas por trabajador, mientras que los canales constituyen la capacidad explícita sincronizada compartida entre trabajadores. Los identificadores de tarea pertenecen a un trabajador y no pueden unirse ni cancelarse desde otro trabajador.

## Salida en un solo archivo

```powershell
veroscript aot --target=python app.vs -o app.py
python app.py
```

`-I`/`--import-path` puede repetirse cuando las importaciones de la aplicación se encuentran fuera del directorio del archivo de entrada:

```powershell
veroscript aot --target=python -I modules app.vs -o app.py
```

El comando reemplaza el archivo de salida únicamente después de que la generación tenga éxito. Una conversión fallida no deja un programa Python parcial.

## Paquete de código fuente

Usa `--output-dir` cuando el código fuente generado deba permanecer dividido en un pequeño módulo de tiempo de ejecución y un módulo de programa:

```powershell
veroscript aot --target=python app.vs --output-dir app_python --bundle-name app
python app_python
python -m app_python
```

El paquete contiene `__main__.py`, `__init__.py`, `_veroscript_runtime.py`, `_veroscript_program.py` y `python-aot.manifest.json`. El grafo completo de importaciones se comprueba antes de escribir el paquete. Los archivos del paquete se preparan antes de reemplazarlos, lo cual solo se permite en un directorio regular vacío o en uno que contenga un manifiesto de Python AOT de VeroScript válido y sin contenido no relacionado.

Se rechazan los enlaces simbólicos finales y los junctions de Windows. Durante la confirmación el directorio antiguo se aparta temporalmente, por lo que la ruta de salida puede estar brevemente ausente. Una confirmación fallida intenta restaurarlo.

## Límite admitido y exclusiones deliberadas

El backend admite valores escalares y cadenas, arreglos, mapas, mapas ordenados, conjuntos, colas, pilas, colas dobles, funciones, valores predeterminados, parámetros variádicos, espacios de nombres, importaciones, enumeraciones, clases, estructuras, interfaces, herencia admitida, conversiones comprobadas, valores opcionales, excepciones, `switch` sin caída (non-fallthrough), los módulos fuente de algoritmos, numéricos y aleatorios deterministas, y los contenedores estándar de tareas concurrentes.

Se rechazan los siguientes elementos porque la forma generada no puede preservar su contrato en tiempo de ejecución: parámetros `ref`/`out`, tipos genéricos de usuario abiertos (aparte de los contenedores concurrentes estándar), conjuntos de sobrecargas, destructores de usuario, herencia múltiple de clases concretas, bloques de valores predeterminados de clase, nombres de tipos privados duplicados aplanados, `goto`/etiquetas, caída en `switch`, enlaces del host, lambdas de código fuente y declaraciones locales `static`. Una construcción no admitida produce un diagnóstico y ninguna salida parcial.

Declara los valores de función con un tipo explícito `fn(...) -> T`; la inferencia `auto` para valores de función no es compatible. Los valores de función con espacio de nombres calificado sí son compatibles. Se rechazan los receptores `Super` y los valores de función variádicos; las llamadas variádicas directas siguen siendo compatibles.

Los contenedores `shared<T>` / `handle<T>`, las entradas de tareas invocables y la reflexión ejecutable también se rechazan. Estas características siguen disponibles a través del SDK de Python.

El apagado cierra los canales existentes y espera a los trabajadores junto con cada generación de tareas que estos lancen. Los canales creados durante el apagado comienzan cerrados.

El programa generado utiliza `VERO_JOIN_TIMEOUT_MS` para la espera acotada de apagado; su valor predeterminado es 30000 milisegundos. Un trabajador que llama a `exit(n)` hace fallar esa tarea en lugar de terminar el proceso padre.

## Elección entre Python AOT o el SDK de Python

Usa Python AOT cuando el objetivo de despliegue sea un artefacto de código fuente Python independiente e inspeccionable. Usa el [SDK de Python](index.md) cuando el host necesite ejecución en VM o JIT, carga dinámica, enlaces del host, reflexión, recarga en caliente, invocables retenidos u operaciones de paquetes en tiempo de ejecución.

La cadena independiente de herramientas de código fuente es separada de este backend: usa el [frontend de Python](frontend.md) para inspeccionar declaraciones tipadas de Python, [Python BindGen](bindgen.md) para describir API del host en Python y el [transpilador de Python](transpiler.md) para convertir Python tipado a VeroScript.

## Soporte de memoria en tiempo de ejecución

Actualmente, AOT independiente no admite consultas, búferes, vistas ni tipos de `std::memory`. Las llamadas reales o el uso de estos tipos producen un error explícito de generación; importar `memory.vs` o `core.vs` sin usarlos sigue siendo compatible.

[SDK de tiempo de ejecución](index.md)

Python AOT independiente admite la salida de texto de `std::console`, consultas de capacidades y tamaño de terminal, color, cursor y controles de línea. La salida redirigida informa ausencia de capacidades de terminal, dimensiones cero y operaciones de control fallidas; los nombres, modos o coordenadas no válidos siguen notificando errores. Las funciones integradas de consola desconocidas se rechazan con un diagnóstico de código fuente.

En Windows, los controles de color, restablecimiento de estilo, borrado y cursor usan las API nativas de consola sin habilitar el modo ANSI. Las dimensiones y coordenadas se refieren a la ventana visible; el borrado preserva el historial de desplazamiento fuera de esa ventana.

## Exportación de código fuente de atributos

La comparación de configuración de atributos es una excepción integrada de solo lectura admitida: `has_same_configuration(other)` no introduce alias escribibles. `try_get()` es compatible; `try_get(output)` sigue sin serlo. Consulta la referencia de atributos para conocer estos límites específicos de cada operación.

[std::attribute](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/attribute.md)

<a id="native-bundle-api"></a>

Los usuarios del SDK nativo incluyen `VeroScriptPythonAot.h`. `FPythonAotSourceBundle` contiene `Files` y `ManifestJson`; usa `EmitPythonSourceBundleFromSource` / `EmitPythonSourceBundleFromFile` y luego `WritePythonSourceBundle` para un reemplazo de directorio preparado. `BuildPythonSourceBundle` empaqueta código Python ya generado. La opción `veroscript_executable` del contenedor de control de Python selecciona un ejecutable CLI o un directorio raíz/bin del SDK; si se omite la selección, se usa `VEROSCRIPT_EXECUTABLE`, `VEROSCRIPT_SDK` y después `PATH`. Ese contenedor de CLI externo es independiente del programa independiente generado.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
