# Diagnósticos y errores

Por lo general, los problemas en VeroScript se dividen en diagnósticos de compilación y errores en tiempo de ejecución. Los diagnósticos de compilación deben corregirse antes de la ejecución; los errores en tiempo de ejecución solo ocurren cuando se ejecuta la ruta correspondiente.

## Diagnósticos de compilación

La compilación comprueba la estructura léxica y sintáctica, la búsqueda de nombres, las conversiones, las sobrecargas, las restricciones genéricas, la implementación de interfaces, la visibilidad de módulos y las reglas de declaración. Utilice `--check` para compilar sin ejecutar el script:

```powershell
veroscript --check script.vs
```

El modo de comprobación no invoca `main`, por lo que resulta adecuado para comprobaciones al guardar en el editor, validación en CI y verificación previa al empaquetado. Los diagnósticos incluyen información de archivo, línea y columna, muestran nombres de origen limpios (conservando firmas de sobrecarga, ámbitos, argumentos genéricos y capas de referencia/`const` sin marcadores internos de enlace) y señalan separadores de acceso `.` / `::` no válidos. Una única causa raíz puede producir varios diagnósticos relacionados, por lo que conviene corregir primero el error más temprano.

## Errores en tiempo de ejecución

Los fallos en tiempo de ejecución pueden deberse a:

- un índice fuera de rango en un arreglo, cadena o contenedor;
- un `assert` cuya condición es `false`;
- un intento de invocar un delegado sin enlazar o realizar otra operación no válida en tiempo de ejecución;
- un fallo en una operación de archivo, directorio o directorio de trabajo;
- una operación no válida en un canal cerrado;
- límites de profundidad de recursión, operaciones de tipo o enlaces con el host.

Un fallo en tiempo de ejecución finaliza la ejecución actual o se notifica mediante el resultado de ejecución y el flujo de error del host. Un host integrado debe inspeccionar `FRunResult` y conservar el texto del error y las ubicaciones de diagnóstico cuando sea necesario.

La ejecución en VM, mixta y JIT utiliza los mismos diagnósticos del lenguaje. Cuando un núcleo JIT notifica un fallo aritmético o de conversión, el tiempo de ejecución lo asigna a la mejor ubicación de origen disponible y conserva cualquier diagnóstico auxiliar más específico. Los hosts deben consumir el diagnóstico estructurado y su ubicación en lugar de hacer coincidir el texto localizado mostrado.

## Excepciones de script

`throw` lanza un valor de script que puede propagarse a través de las llamadas y gestionarse con `try`/`catch`. Un controlador tipado o `catch (...)` puede gestionar excepciones de script, pero no puede interceptar fallos del motor o del tiempo de ejecución, incluido un `assert` fallido. Un bloque `finally` se ejecuta igualmente mientras cualquiera de ambos tipos de fallo se propaga. Consulte [Flujo de control](../language-basics/control-flow.md#exceptions) para ver la sintaxis completa y las reglas de coincidencia.

## Idioma y salida

La herramienta de línea de comandos puede seleccionar el idioma de los diagnósticos:

```powershell
veroscript --lang en --check script.vs
```

`VERO_LANG` también puede seleccionar el idioma predeterminado. La salida estándar del script y la salida de errores de diagnóstico son flujos independientes y deben mantenerse separados en una integración con el host.

## Orden de investigación

Las páginas de referencia deben establecer primero las declaraciones, los ámbitos, los tipos y la visibilidad de módulos. Ante un fallo real, utilice `--check` para descartar problemas de compilación, reproduzca los fallos en tiempo de ejecución con una entrada mínima y después inspeccione los permisos del host, las rutas de importación y las rutas de búsqueda de la biblioteca estándar.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-reference/diagnostics.md) · [de-DE](../../de-DE/language-reference/diagnostics.md) · [es-ES](diagnostics.md) · [fr-FR](../../fr-FR/language-reference/diagnostics.md) · [it-IT](../../it-IT/language-reference/diagnostics.md) · [ja-JP](../../ja-JP/language-reference/diagnostics.md) · [ko-KR](../../ko-KR/language-reference/diagnostics.md) · [pt-BR](../../pt-BR/language-reference/diagnostics.md) · [ru-RU](../../ru-RU/language-reference/diagnostics.md) · [zh-CN](../../zh-CN/language-reference/diagnostics.md) · [zh-TW](../../zh-TW/language-reference/diagnostics.md)
