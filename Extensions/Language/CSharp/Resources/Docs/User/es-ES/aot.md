# C# AOT

`veroscript aot --target=csharp` convierte un programa VeroScript verificado en tiempo de compilación a código fuente C#. La aplicación generada puede compilarse normalmente o publicarse con .NET NativeAOT. No carga `VeroScriptInterop` en tiempo de ejecución y es independiente del SDK de integración administrado `VeroScriptCSharp`.

## Frontera de tiempo de ejecución

El proyecto generado está dirigido a .NET 8 o .NET 9. El host proporciona el SDK de .NET y elige en tiempo de compilación entre publicación dependiente del marco, autónoma o NativeAOT. El código fuente de VeroScript se comprueba como un único grafo de módulos antes de emitir el código fuente C#; el código generado no depende de una instalación de VeroScript después de la generación.

## Salida en un solo archivo

```powershell
veroscript aot --target=csharp app.vs -o Program.cs
```

Usa `-I`/`--import-path` para los módulos de aplicación que no se encuentren junto al archivo de entrada:

```powershell
veroscript aot --target=csharp -I modules app.vs -o Program.cs
```

La salida es un archivo de código fuente C#, no un ejecutable. Agrégalo a un proyecto de estilo SDK dirigido a `net8.0` o `net9.0` y luego compílalo o publícalo con `dotnet`. El archivo de salida solo se reemplaza cuando la generación finaliza correctamente.

## Paquete de código fuente

Para una salida determinista en varios archivos, usa `--output-dir` y `--bundle-name`:

```powershell
veroscript aot --target=csharp app.vs --output-dir generated --bundle-name App
dotnet publish generated/App.csproj -c Release -r win-x64 --self-contained true
```

El paquete contiene `App.runtime.g.cs`, `App.program.g.cs`, `App.entry.g.cs`, `App.csproj` y `App.manifest.json`. El manifiesto registra la lista de archivos generados y el orden de las unidades de compilación. Los archivos son unidades ordinarias de clases parciales; no se requiere inclusión textual ni dependencia de tiempo de ejecución durante la generación.

<a id="aot-project-inputs"></a>

### Entradas del host en proyectos generados

El `.csproj` generado utiliza `EnableDefaultCompileItems=false`: solo se compilan sus elementos `Compile` explícitos. Agrega las declaraciones administradas originales del host y el puente AOT generado como entradas adicionales del proyecto; colocar esos archivos junto al proyecto no los incluye automáticamente. La implementación de clase parcial del puente debe compilarse con el programa generado en el mismo ensamblado. Conserva todas las unidades de compilación generadas enumeradas en el manifiesto. El código fuente de registro en vivo para la VM es un artefacto de integración del SDK independiente.

La regeneración del paquete reemplaza el archivo de proyecto generado. Vuelve a aplicar tus elementos `Compile` adicionales tras la regeneración, o incluye las unidades generadas y las entradas del host desde un proyecto propiedad de la aplicación. Consulta el [tutorial de enlaces](../../../../../../../Resources/Docs/Tutorials/es-ES/csharp/01-csharp-source-tools.md) para ver rutas concretas y la secuencia de compilación.

## Límite admitido y exclusiones deliberadas

El backend admite valores escalares y cadenas, `pair` mutable, `auto`, arreglos dinámicos, mapas, mapas ordenados, multimapas, multimapas ordenados, conjuntos, multiconjuntos, multiconjuntos ordenados, colas, colas de prioridad, pilas, colas dobles, funciones libres, genéricos abiertos sin restricciones, valores predeterminados, parámetros variádicos, sobrecargas, parámetros `ref` escribibles, sintaxis de llamada de extensión, espacios de nombres, `using namespace`, enumeraciones, variables globales, importaciones, flujo de control estructurado, `switch`, etiquetas y saltos, `throw` de valores de script, `try`/`catch`/`finally` tipados/por referencia/generales, aritmética comprobada, mapeo de líneas de código fuente y los módulos de código fuente de algoritmos, numéricos y aleatorios deterministas. También se admiten valores de función y llamadas indirectas, lambdas de expresión y de bloque, capturas por valor/por referencia/mixtas, parámetros invocables `ref`/`in`, delegados que devuelven referencias, clases de script y estructuras de valor, campos, constructores, métodos de instancia/estáticos/virtuales, herencia simple de clases, tipos de objeto genéricos sin restricciones, devoluciones por referencia y alias de referencia locales.

Esto incluye literales `char` con signo de 8 bits, grupos de declaraciones locales del mismo tipo, `do`/`while` y listas de expresiones de inicialización o paso en `for` clásicos. Las cadenas ordinarias y literales sin procesar conservan su secuencia exacta de bytes de VeroScript, incluidos los bytes aislados introducidos mediante `\xNN`; los escalares de salto de línea Unicode se emiten como secuencias de escape para que no puedan invalidar los literales C# generados ni los comentarios de ubicación de origen.

Los parámetros de tipo genérico y las variables locales que ocultan léxicamente, campos, enlaces de bucles/catch y parámetros de lambda reciben nombres higiénicos de C#. Un inicializador se emite contra el entorno de VeroScript anterior antes de que su nuevo enlace sea visible, incluso en casos donde C# lo vincularía consigo mismo o rechazaría el anidamiento.

En una lista de inicializadores de campos de constructor dentro de un tipo genérico abierto, el destino C# admite la inicialización directa de `T` a `T`. Construir un parámetro de tipo de campo sin restricciones con cero o varios argumentos se rechaza durante la emisión AOT; usa un tipo de campo concreto o construye el valor antes de pasarlo como `T`.

Las clases del host, estructuras, enumeraciones, constructores, métodos, campos/propiedades, constantes estáticas, valores escalares/cadena/enumeración/host, `ref`/`in`/`out` y contenedores administrados primitivos directamente compatibles de Binding Catalog v1 pueden reducirse mediante `--binding-catalog` y el puente AOT generado. El puente usa llamadas administradas directas y no requiere reflexión en tiempo de ejecución. Los miembros de instancia mutables de estructuras y los destinos `ref` escribibles no válidos se rechazan en lugar de emitirse con semántica con pérdida.

Los parámetros y tipos de retorno de las lambdas pueden ser explícitos o inferidos a partir de un destino `fn(...) -> T`. Las fábricas de captura preservan las instantáneas `[=]` de VeroScript; las capturas `[&]` y `&name` explícitas usan celdas de clausura administradas. Cuando una lambda utiliza un miembro de instancia, un `this` de clase capturado retiene al receptor y ve cambios posteriores en los campos, mientras que un `this` de estructura capturado es una instantánea por valor. Las lambdas anidadas conservan el receptor ya capturado. Una lambda sin capturas no puede usar `this`. Las formas de delegado no admitidas reciben declaraciones de delegado generadas cuando aún pueden representarse dentro del contrato AOT.

Estas restricciones son deliberadas: el emisor notifica un diagnóstico en lugar de cambiar silenciosamente la semántica.

## Exclusiones deliberadas

Se rechazan las interfaces y su implementación, la herencia múltiple de clases concretas, la herencia no pública o de estructuras, los destructores deterministas, las declaraciones `friend` y de miembros `using`, los parámetros de tipo genérico con restricciones o valores predeterminados, las sobrecargas de miembros que solo difieren por la constancia del método o la dirección de referencia escribible frente a solo lectura, los cuerpos precompilados, la desestructuración de mapas, `foreach` por referencia, los arreglos nativos de tamaño fijo, los operadores/indexadores del host, los miembros genéricos del host, el incremento/decremento en propiedades del host y los contenedores del host que requieran conversión de elementos. El incremento/decremento postfijo se limita a variables locales o globales. Se rechazan los l-values compuestos con efectos secundarios y las asignaciones compuestas sobre propiedades del host con receptores no locales. Los nombres de tipo aplanados duplicados entre módulos deben renombrarse.

`concurrent.vs`, `channel<T>` sin procesar, `task<T>` y `task_group<T>` no son compatibles con C# AOT. Usa el [SDK de C#](index.md) con la VM nativa cuando el programa requiera la biblioteca estándar de concurrencia.

## Elección entre C# AOT o el SDK de C#

Usa C# AOT cuando el artefacto de entrega sea un proyecto C# generado o un ejecutable NativeAOT. Usa el [SDK de C#](index.md) cuando el host necesite la VM nativa, concurrencia en tiempo de ejecución, carga dinámica, enlaces del host, reflexión, interceptación, callbacks de mutación, paquetes o diagnósticos del JIT.

Para declaraciones de C#, usa el [frontend de C#](frontend.md) y [C# BindGen](bindgen.md) para producir el catálogo y, cuando sea necesario, el puente AOT sin reflexión consumido por este backend.

Las conversiones de punto flotante a entero en C# AOT truncan hacia cero y comprueban el valor binario frente al rango de destino antes de convertir. Conservan los valores enteros de 64 bits representables sin redondeo decimal. Los destinos sin signo rechazan entradas negativas, incluidas fracciones negativas; NaN, infinito y valores fuera de rango fallan.

<a id="aot-floating-conversions"></a>

C# AOT conserva la conversión del núcleo a través de `double` al convertir enteros a `float`, incluida la aritmética mixta y las asignaciones compuestas. Las comparaciones flotantes mixtas usan operandos `double`; el resto flotante lanza el error del núcleo indicando que el módulo solo está definido para enteros.

## Soporte de memoria en tiempo de ejecución

Actualmente, AOT independiente no admite consultas, búferes, vistas ni tipos de `std::memory`. Las llamadas reales o el uso de estos tipos producen un error explícito de generación; importar `memory.vs` o `core.vs` sin usarlos sigue siendo compatible.

[SDK de tiempo de ejecución](index.md)

## Preparación de declaraciones y límites de captura

La generación de C# usa la preparación de declaraciones de Core, incluidas las definiciones fuera de línea y los métodos generados. Los hosts nativos pueden proporcionar procesadores de anotaciones mediante `FCodegenOptions.AnnotationProcessing` al usar `FCSharpCodegenBackend`; el código del procesador debe permanecer válido durante la generación.

Los enlaces capturados por valor son de solo lectura de forma predeterminada. Una lambda `mutable` conserva los cambios en sus capturas propias entre llamadas; los valores de función copiados comparten el entorno, mientras que evaluaciones separadas crean entornos independientes. Las capturas de inicializador por valor se evalúan una sola vez, de izquierda a derecha, en el ámbito contenedor. Capturar un enlace `const` por su nombre ordinario preserva su estado de solo lectura. Las variables locales `static` escalares se inicializan en el primer uso y comparten almacenamiento por declaración, incluso entre clausuras de la misma expresión lambda; las instanciaciones genéricas y las invocaciones de entrada generadas tienen estado independiente. Una inicialización fallida puede reintentarse y la inicialización recursiva falla. Las capturas por referencia inicializadas, las variables locales estáticas no escalares y el acceso a una variable local estática de una función contenedora desde una lambda anidada requieren la ruta del tiempo de ejecución de Core y son rechazados por la generación C# independiente.

C# AOT independiente admite consultas de capacidades de consola, dimensiones, color, cursor y operaciones de borrado. La salida redirigida informa ausencia de controles y no emite secuencias de escape. La frontera de entrada restaura los atributos originales de la consola de Windows y el estado del cursor; otros terminales restablecen el estilo y muestran el cursor tras cambios de estilo o visibilidad, incluso en caso de fallo del script.

C# AOT comparte un único tipo de delegado generado para alias primitivos equivalentes en firmas invocables, incluidos parámetros/retornos por referencia y contenedores de valores anidados. `long`/`int64` y `unsigned long`/`uint64` siguen siendo equivalentes; el signo, el ancho, la identidad nominal de objeto y los calificadores `ref`/`const ref` siguen siendo distintos.

## Plantillas `pair` de usuario

Los tipos `pair<T, U>` definidos por el usuario utilizan campos y métodos genéricos ordinarios. Cuando esta plantilla de dos parámetros reemplaza al tipo integrado flexible, AOT independiente rechaza `entries()` de mapas y la iteración de pares clave/valor; usa el backend VM para estas operaciones. La iteración de valores de mapa de un tipo `pair` de usuario sigue siendo compatible.

La generación de archivos con opciones (`FCSharpCodegenBackend.EmitFromFile` y `EmitCSharpSourceBundleFromFile`) carga la entrada y las importaciones mediante el cargador de módulos de Core. Los entornos de módulos inmutables y `SourceOverlays` también se aplican a rutas de entrada virtuales. La salida independiente rechaza contratos de paquetes nativos que requieran un adaptador de tiempo de ejecución de destino.

La sobrecarga con opciones `EmitCSharpSourceBundleFromProgram` también utiliza el catálogo de enlaces publicado del entorno de módulos y rechaza catálogos explícitos en conflicto.

La entrada generada inicializa los datos estáticos del script y las variables globales en el orden registrado por el compilador, dentro de la frontera de errores de ejecución antes de `main`. Las excepciones de inicializadores y `exit` utilizan el mismo manejo que la ejecución de entrada. Las lecturas anticipadas o referencias a almacenamiento que no sea `int` antes de la inicialización requieren el tiempo de ejecución de Core: su valor cero sin procesar no puede representarse fielmente mediante campos C# tipados. La comprobación de arranque sigue llamadas conocidas estáticamente y enlaces invocables directos. Los destinos invocables de arranque no resueltos mientras dicho almacenamiento permanece sin inicializar son rechazados; crear únicamente un invocable diferido sigue siendo compatible. Las escrituras lineales antes de una lectura anticipada y las lecturas adelantadas en cero de `int` ordinarios siguen siendo compatibles.

Una vez que la compilación de Core tiene éxito, los grafos excesivamente profundos de llamadas a funciones de arranque e inicializadores de tipos se rechazan con un diagnóstico que exige el tiempo de ejecución de Core. Esto acota la pila nativa de inspección del generador; la recursión ordinaria y las llamadas secuenciales de arranque siguen siendo compatibles.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
