# Transpiler de C++

`VeroScriptCppTranspiler` convierte un subconjunto estricto de C++17 que preserva la semántica
a código fuente VeroScript. Comparte el AST y el mapeo de tipos del [Frontend de C++](frontend.md),
pero es independiente de BindGen y de la
ABI de Interop independiente del lenguaje.

## Conversión de un solo archivo

```powershell
VeroScriptCppTranspiler Resources/Examples/Basic.cpp `
  -o build/Basic.vs `
  --source-map build/Basic.vs.map.json
```

El resultado contiene código fuente VeroScript y un mapa de código fuente opcional a nivel de declaración.
El código fuente generado se valida por defecto con el compilador de VeroScript, y
la salida se escribe únicamente después de que el análisis, el descenso y la validación tengan éxito.

`FTranspileOptions` controla la validación del código fuente generado, la ruta del código fuente generado
utilizada para mapas de código fuente y diagnósticos, tipos de host y enumeración conocidos adicionales,
alias de tipo conocidos y mapeos explícitos de atributos. Las opciones de proyecto correspondientes
transportan la validación y los mapeos de atributos para la salida de proyecto. Un resultado satisfactorio
contiene `Source`, `SourceMapJson` y diagnósticos; el modo proyecto devuelve
los archivos generados junto con su manifiesto.

La CLI también acepta mapeos repetibles `--attribute-map cpp=vero`. Los atributos
en los espacios de nombres `veroscript::` y `vero::` se traducen directamente; otros
espacios de nombres de atributos requieren un mapeo explícito. El mapeo es repetible para que
varios espacios de nombres de proveedores de C++ puedan traducirse a nombres de anotaciones de VeroScript.
El código fuente generado se valida por defecto; utiliza `--no-validate` solo cuando una
etapa de validación independiente sea responsable de comprobar los archivos generados.

Las opciones de la CLI son:

| Opción | Significado |
| --- | --- |
| `-o`, `--output` | Salida VeroScript de un solo archivo; requiere exactamente una entrada. |
| `--source-map` | Mapa de código fuente opcional a nivel de declaración para un solo archivo. |
| `--output-dir` | Habilita el modo proyecto y emite un archivo fuente y un mapa por entrada. |
| `--manifest` | Ruta del manifiesto de proyecto; por defecto `transpile.manifest.json` dentro del directorio de salida. |
| `--attribute-map` | Mapeo exacto repetible de atributo C++ a anotación VeroScript. |
| `--no-validate` | Omite la compilación del código fuente generado; resérvalo para pruebas controladas de herramientas. |
| `--version`, `--help` | Imprime la versión o la información de uso. |

## Conversión de proyectos

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

El modo proyecto analiza y combina todas las entradas antes de emitir nada. Emite
un archivo `.vs` y un mapa de código fuente por entrada, además de un manifiesto determinista. El
manifiesto enumera los módulos generados como importaciones implícitas y habilita el acceso a nivel
de proyecto; pasa las mismas políticas al compilador, al entorno de ejecución y al espacio de trabajo del IDE.
Las colisiones de nombre base reciben hashes de ruta deterministas. Las funciones con declaración y
definición coincidentes y las variables globales `extern` se combinan antes de la emisión.

El manifiesto del proyecto utiliza estos campos estables:

```json
{
	"version": 1,
	"kind": "veroscript.transpiled-project",
	"allowProjectWideAccess": true,
	"modulePaths": ["Types.vs"],
	"implicitImportPaths": ["Types.vs"],
	"files": [
		{
			"input": "Source/Types.cpp",
			"source": "Types.vs",
			"sourceMap": "Types.vs.map.json"
		}
	]
}
```

El manifiesto, los archivos fuente generados y los mapas de código fuente deben proceder de la misma
ejecución de transpilación. Las rutas en los campos de archivos generados son relativas al proyecto.

## Subconjunto admitido

El subconjunto admitido incluye código basado en valores, espacios de nombres, enumeraciones, clases y
estructuras, constructores, métodos, globales, contenedores, `this->member`, `static_cast` escalar,
alias `typedef`/`using`, cadenas sin procesar ordinarias y `u8`, y `throw` tipado, `try`/`catch`,
manejadores catch-all y relanzamiento (`rethrow`). Las plantillas de alias
se expanden en tipos de declaración estructurados. Las plantillas de clase, estructura y función libre
que solo tengan parámetros `typename`/`class`, incluidos argumentos de tipo por defecto al final,
se traducen a genéricos abiertos de VeroScript. Los inicializadores de enumeración de C++ utilizan el
mismo evaluador comprobado que el frontend. Se admiten miembros de datos `inline static` y
miembros de datos estáticos no en línea con una definición coincidente.

Los atributos de declaración se traducen a anotaciones de VeroScript. Los atributos
explícitos utilizan `@Name`; el transpilador de C++ rechaza los atributos de parámetro
porque actualmente no admite su asignación a anotaciones de parámetro de VeroScript,
aunque BindGen los conserva en el catálogo. Los destructores y las declaraciones
`friend` admitidas se traducen
donde su semántica es representable; las definiciones `friend` en línea no
se aceptan. El modo proyecto resuelve declaraciones coincidentes entre entradas. Los cuerpos de métodos
ordinarios permanecen en su módulo de definición; los miembros especiales y los datos estáticos
conservan los requisitos de mismo archivo del núcleo.

## Semántica rechazada

Se rechazan operaciones de propiedad, acceso arbitrario por punteros, RTTI, corrutinas, características
avanzadas de plantillas de C++, utilidades de la biblioteca estándar no admitidas, propiedad compartida,
globales `extern` sin resolver, construcciones de asignación y almacenamiento, campos o globales de referencia,
formas no admitidas de
`constexpr`/`consteval`/`constinit`/`noexcept`, `goto` y formas no admitidas de
atributos o `friend`. El transpiler nunca elimina silenciosamente una
característica semántica que no puede representar.

Las listas de parámetros de plantilla locales a métodos, llamadas explícitas con argumentos de plantilla de función de C++,
parámetros que no son de tipo, paquetes de parámetros, especializaciones, SFINAE, conceptos y
expresiones dependientes en tiempo de compilación permanecen fuera del subconjunto que preserva la
semántica. Un alias genérico referenciado dentro de un cuerpo de función opaco, una secuencia de tokens `friend`
o un inicializador se rechaza porque el reemplazo textual no puede
preservar las reglas de búsqueda de C++.

La combinación de proyectos no es un enlazador. Las definiciones cualificadas de espacio de nombres permanecen
como declaraciones de espacio de nombres. Las funciones o variables duplicadas con enlazado interno
producen `cpp.merge.internal_linkage_collision`; la herramienta no las renombra
ni selecciona una definición según el orden de entrada. Múltiples salidas se confirman
juntas para que un mapa de código fuente no pueda quedar desincronizado respecto a su código fuente generado.

La validación de proyecto compila el grafo final de módulos generados con las políticas de
visibilidad del manifiesto. Los errores se mapean de vuelta a los archivos C++ originales. Una combinación
que no pueda conservar el ámbito de búsqueda de un constructor/destructor se rechaza. Las definiciones fuera de clase
para plantillas de clase siguen sin admitirse y producen un diagnóstico explícito.

## Tipos numéricos y literales enteros

Las variables locales y los destinos de `static_cast` utilizan el mismo mapeo de plataforma que las firmas de declaración. Los literales enteros seleccionan su tipo utilizando el modelo de datos C++17 de la plataforma de compilación de la herramienta y luego aplican los sufijos del script; los literales octales, binarios y separadores de dígitos conservan sus valores. Los literales flotantes hexadecimales y los literales `long double` se rechazan explícitamente. Las conversiones numéricas requieren valores dentro del rango de destino y, en caso contrario, informan de errores de rango del script; el código que dependa de truncamiento por estrechamiento de C++ o de promoción mixta de signo necesita una reescritura explícita.

`std::pair<T,U>` se mapea al tipo integrado flexible `pair<T,U>` del núcleo. Si una plantilla de usuario visible con el mismo nombre y aridad capturase ese tipo, la transpilación falla con `cpp.transpile.standard_pair_shadowed`, incluso en modo proyecto y con la validación del código fuente generado desactivada. Renombra la plantilla de usuario o proporciona un adaptador explícito. Pueden coexistir plantillas de otra aridad o en espacios de nombres no relacionados.

Los parámetros de plantilla de VeroScript no pueden sombrear un tipo global ni un alias ordinario.
Tales declaraciones de C++ se rechazan con `cpp.transpile.template_parameter_shadow_unsupported`
antes de emitir salida, incluido en modo proyecto y con la validación del código fuente generado desactivada.
Renombra el parámetro de plantilla en C++ antes de transpilar. Las plantillas de alias se resuelven
estructuralmente y conservan sus propios enlaces de parámetros.

Los tipos de declaración estructurados utilizan nombres absolutos de tipos de usuario, incluidos argumentos de
plantilla anidados, de modo que mover declaraciones entre espacios de nombres de salida no puede reenlazarlos.
Los tipos base conservan sus ámbitos de búsqueda originales. La gramática de herencia de destino no puede
expresar una base global oculta por un homónimo léxico; esto falla antes de emitir salida con
`cpp.transpile.global_base_shadowed`, incluso cuando la validación del código fuente generado está desactivada.
Las bases de contenedores integrados y las bases dependientes de parámetros de tipo se rechazan con
`cpp.transpile.base_type_unsupported`; la herencia requiere un tipo de registro conocido.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
