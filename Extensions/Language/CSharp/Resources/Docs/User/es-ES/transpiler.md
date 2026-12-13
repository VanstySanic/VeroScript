# Transpilador de C#

`VeroScriptCSharpTranspiler` convierte un subconjunto estricto y analizable estáticamente de C# 12 a código fuente VeroScript. Utiliza información semántica de Roslyn junto con `VeroScriptCSharpFrontend`; no realiza reemplazo textual de tokens. El transpilador es una herramienta de conversión de código fuente, independiente del SDK de tiempo de ejecución de C#, de BindGen y del backend AOT de VeroScript a C#.

## Conversión de un solo archivo

```powershell
veroscript-csharp-transpiler Program.cs -o Program.vs `
	--source-map Program.vs.map.json `
	--veroscript veroscript
```

`--veroscript` selecciona el ejecutable de VeroScript o la raíz del SDK utilizada para validar el código fuente generado. La validación está habilitada de forma predeterminada. El comando escribe el archivo VeroScript y el mapa de origen únicamente después de que el análisis, la reducción, la validación y la preparación de la salida tengan éxito; una conversión fallida no reemplaza una salida existente.

La API pública de la biblioteca proporciona `CSharpTranspiler.TranspileSource` y `CSharpTranspiler.TranspileFile`. Los resultados contienen el código fuente generado, el JSON del mapa de origen y valores `CSharpDiagnostic`. `CSharpTranspileOptions` controla la validación, el validador, la ruta generada, el tiempo de espera y las opciones de análisis de C#.

## Conversión de proyecto

```powershell
veroscript-csharp-transpiler Models/User.cs Services/UserService.cs `
	--project-root . `
	--output-dir generated/veroscript `
	--veroscript veroscript
```

El modo proyecto analiza todas las entradas como una única compilación de C#. Resuelve símbolos entre archivos, deriva importaciones explícitas, conserva rutas relativas a `--project-root` y escribe un archivo fuente generado y un mapa de origen `.map.json` por entrada. El manifiesto predeterminado es `transpile.manifest.json`; usa `--manifest` para seleccionar otra ruta. Los archivos generados y el manifiesto se confirman como un único conjunto de salida y se revierten si la preparación falla.

La API de proyecto es `CSharpTranspiler.TranspileProject` con `CSharpTranspileProjectOptions`. Su resultado contiene registros de archivos generados, el JSON de manifiesto determinista y diagnósticos. Cada entrada debe estar dentro de la raíz del proyecto y aparecer una sola vez.

Si dos entradas produjeran el mismo nombre relativo de salida, el nombre posterior recibe un sufijo determinista basado en el hash de ruta.

## Opciones de línea de comandos

| Opción | Ámbito y significado |
| --- | --- |
| `-o`, `--output` | Ruta de salida de un solo archivo. Obligatoria en modo de un solo archivo y no permitida en modo proyecto. |
| `-h`, `--help` | Imprime la información de uso y sale. |
| `--version` | Imprime la versión del transpilador y sale. |
| `--source-map` | Ruta del mapa de origen de un solo archivo. Por defecto `<output>.map.json`; no permitida en modo proyecto. |
| `--output-dir` | Habilita el modo proyecto y selecciona el directorio de salida generado. |
| `--manifest` | Ruta del manifiesto del proyecto. Por defecto `transpile.manifest.json` dentro del directorio de salida. |
| `--project-root` | Raíz utilizada para calcular los nombres de salida relativos al proyecto. Cada entrada debe estar dentro de ella. |
| `--reference` | Agrega un ensamblado de metadatos; repite la opción para varios ensamblados. |
| `--language-version` | Selecciona la versión del lenguaje C# usada para el análisis. |
| `--veroscript` | Selecciona el ejecutable validador de VeroScript o la raíz del SDK. |
| `--timeout` | Establece el tiempo de espera de validación del código fuente generado en segundos; el valor predeterminado es 120. |
| `--no-validate` | Omite la validación del compilador; úsalo solo cuando otra etapa explícita valide el código fuente generado. |

El modo proyecto se selecciona cuando se suministra más de una entrada, o cuando está presente `--output-dir` o `--manifest`. Siempre requiere `--output-dir`.

## Metadatos de salida

Un mapa de origen registra las rutas de origen y generada y un arreglo de mapeos. Cada mapeo identifica una línea generada y la ruta, línea y columna de origen correspondientes:

```json
{
	"version": 1,
	"source": "Program.cs",
	"generated": "Program.vs",
	"mappings": [
		{
			"generatedLine": 1,
			"sourcePath": "Program.cs",
			"sourceLine": 1,
			"sourceColumn": 1
		}
	]
}
```

El manifiesto de proyecto utiliza los siguientes campos estables:

```json
{
	"version": 1,
	"kind": "veroscript.csharp-transpiled-project",
	"projectWideAccess": true,
	"files": [
		{
			"input": "Models/User.cs",
			"output": "Models/User.vs",
			"sourceMap": "Models/User.vs.map.json"
		}
	]
}
```

Las rutas del manifiesto son relativas al proyecto y usan `/` como separador. Mantén juntos el manifiesto, las fuentes generadas y los mapas de origen de la misma ejecución de transpilación.

## Superficie de C# admitida

El subconjunto admitido incluye:

- espacios de nombres, enumeraciones, clases, estructuras y clases estáticas usadas como declaraciones a nivel de espacio de nombres;
- campos públicos, protegidos y privados, propiedades automáticas simétricas, constructores, miembros estáticos, miembros de instancia y métodos;
- tipos genéricos sin restricciones y funciones libres, tipos primitivos y los tipos de contenedores estándar de VeroScript;
- inferencia de tipos locales, llamadas, creación de objetos y colecciones, indexación, conversiones, aritmética, asignaciones, condiciones, bucles incluidos `do`/`while` y bucles `for` clásicos con múltiples declaraciones o expresiones de iteración, `foreach` y `switch`;
- flujo de control ordinario `throw`, `try`, `catch` y `finally`;
- alias de tipos, variables locales constantes, `params`, tipos delegado/función y lambdas de expresión o de bloque;
- métodos que devuelven referencias, variables locales por referencia, etiquetas y `goto`, reducidos a las formas correspondientes de alias y flujo de control de VeroScript.

Las invocaciones explícitas de miembros genéricos se conservan con sus argumentos de tipo concretos cuando la llamada es representable; por ejemplo, `Helpers.Pick<long>(1)` se convierte en `Helpers::Pick<int64>(1)`. Las declaraciones de tipos anidados se rechazan con un diagnóstico en lugar de emitirse como VeroScript inválido o ambiguo; mueve la declaración al ámbito de espacio de nombres cuando deba transpilarse.

`Console.Write` y `Console.WriteLine` conservan su comportamiento distinto respecto al salto de línea. El comportamiento de clausuras por referencia de C# también se conserva donde las formas de lambda admitidas lo requieren. Los literales de cadena conservan NUL y otros caracteres de control admitidos. Los sustitutos UTF-16 sin emparejar fallan de forma cerrada porque VeroScript no tiene una representación UTF-8 sin pérdidas para ellos.

El código VeroScript generado sigue la sintaxis y las reglas de sangría normales de VeroScript. Por ejemplo, un método de C# admitido se emite como una función de VeroScript con tipos explícitos:

```VeroScript
int Add(int left, int right)
{
	return left + right;
}
```

## Límites explícitos

Las características cuya semántica no puede representarse fielmente se rechazan con un diagnóstico `VSCT2001` en lugar de aproximarse silenciosamente. El límite actual de rechazo incluye:

- `async`/`await`, tareas, iteradores y sintaxis de consulta LINQ;
- declaraciones de delegados y eventos;
- semántica de referencias anulables, código `unsafe` o con punteros, reflexión y `dynamic`;
- restricciones genéricas e interfaces;
- filtros `catch`;
- propiedades asimétricas o calculadas;
- encadenamiento de constructores; y
- tipos parciales divididos entre archivos.

`--reference` puede repetirse para ensamblados de metadatos y `--language-version` selecciona la versión de sintaxis de C#. Estas opciones no amplían la semántica de VeroScript admitida. `--timeout` acota la validación del código fuente generado. Usa `--no-validate` solo cuando otra etapa explícita realice la validación del compilador; una generación de código fuente exitosa por sí sola no establece que la salida sea ejecutable.

## Reducción de enteros y límites numéricos

El transpilador preserva la suma, resta, multiplicación, negación, incrementos, asignaciones compuestas y conversiones integrales sin comprobación predeterminadas mediante desbordamiento cíclico al ancho resuelto. Los recuentos de desplazamiento se enmascaran a 31 o 63. Las asignaciones compuestas evalúan el destino y su valor anterior una sola vez antes del operando derecho; las propiedades automáticas se emiten como campos. La división y el resto de enteros lanzan excepciones de script capturables para divisores cero y para el desbordamiento de mínimo con signo entre -1. Las constantes `double` con valor entero conservan el tipo flotante.

<a id="numeric-and-console-boundaries"></a>

Los contextos explícitos `checked`/`unchecked`, la división/resto flotante no constante o las conversiones flotante-a-entero no constantes y las constantes flotantes no finitas fallan con `VSCT2001`, incluso cuando la validación está deshabilitada. Las constantes numéricas finitas en tiempo de compilación son plegadas por Roslyn. El análisis usa la configuración predeterminada de compilación sin comprobación y no importa la opción de comprobación de desbordamiento de un proyecto consumidor.

Las conversiones integrales de enumeraciones aplican desbordamiento cíclico según su ancho subyacente declarado. Las enumeraciones sin signo de 64 bits, las mutaciones aritméticas/bit a bit sobre enumeraciones, el estrechamiento no constante de `double` a `float` y la conversión no constante de entero de 64 bits a `float` fallan con `VSCT2001`. `Console` acepta un argumento de cadena, entero o booleano y `Console.WriteLine()` vacío. `Console.Write` usa `std::console::write` sin salto de línea; `Console.WriteLine` usa `std::print` con salto de línea. El texto booleano es `True`/`False`, también en concatenación de cadenas y `+=`. La calificación estándar de funciones impide que funciones de código fuente con el mismo nombre intercepten la salida o la conversión de enteros a texto. Las sobrecargas formateadas o de varios argumentos de `Console` y el formateo de flotantes, enumeraciones, objetos o arreglos fallan de forma cerrada en lugar de cambiar la semántica de texto del CLR.

El transpilador de C# aplica las promociones de operandos de Roslyn antes de las comparaciones mixtas entre enteros y flotantes, preservando el redondeo de `float` en C# antes de la comparación del núcleo.

Las ramas condicionales numéricas aplican las conversiones implícitas seleccionadas por Roslyn, preservando los anchos enteros y el redondeo flotante; solo se evalúa la rama seleccionada. Las conversiones no constantes de entero de 64 bits a flotante también se rechazan dentro de las ramas condicionales.

## Rutas de salida enlazadas

En Windows, los alias de ruta `\\?\`, `\\.\` y GUID de volumen se comparan por su ubicación final en el sistema de archivos. Estos alias no pueden eludir las mismas comprobaciones; las rutas de salida distintas siguen siendo compatibles.

Las CLI de BindGen y del transpilador resuelven los enlaces existentes de directorios y archivos antes de preparar la salida. Las rutas a través de enlaces simbólicos o junctions de Windows no pueden sobrescribir una fuente de entrada ni nombrar dos veces la misma salida. Las salidas distintas dentro de directorios enlazados siguen siendo compatibles.

`--timeout` y `ValidationTimeout` cubren la salida del validador y la lectura de ambos flujos de salida en cada invocación. Si un lanzador termina mientras un proceso hijo mantiene abierta una tubería redirigida, la validación aún falla con `VSCT2004` al vencer el plazo. Una validación fallida no reemplaza los archivos de salida de la CLI.

Los campos estáticos y las propiedades automáticas aceptan inicializadores omitidos o constantes en tiempo de compilación. Los inicializadores estáticos no constantes y los constructores estáticos fallan con `VSCT2001`, incluso cuando la validación está deshabilitada, porque la inicialización global de VeroScript no puede preservar el momento de inicialización de tipos del CLR, sus efectos secundarios ni el orden de dependencias. Inicializa explícitamente el estado estático dinámico desde `Main` u otro método controlado por la aplicación.

Los campos y propiedades automáticas de cadena, arreglo y colecciones mapeadas requieren un inicializador explícito no nulo. Las colecciones mapeadas incluyen `List<T>`, `Dictionary<TKey, TValue>`, `SortedDictionary<TKey, TValue>`, `HashSet<T>`, `Queue<T>` y `Stack<T>`. La inicialización omitida y la asignación de `null` a estos tipos fallan con `VSCT2001`, incluso sin validación, porque reemplazar referencias nulas del CLR por cadenas o contenedores vacíos cambia la igualdad y el comportamiento de excepciones. Las comparaciones de igualdad y desigualdad contra `null` de arreglos y colecciones mapeadas no nulos admitidos siguen siendo compatibles; las comparaciones de cadenas contra `null` quedan fuera del subconjunto.

## Colisiones de nombres de salida

Los nombres de salida de proyecto del transpilador se comparan sin distinción entre mayúsculas y minúsculas y tras normalización Unicode NFC en todos los hosts. Las entradas se asignan por orden de ruta. Una colisión recibe un sufijo determinista basado en el hash de ruta; si ese nombre ya está ocupado, se añade un sufijo numérico adicional. Lee los registros devueltos o el manifiesto para obtener los nombres de archivo reales en lugar de reconstruirlos.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
