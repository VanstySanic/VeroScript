# AOT de C++

El backend AOT traduce VeroScript a código fuente C++17 para una compilación nativa. Es
adecuado para despliegues que no necesitan carga dinámica de scripts en tiempo de ejecución
y desean que el compilador del host produzca el ejecutable o la biblioteca final.

## Generación desde línea de comandos

```powershell
veroscript aot script.vs -o generated.cpp
```

La salida es una unidad de traducción de C++, no un ejecutable enlazado. Incluye el
código de soporte de compatibilidad necesario. Compílala y enlázala con una cadena de herramientas
C++17 compatible y las bibliotecas del sistema requeridas. Los bindings de host también requieren
las implementaciones de host correspondientes.

## API programática

`VeroScriptCppAot` expone dos niveles de generación:

- `EmitCppFromSource` y `EmitCppFromFile` generan una cadena de código fuente C++ o
  escriben un archivo de salida. La escritura de archivo es transaccional y las rutas de origen
  y salida deben ser distintas.
- `EmitCppFromProgram` emite a partir de un `FProgram` ya compilado.
- `EmitCppSourceBundleFromProgram` emite un `FCppAotSourceBundle` que contiene
  `Files` y `ManifestJson`.
- `BuildCppSourceBundle` reconstruye un paquete a partir de código fuente C++ generado.
- `FCppCodegenBackend` expone el backend estándar de generación de código llamado
  `cpp` con la extensión `.cpp`.

Los nombres de paquete aceptan letras ASCII, dígitos, `_` y `-`. Los nombres de dispositivo de Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`) se rechazan sin distinguir mayúsculas ni minúsculas en todas las plataformas, de modo que todos los archivos generados sigan siendo portables. Nombres como `CON_model` y `COM10` siguen siendo válidos.

Las APIs de código fuente aceptan rutas de importación, definiciones, nombres de tipos de host conocidos, rutas de importación
implícitas y las políticas de importaciones circulares y acceso a nivel de proyecto. La API de programa
es adecuada cuando el host ya controla la compilación y desea reutilizar
el programa validado.

Un entorno sin catálogo de bindings puede seguir usando bindings de host explícitos mediante `FCodegenOptions::Bindings`. La preparación y la verificación utilizan el mismo catálogo; el proyecto de destino debe implementar las declaraciones de funciones libres generadas. El AOT independiente sigue rechazando los programas que requieren contratos de paquetes nativos en tiempo de ejecución.

## Paquetes de código fuente

Un `FCppAotSourceBundle` es una distribución de código fuente determinista. Su archivo `.cpp`
de entrada reconstruye una única unidad de traducción a partir de fragmentos `.generated.inl` del entorno de ejecución y del programa; el manifiesto declara el estándar C++ mínimo y
el requisito de biblioteca de hilos. No compiles los fragmentos como unidades de
traducción separadas ni trates el paquete como un conjunto de módulos enlazables de forma independiente.

La disposición en una sola unidad de traducción preserva la instanciación de plantillas, el enlazado
interno y el orden de inicialización global. Un paquete resulta útil para sistemas de compilación
que requieren los archivos generados y los metadatos como un único artefacto atómico.

Las variables globales de nivel superior y los campos estáticos de clase conservan en el C++ generado el aislamiento por worker de VeroScript. El almacenamiento global se emite tras descriptores de acceso con
estado `thread_local` local a la función. El primer acceso en un worker inicializa
las globales en el orden de declaración del script; el punto de entrada generado establece ese
estado antes de llamar a `main`. Un worker que acceda a una global más tarde recibe su
propio estado inicializado, por lo que el código del host debe seguir sincronizando el estado compartido
explícitamente mediante los límites de concurrencia y bindings documentados.

Cuando una lambda dentro de una función miembro utiliza el receptor, el C++ generado preserva
la semántica del lenguaje: un receptor de clase se retiene como un objeto compartido y
continúa observando mutaciones de campos, mientras que un receptor de estructura se captura como una
instantánea por valor. Las lambdas anidadas conservan el receptor ya capturado. Una
lambda sin capturas no puede usar `this`, y una lambda que capture un receptor de clase
desde un destructor se rechaza porque el receptor ya está entrando en
destrucción.

El emisor puede usar almacenamiento automático para una variable local de clase cuando el análisis demuestra
que el objeto no puede escapar de su ámbito léxico. Un objeto devuelto, una referencia
a un miembro del objeto o una clausura que escapa mantienen en su lugar propiedad compartida.
Se trata de una optimización del almacenamiento generado; no modifica la identidad de la clase,
el comportamiento del destructor ni las reglas de tiempo de vida del lenguaje.

## Alcance admitido y límites

El backend cubre la superficie pública del lenguaje, incluidas clases, estructuras,
interfaces, herencia, despacho virtual, funciones y tipos genéricos,
restricciones de interfaz, contenedores, sobrecargas, parámetros por defecto y variádicos,
parámetros por referencia, lambdas, enumeraciones, operadores, `nullptr`, `switch`,
`foreach`, etiquetas, saltos y las bibliotecas documentadas de cadenas, matemáticas, archivos y rutas.

Los operadores escalares numéricos `++` y `--` evalúan su destino una sola vez, mantienen vivos los propietarios temporales durante la operación y preservan la promoción de la VM, el estrechamiento comprobado y el comportamiento de desbordamiento. Los operadores `++` y `--` sobrecargados en tipos de usuario no se admiten actualmente; utiliza un método de actualización explícito para esos tipos.

En una lista de inicialización de campos de constructor dentro de un tipo genérico abierto, el destino
C++ admite la inicialización directa de `T` a `T`. Construir un parámetro de tipo de campo
sin restricciones con cero o varios argumentos se rechaza durante la emisión
AOT; usa un tipo de campo concreto o construye el valor antes de pasarlo como
`T`.

La VM y AOT comparten las reglas del lenguaje fuente, pero no todos los límites de ejecución.
La VM se adapta mejor a la carga dinámica, la depuración y la recarga en caliente. AOT
utiliza los hilos del host para la concurrencia generada; valida los bindings de host, el tiempo de vida de los callbacks,
la sincronización y los servicios de ejecución específicos del despliegue en el
proyecto de destino.

## Cobertura sintáctica actual

El AOT de C++ también emite literales `char` con signo de 8 bits, grupos de declaraciones locales del mismo tipo, `do`/`while` y listas de expresiones de inicialización o paso en bucles `for` clásicos.
Preserva el sombreado léxico: cada inicializador de declaración se evalúa en
el entorno de VeroScript precedente antes de que el nuevo enlace sea visible.
El C++ generado puede usar temporales de higiene o nombres locales distintos para mantener
intacta esa regla del lenguaje fuente; esos nombres de implementación no forman parte de la ABI de AOT
ni constituyen un cambio de comportamiento a nivel de código fuente.

## Soporte de memoria en tiempo de ejecución

El AOT independiente actualmente no admite consultas, búferes, vistas ni tipos de `std::memory`. Las llamadas reales o el uso de estos tipos producen un error explícito de generación; importar `memory.vs` o `core.vs` sin utilizarlos sigue siendo compatible.

[SDK de ejecución](index.md)

## Retornos por referencia y tiempo de vida de evaluación

<a id="reference-return-lifetime"></a>

Cuando una llamada que devuelve una referencia se lee como valor, AOT copia ese valor antes de liberar el receptor guardado, incluidas las llamadas sin argumentos. El enlace por referencia se mantiene separado de la conversión de valores y de la deducción genérica. Las referencias numéricas utilizan las mismas comprobaciones de promoción, estrechamiento y desbordamiento que los valores ordinarios. La asignación a través de un método que devuelve una referencia evalúa el receptor y los argumentos, invoca el método una vez y después evalúa el lado derecho.

Un alias local puede retener el almacenamiento del receptor para un acceso directo a un campo de clase o para un método resuelto no sobrescribible que devuelve directamente su propio campo no estático y no de referencia. El receptor, sus clases base, sus campos y los tipos derivados conocidos no deben requerir limpieza de script ni poseer recursos opacos. Reenlazar el receptor original no invalida dicho alias. Las referencias a almacenamiento global ordinario y a receptores de estructura directos siguen siendo compatibles.

Retener el almacenamiento de campos en la VM no pospone la destrucción del script. Por lo tanto, AOT rechaza explícitamente estas rutas de referencia de clase cuando se requiere limpieza gestionada. Devolver un alias retenido localmente, un origen de referencia no demostrado o una referencia que escapa de un almacenamiento invocable retenido también requiere el backend VM; el generador informa del caso no admitido.

Los alias indexados persistentes y los retornos de referencia indexados requieren rutas de almacenamiento gestionado. Las referencias persistentes obtenidas de receptores de valor temporales también requieren propietarios gestionados. AOT rechaza explícitamente estos casos; utiliza el backend VM.

Los campos implícitos de estructura, incluidos los campos genéricos y los elementos de arrays fijos inicializados por defecto, utilizan la selección normal del constructor por defecto y ejecutan el cuerpo del constructor seleccionado. Los inicializadores de campo explícitos construyen sus valores directamente sin construirlos primero por defecto.

## Procesamiento de compilación y metadatos de código fuente

`FCodegenOptions::CompileProcessing` configura los procesadores de código fuente y declaraciones. La preparación preserva cada instancia de procesador entre fases, y los programas preparados se emiten sin volver a ejecutar sus procesadores. Los metadatos de código fuente en tiempo de compilación y las declaraciones generadas pueden alimentar el AOT de C++. Las consultas de metadatos de código fuente en tiempo de ejecución (anotaciones, comentarios, nodos de declaración/código fuente y definiciones de anotaciones) requieren la VM; la emisión C++ independiente informa de un error explícito.

## Extensiones de compilación en script y superposiciones de código fuente

`FCppCodegenBackend` reenvía `FCodegenOptions::ScriptCompileExtensions`, `SourceOverlays` y `StdlibSearchPaths` al cargador del núcleo. `EmitFromFile` utiliza la misma resolución de superposición de entrada que Core/Session, incluidas las entradas suministradas íntegramente en memoria; una ruta vacía se rechaza. `EmitFromSource` utiliza su argumento explícito de código fuente para la entrada y las superposiciones para las dependencias.

Los scripts de compilador se ejecutan únicamente durante la generación. El C++ de negocio emitido no retiene su VM ni requiere bindings exclusivos de compilador en tiempo de ejecución. Los bindings de host de negocio siguen requiriendo sus implementaciones de destino. Configura los bindings exclusivos de compilador, los controles, los límites y las dependencias según se describe en [Integración](embedding.md); las consultas de metadatos de código fuente en tiempo de ejecución siguen requiriendo la VM.

## Plantillas `pair` de usuario

Los tipos `pair<T, U>` definidos por el usuario utilizan campos y métodos genéricos ordinarios. Cuando esta plantilla de dos parámetros reemplaza al tipo integrado flexible, el AOT independiente rechaza `entries()` de mapas y la iteración de pares clave/valor; utiliza el backend VM para estas operaciones. Iterar los valores de un mapa de un tipo `pair` de usuario sigue siendo compatible.

<a id="cleanup-container-operations"></a>

El AOT de C++ independiente rechaza `array<T>.remove` / `remove_at` y la asignación indexada en `map<K,T>` / `ordered_map<K,T>` cuando la estructura `T` requiere limpieza de script, incluida la limpieza perteneciente a sus campos o bases. Estas restricciones se aplican a las operaciones enumeradas; VM, Mixed y JIT las admiten por completo.

El AOT de C++ independiente admite retener o publicar el `this` de una clase durante una construcción satisfactoria. Si la construcción falla mientras otra referencia sigue reteniendo al receptor, el programa generado informa de un error fatal en lugar de reanudar mediante un `catch` de script con limpieza diferida de subobjetos. Utiliza el backend VM o Core AOT cuando este caso requiera recuperación gestionada. Las referencias temporales liberadas durante el desenrollado no activan esta restricción.

<a id="standalone-file-io"></a>

Las operaciones de archivo admitidas en el AOT de C++ independiente aceptan rutas UTF-8 y rechazan NUL incrustados. En Windows, las rutas absolutas largas, incluidas las rutas UNC completas, reciben el manejo nativo de rutas largas; las rutas relativas permanecen relativas y no reciben automáticamente un prefijo de ruta extendida. Siguen aplicándose los límites del sistema de archivos, los permisos y el sistema operativo. Esto es independiente de las reglas léxicas de consulta de rutas en [la referencia fundamental](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/foundation.md).

Los argumentos de referencia indexados también requieren identidad de elemento gestionada por Core. El AOT de código fuente C++ independiente los rechaza en lugar de reenlazar una referencia a un almacenamiento de reemplazo o aceptar un elemento ausente tras ejecutarse argumentos posteriores. Utiliza Core AOT, VM, Mixed o JIT para estas llamadas; las lecturas y asignaciones indexadas ordinarias siguen siendo compatibles.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
