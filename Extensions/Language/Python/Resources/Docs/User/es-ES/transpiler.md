# Transpilador de Python

`VeroScriptPythonTranspiler` convierte un subconjunto estricto y tipado estáticamente de Python 3.11 en código fuente VeroScript. Comparte el análisis de declaraciones con `VeroScriptPythonFrontend` y es independiente del enlace de tiempo de ejecución de Python y del backend AOT de VeroScript a Python.

## Subconjunto admitido

El subconjunto actual incluye funciones tipadas, clases ordinarias, enumeraciones enteras, campos y variables locales anotados, constructores y métodos, literales escalares y de contenedores, llamadas, asignaciones, condicionales, bucles `while` y expresiones ordinarias. Las clases ordinarias de Python se convierten en declaraciones `class` de VeroScript para que el comportamiento de referencia y alias permanezca explícito.

`@dataclass` se rechaza porque los constructores generados, la igualdad y otros comportamientos en tiempo de ejecución no están implementados. Los argumentos con nombre de clase, incluido `metaclass`, también se rechazan porque su comportamiento en tiempo de ejecución no está implementado. Usa clases ordinarias con constructores y métodos explícitos dentro del subconjunto admitido. La conversión integrada `str(...)` se rechaza porque la semántica de formateo de Python no está implementada. Las clases y funciones de usuario llamadas `str` siguen siendo invocables cuando se declaran en el módulo actual o se importan explícitamente en él.

Las anotaciones numéricas seleccionan tipos de ancho fijo de VeroScript; los enteros de precisión arbitraria y la semántica de división entera hacia abajo de Python no se emulan silenciosamente. Las importaciones dinámicas, el código asíncrono, las comprensiones, generadores, descriptores, propiedades, herencia múltiple, reflexión y declaraciones locales sin anotación se rechazan con diagnósticos. Las comparaciones que involucran contenedores conocidos estáticamente y vistas de diccionario informan de un diagnóstico de código fuente. Esto también se aplica a comparaciones que pueden despacharse a un método de comparación rica de Python o que mezclan un entero de 64 bits con un valor de punto flotante.

<a id="print-and-right-shift"></a>

Usa la función integrada `print()` como sentencia con argumentos posicionales. Los valores admitidos son cadenas, enteros de ancho fijo conocidos y booleanos, además de `None` y literales de punto flotante (incluido un signo). La llamada evalúa sus argumentos de izquierda a derecha, los separa con un espacio y termina con un salto de línea. `print()` por sí solo escribe un salto de línea. `print("{}", 42)` imprime `{} 42`. Los argumentos con nombre como `sep` y `end`, el desempaquetado, usar el resultado como valor y los tipos de argumento no admitidos informan diagnósticos de código fuente.

Para `>>` y `>>=`, el valor y el recuento deben ser tipos enteros de ancho fijo conocidos estáticamente o booleanos. El desplazamiento usa 32 bits para valores estrechos y 64 bits para valores de 64 bits. Un recuento no negativo igual o superior a ese ancho produce `-1` para un valor negativo con signo y `0` en caso contrario. Un recuento negativo falla en tiempo de ejecución. Para la asignación compuesta, el receptor o destino indexado y el recuento se evalúan una sola vez cada uno. Estas reglas se aplican al Python transpilado. Las reglas de desplazamiento de VeroScript nativo no cambian.

## Comando de un solo archivo

Los valores predeterminados de campos en el cuerpo de clase aceptan literales escalares inmutables, expresiones constantes de literales puras admitidas y miembros conocidos de enumeraciones enteras. Se rechazan contenedores compartidos, objetos, referencias a nombres arbitrarios y llamadas a funciones. Inicializa los valores de instancia en un `__init__` explícito; para contenedores, crea primero una variable local tipada y luego asígnala al campo de instancia.

```powershell
python -m veroscript_python_transpiler input.py `
  -o input.vs `
  --source-map input.vs.map.json `
  --veroscript veroscript
```

El código fuente generado se valida con el compilador real de VeroScript de forma predeterminada. Usa `--no-validate` solo cuando una etapa de validación externa sea deliberadamente responsable del código fuente generado. No se reemplaza ninguna salida hasta que el análisis, la reducción y la validación final tengan éxito. `--timeout <seconds>` tiene un valor predeterminado de `120.0`, acota cada validación externa en lugar de la duración total del proyecto y debe ser finito y positivo; la biblioteca expone el mismo ajuste como `timeout_seconds` en ambos tipos de opciones del transpilador.

## Comando de proyecto

```powershell
python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . `
  --output-dir generated/veroscript `
  --veroscript veroscript
```

El modo proyecto resuelve las importaciones relativas suministradas, conserva la estructura de paquetes, emite importaciones explícitas de VeroScript y declaraciones exportadas, valida el grafo completo de módulos generados y escribe mapas de origen más `transpile.manifest.json` mediante escrituras preparadas con reversión de mejor esfuerzo. Las importaciones no resueltas y las declaraciones ambiguas entre módulos fallan antes de generar salida.

Se rechazan las importaciones de proyecto que renombran un módulo o declaración con `as`; usa los nombres originales. Las importaciones de metadatos como `import typing as t` siguen siendo compatibles.

## Límite de la biblioteca

La biblioteca expone `transpile`, `transpile_source`, `transpile_file` y `transpile_files`, con registros de resultado para archivos generados, mapas de origen y diagnósticos. La herramienta es un conversor de código fuente, no un tiempo de ejecución de Python: el código VeroScript generado aún debe verificarse y ejecutarse con la cadena de herramientas de VeroScript.

`len(str)` cuenta puntos de código Unicode, incluidos caracteres suplementarios y marcas combinadas, en lugar de bytes UTF-8. Las longitudes de literales de cadena no necesitan dependencia en tiempo de ejecución. Otros valores de cadena declarados utilizan un auxiliar lineal de búfer UTF-8 de Core e importan `string.vs` de la biblioteca estándar. Esto requiere tiempo O(n) y almacenamiento temporal O(n) en lugar de la búsqueda O(1) de longitud de cadena de Python; requiere el tiempo de ejecución de Core y actualmente es rechazado por Python AOT independiente. Los archivos `string.vs` generados o existentes no deben ocultar esa dependencia. Las longitudes de contenedores conservan sus operaciones directas de Core. Usa una variable local anotada si no puede establecerse el tipo de cadena o contenedor de una expresión.

Los enlaces de Python llamados `print`, `len`, `abs`, `min` o `max` se rechazan en las llamadas donde Core los interceptaría como funciones integradas; los métodos ordinarios y `str` declarado siguen siendo invocables. Los campos con solo anotación deben inicializarse explícitamente antes de leerse. La semántica de atributos faltantes y la asignación definitiva completa de Python quedan fuera de este subconjunto.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
