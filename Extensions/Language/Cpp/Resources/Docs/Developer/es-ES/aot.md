# Emisor AOT de C++

`VeroScriptCppAot` emite C++ a partir de un programa VeroScript validado en compilación. La
API pública admite cadenas de código fuente, archivos, programas, una única cadena de código fuente
generada y resultados `FCppAotSourceBundle` que contienen archivos relativos y un manifiesto
JSON.

## Invariante de paquete

El paquete generado utiliza intencionadamente una única unidad de traducción de C++ más fragmentos
`.inl` generados. Dividir la salida textual en módulos enlazados de forma independiente
cambiaría la instanciación de plantillas, el enlazado interno y el orden de inicialización
global. Por tanto, la disposición del paquete es un contrato de salida, no una elección opcional
de formato.

## Elegibilidad y soporte de ejecución

El emisor valida el módulo de entrada y acepta únicamente las formas admitidas de `main`:
`void main()`, `int main()` o las formas correspondientes con `string[] args`. Emite soporte
de compatibilidad solo para las características utilizadas por el programa,
incluidos valores, contenedores, canales y tareas worker. Las variables globales y los campos
estáticos de los workers AOT están aislados por hilo nativo; los canales constituyen la capacidad
explícita de compartición sincronizada.

Se admiten entradas de tareas con nombre de cadena, `std::concurrent::cancel_task()` / `std::concurrent::cancel_requested()` cooperativos y las
operaciones del sistema de archivos `std::filesystem::is_file()`, `std::filesystem::is_directory()` y `std::filesystem::remove_dir()`. Las entradas de tareas invocables y la reflexión ejecutable `field_info<T>` /
`method_info<T>` se rechazan con un diagnóstico AOT.

El emisor debe rechazar un programa cuando el descenso alteraría la semántica de VeroScript en materia numérica,
de propiedad, excepciones, destrucción, módulos o concurrencia. No debe
devolver código fuente parcial tras un fallo de compilación, comprobación de elegibilidad, paso de descenso
o escritura de salida.

El `array<bool>` generado utiliza una ranura booleana direccionable por elemento para que la indexación
y los argumentos por referencia puedan proporcionar un `bool&` real. Su almacenamiento de elementos no está
empaquetado a nivel de bits y utiliza más memoria que `std::vector<bool>` a igual capacidad.

## Mantenimiento

La cabecera pública del emisor, la implementación del emisor, las pruebas de código fuente generado, las pruebas
de paquetes y la ruta de validación de archivos generados son autoritativos. Cualquier nuevo
ayudante de ejecución debe añadirse únicamente cuando una prueba demuestre el comportamiento
correspondiente de VeroScript y el ayudante siga siendo autocontenido en el paquete
generado.

Consulta [AOT de C++ — Plantillas `pair` de usuario](../../User/es-ES/aot.md#cleanup-container-operations).

Mantén la conversión decimal independiente alineada con `Shared/Private/VeroScriptFloatParsing.h`. `VeroScriptFloatParsingSource.h` del emisor, `MakeRuntimeSupport` y el `VsFloatParsingDetail` generado forman la ruta de salida autocontenida. Al mover la entrada compartida, actualiza conjuntamente su ruta de lectura de CMake y su dependencia de configuración; los consumidores generados no deben necesitar una cabecera privada del árbol de código fuente. Valida el redondeo del ancho de destino independiente y el comportamiento de configuración regional/rango por separado de la ejecución de Core AOT.

<a id="standalone-file-paths"></a>

El `VsPathFromUtf8` generado permanece autocontenido. En Windows, tanto la rama `char8_t` como la rama `u8path` de C++17 construyen una ruta, convierten los separadores a nativos y añaden un prefijo extendido solo a rutas absolutas de al menos 248 unidades UTF-16 nativas. Una ruta UNC completa utiliza la forma extendida UNC; un prefijo extendido existente se conserva y las rutas relativas no se convierten en absolutas. Mantén el rechazo de NUL incrustados antes de la conversión. Actualiza conjuntamente la generación de E/S de archivos y la cobertura de regresión para Unicode, rutas absolutas/UNC largas, rutas relativas y ambas ramas de estándar de lenguaje; no requieras una cabecera fuente privada en los consumidores emitidos.

<!-- docs-navigation -->

---

[Documentación de desarrollo](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
