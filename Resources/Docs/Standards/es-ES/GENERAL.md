# Normas generales de código

Ámbito de aplicación: [desarrollo y contribución al proyecto VeroScript](README.md).

Este documento recoge únicamente las reglas comunes a todos los lenguajes. La sangría específica de cada lenguaje, las llaves, la disposición de tipos y los detalles sintácticos se rigen por la norma correspondiente.

## Estructura y jerarquía

- El código se divide en bloques por responsabilidad; cada bloque debe expresar un único concepto fácil de nombrar, como interfaces heredadas, tipos internos, métodos públicos, métodos auxiliares privados o datos miembro.
- Separa los bloques con una línea en blanco. No utilices líneas en blanco consecutivas, separadores largos ni encabezados de región sin sentido en lugar de una estructura clara.
- Los ámbitos anidados, espacios de nombres, tipos, métodos, condicionales y bucles deben reflejar la jerarquía real; no se debe perder claridad jerárquica por comprimir líneas.
- Si una regla no está definida, elige preferentemente la convención consistente más cercana en el código existente en lugar de introducir un nuevo estilo en un cambio.

## Sangría

- El código fuente propio mantenido a mano, las pruebas, los ejemplos y los scripts de compilación/herramientas utilizan de forma uniforme un carácter Tab real por cada nivel lógico, con un ancho de visualización predeterminado de cuatro columnas; no se deben usar solo espacios para la sangría de niveles.
- Tab expresa el nivel lógico; cuando una línea de continuación necesite alineación por columnas, pueden usarse espacios de alineación donde la sintaxis del lenguaje lo permita, sin mezclar ambos como sangría de bloque.
- Los requisitos sintácticos del lenguaje o formato de archivo tienen prioridad. [La sangría jerárquica de YAML debe usar espacios](https://yaml.org/spec/1.2.2/#61-indentation-spaces), lo cual es una excepción explícita a esta regla; para las reglas de análisis de Python, consulta [PYTHON.md](PYTHON.md).
- Conserva la estructura documental de Markdown e indenta el interior de los bloques de código según la norma del lenguaje correspondiente. Las cadenas de texto, entradas de prueba, originales de terceros y resultados generados no se convierten mecánicamente; el formato del código generado se ajusta en su plantilla cuando proceda.

## Saltos de línea de archivo

- Los archivos de texto propios de este repositorio utilizan de forma uniforme LF (`\n`), incluidos el código fuente, el código de pruebas, los ejemplos, la documentación, la configuración y los scripts de compilación/herramientas; Windows, Linux y macOS aplican la misma regla al extraer y editar. La regla de sangría con Tab permanece sin cambios.
- `.editorconfig` y `.gitattributes` deben mantenerse coherentes; las herramientas de generación que mantienen archivos de este repositorio deben usar LF explícitamente. Solo se convierten los terminadores de línea reales, conservando la codificación y el BOM; en particular, se conserva el BOM UTF-8 requerido por Windows PowerShell 5.1. No se reescriben los escapes `\r\n` dentro de cadenas, separadores de protocolo, entradas de usuario ni datos literales, ni se reduce la compatibilidad del lenguaje y las herramientas con entradas CRLF.
- Los originales de terceros, los archivos de licencia o herramientas de compilación importados externamente, los recursos binarios y los datos de prueba sensibles a bytes no se someten a conversión mecánica y conservan su contenido y su estrategia de saltos de línea propia o existente en Git; la navegación y notas de licencias escritas por el proyecto sí usan LF. No se omite código de prueba ordinario solo porque el directorio contenga `Tests`.
- Los scripts de inicio de Windows `.bat` y `.cmd` usan CRLF. Otros literales multilínea o datos de prueba que dependan de valores físicos de salto de línea deben conservar sus bytes por ruta concreta y declarar una excepción justificada en la configuración de Git y del editor; la excepción se elimina tras verificar que ya no dependen del salto original. No se debe alterar la entrada de prueba, el contenido de salida ni el comportamiento en ejecución para cumplir la regla LF.

## Nomenclatura

- Los nombres deben describir la responsabilidad, el estado o el valor del objeto; no utilices nombres temporales o de fase como `New`, `Old`, `Temp`, `Final` o `v2`.
- Un mismo concepto dentro del mismo módulo debe tener una única denominación estable; los nombres de protocolo que cruzan fronteras de lenguaje conservan su ortografía contractual.
- Los nombres booleanos deben expresar semántica afirmativa para que las condiciones se lean de forma directa.
- Las abreviaturas nuevas deben ser fáciles de entender en el contexto local; las abreviaturas públicas existentes conservan sus mayúsculas y ortografía.

## Comentarios

- Todos los comentarios en el código fuente propio mantenido a mano deben estar en inglés, incluidos comentarios de una línea, de bloque, de documentación y de región. Los originales de protocolos externos, licencias de terceros o contenido autogenerado no se traducen según esta regla.
- Los comentarios explican el **porqué**, invariantes, límites, propiedad, requisitos de hilos, compatibilidad o decisiones no evidentes; no parafrasean código obvio.
- Proporciona comentarios necesarios en tipos, métodos miembro y variables miembro según necesidad. Prioriza superficies públicas, estados complejos, propiedad de recursos e interfaces propensas a mal uso; no escribas comentarios redundantes en miembros simples cuyo nombre ya lo explica todo.
- Usa la sintaxis idiomática de comentario de una línea de cada lenguaje (por ejemplo, `//` en lenguajes de la familia C o `#` en Python). Para explicaciones continuas, semántica de parámetros/retorno o documentación formateada, usa el comentario de documentación idiomático del lenguaje.
- Los comentarios de bloque multilínea se usan solo para explicaciones que deben leerse en conjunto, licencias o texto incrustado; no los uses para envolver código ordinario.
- Mantén los comentarios junto al código que describen; actualiza o elimina los comentarios obsoletos cuando cambie el código.

## Encabezado de derechos de autor

La siguiente plantilla se utiliza únicamente para el código de este proyecto con la titularidad correspondiente según el archivo `LICENSE` de la raíz; los proyectos externos deben escribir su propia declaración con su titular real. Al copiar o distribuir código de este proyecto, deben conservarse los avisos de derechos de autor y el texto de licencia existentes conforme a la licencia aplicable.

- El código fuente propio mantenido manualmente y bajo Licencia MIT —incluidos tests, ejemplos y scripts de compilación/herramientas— utiliza de forma uniforme la siguiente declaración SPDX de dos líneas. Los archivos nuevos deben incluirla; los encabezados propios antiguos se reemplazan por este formato durante migraciones o modificaciones relacionadas.
- Antes de usar la plantilla, sustituye `<copyright-holder>` por el nombre exacto del titular indicado en `LICENSE` de la raíz; no incluyas años ni URL en el encabezado. El orden de las dos líneas es fijo y los nombres de campo, el titular y el identificador de licencia no se traducen.
- Lenguajes de la familia C, C#, VeroScript, TypeScript/JavaScript, Java y Kotlin usan `//`:

```cpp
// SPDX-FileCopyrightText: <copyright-holder>
// SPDX-License-Identifier: MIT
```

- Python, CMake, PowerShell y scripts de Shell usan `#`:

```python
# SPDX-FileCopyrightText: <copyright-holder>
# SPDX-License-Identifier: MIT
```

- Los archivos XML, XAML y Avalonia `.axaml` usan dos líneas de comentarios XML:

```xml
<!-- SPDX-FileCopyrightText: <copyright-holder> -->
<!-- SPDX-License-Identifier: MIT -->
```

- La declaración va antes de la primera línea normal de código fuente, seguida de una línea en blanco. Las directivas con requisito de posición (shebang, declaración de codificación, `#requires` de PowerShell, declaración XML, etc.) permanecen antes, seguidas inmediatamente por estas dos líneas.
- El código fuente y las declaraciones de tipos generados emiten la declaración desde su plantilla correspondiente cuando proceda; no edites manualmente archivos generados para cumplir el formato del encabezado.
- El código de terceros o importado externamente conserva sus declaraciones originales de derechos de autor y licencia, sin reemplazarlas por el nombre de este proyecto ni por el identificador MIT.
- No se exige añadir encabezados de código archivo por archivo a documentos Markdown, configuraciones JSON/YAML, imágenes u otros recursos.
- El encabezado SPDX de dos líneas no sustituye el texto completo de la licencia. El archivo `LICENSE` de la raíz conserva el año de copyright, el texto íntegro de MIT y el titular original; las distribuciones conservan los avisos completos de derechos de autor y licencia según exija la licencia.

## Saltos de línea y legibilidad

- Los saltos de línea deben servir a la jerarquía semántica, la agrupación de parámetros y la dirección de lectura, no a rellenar mecánicamente un ancho de línea.
- Cuando parámetros, parámetros de plantilla, inicializadores o condiciones sean demasiado largos, divide por unidades lógicas dejando claro que la continuación pertenece a la misma expresión.
- No es obligatorio insertar una línea en blanco tras cada llave de apertura o antes de cada llave de cierre; depende del primer y último bloque lógico.
- Una línea expresa una única intención principal. Si se permiten excepciones como guardas simples, funciones vacías o abreviaturas idiomáticas del lenguaje, se rigen por lo especificado expresamente en la norma de cada lenguaje; si no está especificado, no se usan abreviaturas.
- Cuando el lenguaje admita esa sintaxis, `else`, `else if` (`elseif` en PowerShell), `catch`, `finally` y el `while` final de `do…while` deben ir en una nueva línea alineada con la llave de cierre del bloque anterior; no se permite `} else` en la misma línea.
  Si la cláusula tiene bloque, su llave de apertura también debe ir en su propia línea alineada con la cláusula, con las sentencias internas y la llave de cierre en líneas separadas.
  No reescribas cadenas, entradas de prueba ni originales de terceros para cumplir mecánicamente el formato; los saltos de línea en macros deben preservar la semántica de continuación.

- Los formateadores, las plantillas generadoras de código fuente y los ejemplos de la documentación actual también deben seguir esta disposición de cláusulas; las entradas de prueba conservan su propósito original de cobertura.

```cpp
if (bPrimary)
{
	HandlePrimary();
}
else
{
	HandleFallback();
}
```

## Principios de modificación

- Modifica únicamente lo necesario para la tarea actual; no elimines, sobrescribas ni reordenes cambios no relacionados del usuario.
- Cuando cambie el comportamiento, una interfaz pública, un formato de serialización o una frontera entre lenguajes, actualiza en sincronía declaraciones, implementaciones, llamadores y pruebas.
- Los casos que requieran rechazo, recuperación o degradación deben ser observables para quien llama; nunca disfraces un fallo como éxito.
- La entrada externa, las rutas de archivo, los parámetros de proceso y el ciclo de vida de los recursos deben validarse y limpiarse en su frontera correspondiente.

## Editores y plataformas de integración

Core gestiona la semántica del lenguaje, los servicios de ejecución y los contratos comunes de VM/JIT. El bucle intérprete de bytecode reside en `Modules/Execution/VeroScriptBytecodeVm`; la compilación JIT concreta, la IR, la emisión nativa y las dependencias de backends de terceros residen en `Modules/Execution`. Los backends utilizan los contratos públicos y mantienen la propiedad del módulo durante la vida de las instancias, hilos de trabajo y código retenido. La selección dinámica valida primero la ABI antes de invocar la fábrica; si falla, conserva el backend anterior y no permite cambiar el backend ni modificar su configuración durante la ejecución.

Los clientes de editor gestionan la configuración y la presentación de protocolos. Las adaptaciones Mobile/Android/iOS utilizan la ABI pública de C, suministran recursos explícitamente y registran la aceptación real por plataforma. Deben respetarse la propiedad del hilo creador, la vida útil de los callbacks y los contratos de cancelación/reinicio; las cuotas no deben describirse como un aislamiento completo (sandbox). La nomenclatura y estructura en Kotlin/Java siguen las convenciones del módulo, con sangría conforme a este documento; Objective-C/Objective-C++ siguen las convenciones de propiedad de la plataforma y las reglas de frontera nativa. Los identificadores de protocolo se mantienen estables.

`User` está orientado a tareas, comportamiento observable y uso de la API pública; `Developer` está orientado a arquitectura del código fuente, compilación, puertas de pruebas y publicación; los registros históricos de versiones y de aceptación de entornos permanecen en el control de versiones o en evidencias ignoradas, y no forman parte de la documentación publicada. Los cambios de interfaz sincronizan la documentación vigente de los idiomas registrados; la validación de interfaz y los diagnósticos se traducen en su catálogo correspondiente conservando ID, claves de opción y marcadores de posición. Comprueba los enlaces del código fuente y la publicación de `All`/`User`; las pruebas de plataforma o IDE omitidas no respaldan la certificación de una publicación.
