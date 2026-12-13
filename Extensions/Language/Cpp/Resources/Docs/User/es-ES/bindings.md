# Bindings de host y catálogos de bindings

Los bindings de host exponen funciones, tipos, miembros y metadatos desde un host C++ a VeroScript. Un catálogo de bindings es una descripción JSON de esa interfaz pública. La CLI puede validarlo y formatearlo, y puede cargar uno o varios catálogos al comprobar o ejecutar un script.

Un catálogo es un contrato de interfaz. No sustituye al código de registro en C++ y no proporciona por sí mismo una implementación en tiempo de ejecución. Una entrada en un catálogo significa que el compilador puede ver dicha entrada; el host debe seguir registrando la implementación correspondiente antes de que se ejecute el script.

## Archivo de catálogo y versión

El objeto de nivel superior contiene los siguientes campos. Los campos de array pueden omitirse al importar un catálogo; la exportación del host los escribe todos. El campo obligatorio `version` debe ser el entero `1`.

| Campo | Tipo | Descripción |
| --- | --- | --- |
| `version` | Entero | Versión del formato del catálogo de bindings; actualmente `1`. |
| `functions` | Array | Descripciones de funciones de host invocables desde scripts. |
| `genericTypeTemplates` | Array | Descripciones de plantillas genéricas de tipos de host. |
| `types` | Array | Clases, estructuras y enumeraciones de host, junto con sus miembros. |
| `typeAliases` | Array | Descripciones de alias de tipos de host. |
| `annotations` | Array | Vocabulario de anotaciones para reflexión, herramientas y documentación. |

Un catálogo vacío completo puede escribirse así:

```json
{
	"version": 1,
	"functions": [],
	"genericTypeTemplates": [],
	"types": [],
	"typeAliases": [],
	"annotations": []
}
```

Guarda el archivo con extensión `.json`. La etiqueta `json` del bloque de código es solo la etiqueta de resaltado de sintaxis de la documentación; no convierte el JSON en un script `.vs`.

## Descripciones de funciones

Cada objeto en `functions` requiere al menos `name`, `returnType` y `paramTypes`:

| Campo | Tipo | Obligatorio | Descripción |
| --- | --- | --- | --- |
| `name` | Cadena | Sí | Nombre visible para los scripts. |
| `returnType` | Cadena | Sí | Nombre del tipo de script, como `int`, `string` o `object`. |
| `paramTypes` | Array de cadenas | Sí | Tipos de parámetros en el mismo orden que el registro en C++. |
| `documentation` | Cadena | No | Documentación de la función. |
| `paramNames` | Array de cadenas | No | Nombres de los parámetros en el orden de los parámetros. |
| `paramDocumentation` | Array de cadenas | No | Documentación de los parámetros en el orden de los parámetros. |
| `returnDocumentation` | Cadena | No | Documentación del valor de retorno. |
| `annotations` | Array de objetos | No | Instancias de anotación en la función. |
| `paramAnnotations` | Array de arrays de objetos | No | Anotaciones de parámetros; las posiciones exteriores corresponden a `paramTypes`. |
| `returnHostTypeName` | Cadena | No | Nombre o firma de tipo de host para un retorno `object`, `enum` o `function`. |
| `paramHostTypeNames` | Array de cadenas | No | Nombres de tipos de host paralelos a `paramTypes`. |
| `returnElementTypeName` | Cadena | No | Tipo de elemento de un contenedor unario devuelto. |
| `paramElementTypeNames` | Array de cadenas | No | Tipos de elementos de parámetros contenedores unarios. |
| `returnKeyTypeName` | Cadena | No | Tipo de clave de un mapa devuelto. |
| `returnValueTypeName` | Cadena | No | Tipo de valor de un mapa devuelto. |
| `paramKeyTypeNames` | Array de cadenas | No | Tipos de clave de parámetros de mapa. |
| `paramValueTypeNames` | Array de cadenas | No | Tipos de valor de parámetros de mapa. |
| `paramFlags` | Array de enteros | No | Modos de paso de parámetros; omitirlo significa que todos los parámetros se pasan por valor. |
| `typeParams` | Array de cadenas | No | Parámetros de tipo de una función genérica de host. |
| `scriptReturnTypeName` | Cadena | No | Tipo de retorno utilizado en el lado del script de una llamada genérica. |
| `genericHostObjectCast` | Booleano | No | Habilita la conversión genérica de objetos de host para el registro genérico correspondiente. |

Cada array paralelo utiliza las mismas posiciones de parámetro: `paramHostTypeNames[1]` y `paramFlags[1]` describen `paramTypes[1]`. Las longitudes o posiciones incoherentes deben corregirse según el diagnóstico del validador de la CLI.

### Nombres de tipo y metadatos de contenedores

`returnType` y `paramTypes` utilizan los nombres de tipo admitidos por los bindings de host:

| Categoría de tipo | Nombres aceptados |
| --- | --- |
| Tipos primitivos e invocables | `void`, `bool`, `char`, `short`, `int`, `long`, `float`, `double`, `string`, `wstring`, `unsigned`, `unsigned int`, `unsigned char`, `unsigned short`, `unsigned long`, `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64`, `enum`, `function`, `fn` |
| Objeto de host | `object`, `HostObject` |
| Contenedores unarios | `array`, `DynamicArray`, `set`, `DynamicSet`, `multiset`, `MultiSet`, `ordered_multiset`, `OrderedMultiSet`, `queue`, `stack`, `deque`, `channel`, `priority_queue`, `PriorityQueue` |
| Mapas | `map`, `DynamicMap`, `ordered_map`, `OrderedMap`, `multimap`, `MultiMap`, `ordered_multimap`, `OrderedMultiMap` |

Los tipos de elemento, clave y valor de los contenedores se almacenan en campos de metadatos separados:

| Tipo | Campos de retorno | Campos de parámetros |
| --- | --- | --- |
| `array`, conjuntos, colas, pilas, colas dobles, `channel` y colas de prioridad | `returnElementTypeName` | `paramElementTypeNames` |
| `map`, `ordered_map`, `multimap` y `ordered_multimap` | `returnKeyTypeName`, `returnValueTypeName` | `paramKeyTypeNames`, `paramValueTypeNames` |
| `object`, `enum` y `function` | `returnHostTypeName` | `paramHostTypeNames` |

Por ejemplo, una función que devuelve un objeto de host `Widget` y acepta `array<int>` y `map<string,double>` puede describir sus tipos así:

```json
{
	"name": "inspect_widget",
	"returnType": "object",
	"paramTypes": ["array", "map"],
	"returnHostTypeName": "Widget",
	"paramElementTypeNames": ["int", ""],
	"paramKeyTypeNames": ["", "string"],
	"paramValueTypeNames": ["", "double"]
}
```

### Indicadores de parámetros

Cada elemento de `paramFlags` es una máscara de bits:

| Valor | Significado |
| --- | --- |
| `0` | Pasado por valor. |
| `1` (`0x01`) | Referencia no `const`. |
| `3` (`0x01 | 0x02`) | Referencia `const`. |

Otras combinaciones de bits no son válidas; el bit `const` solo es válido junto con el bit de referencia. Los indicadores deben coincidir con la firma C++ registrada. Un catálogo no puede convertir una función C++ por valor en una función por referencia.

## Tipos de host y miembros

Cada objeto en `types` requiere `name` y `kind`. `kind` debe ser `enum`, `struct` o `class`:

| Campo | Tipo | Descripción |
| --- | --- | --- |
| `name` | Cadena | Nombre visible para los scripts. |
| `kind` | Cadena | `enum`, `struct` o `class`. |
| `documentation` | Cadena | Documentación del tipo. |
| `annotations` | Array de objetos | Instancias de anotación en el tipo. |
| `inheritable` | Booleano | Indica si el tipo permite derivación. |
| `scopedEnum` | Booleano | Indica si una enumeración utiliza semántica de acceso con ámbito. |
| `hasClone` | Booleano | Indica si se proporciona comportamiento de copia. |
| `hasEquals` | Booleano | Indica si se proporciona comparación de igualdad. |
| `hasHash` | Booleano | Indica si se proporciona cálculo de hash. |
| `hasSubclass` | Booleano | Indica si se admite la construcción de subclases de host. |
| `genericTemplateName` | Cadena | Plantilla genérica de host a partir de la cual se instanció este tipo. |
| `genericTypeArguments` | Array de cadenas | Argumentos de tipo reales para la plantilla genérica. |
| `members` | Array de objetos | Constructores, métodos, propiedades, campos o miembros de enumeración. |

Cada miembro requiere `kind`; los miembros ordinarios también requieren `name`. Los tipos de miembro admitidos son:

| `kind` | Significado |
| --- | --- |
| `constructor` | Constructor; su nombre puede ser una cadena vacía. |
| `method` | Método de instancia. |
| `staticMethod` | Método estático. |
| `propertyGetter` | Descriptor de lectura de propiedad. |
| `propertySetter` | Descriptor de escritura de propiedad. |
| `enumMember` | Miembro de enumeración. |
| `field` | Campo de instancia. |
| `staticConstant` | Constante estática. |

Los miembros aceptan los campos de documentación de función, anotaciones, parámetros, retorno y metadatos de tipo. Además admiten:

| Campo | Tipo | Descripción |
| --- | --- | --- |
| `enumValue` | Entero | Valor de enumeración; debe ser un entero JSON exacto dentro del rango seguro de números JSON. |
| `enumValueInt64` | Cadena | Valor de enumeración entero con signo completo de 64 bits; úsalo fuera del rango exacto de números JSON. |
| `operator` | Booleano | Indica si el miembro es un operador. |
| `constMethod` | Booleano | Indica si el método es `const`. |
| `mutableThis` | Booleano | Indica si el método puede mutar el objeto actual. |
| `nativeName` | Cadena | Nombre nativo del host; el nombre visible en el script es `name`. |

Los miembros utilizan los mismos significados para `returnType`, `paramTypes` y `paramFlags` que las funciones. Usa `enumMember` para las entradas de enumeración. Para un valor fuera del rango exacto de enteros JSON, no escribas un número JSON aproximado en `enumValue`; escribe en su lugar su representación decimal en `enumValueInt64`.

Los miembros que no son de enumeración requieren `returnType`. Los constructores, métodos, métodos estáticos y setters de propiedades requieren `paramTypes`, usando `[]` para una firma sin argumentos. Los miembros de enumeración requieren `enumValue` o `enumValueInt64`.

## Plantillas genéricas y alias de tipo

### `genericTypeTemplates`

Cada plantilla genérica contiene:

| Campo | Tipo | Obligatorio | Descripción |
| --- | --- | --- | --- |
| `name` | Cadena | Sí | Nombre de la plantilla. |
| `arity` | Entero de `1` a `255` | Sí | Número de parámetros de tipo. |
| `documentation` | Cadena | No | Documentación de la plantilla. |

### `typeAliases`

Cada alias contiene:

| Campo | Tipo | Obligatorio | Descripción |
| --- | --- | --- | --- |
| `name` | Cadena | Sí | Nombre del alias. |
| `typeParams` | Array de cadenas | Sí | Parámetros de tipo del alias; puede estar vacío. |
| `targetTypeName` | Cadena | Sí | Nombre del tipo de destino. |
| `documentation` | Cadena | No | Documentación del alias. |

Por ejemplo:

```json
{
	"version": 1,
	"genericTypeTemplates": [
		{ "name": "Box", "arity": 1, "documentation": "A generic host box." }
	],
	"typeAliases": [
		{
			"name": "WidgetId",
			"typeParams": [],
			"targetTypeName": "int",
			"documentation": "The identifier used by the host."
		}
	]
}
```

## Vocabulario e instancias de anotaciones

El array de nivel superior `annotations` es un vocabulario de anotaciones. Cada entrada admite:

| Campo | Tipo | Descripción |
| --- | --- | --- |
| `name` | Cadena | Nombre de la anotación. |
| `detail` | Cadena | Categoría breve o descripción de la firma. |
| `documentation` | Cadena | Documentación de la anotación. |
| `arguments` | Array de objetos | Descripciones de los argumentos de la anotación. |
| `caseSensitive` | Booleano | Por defecto `true`; `false` ignora mayúsculas/minúsculas ASCII para esta definición. |
| `targets` | Entero | Máscara de bits de destinos, por defecto `131071` (todos los destinos admitidos); los valores válidos van de `1` a `131071`. |

Los nombres conservan su grafía original. Los registros solapados se rechazan cuando sus grafías aceptadas se intersecan. Los nombres de argumentos y las claves de metadatos siguen distinguiendo mayúsculas y minúsculas. Cada descripción de argumento también puede contener un array recursivo `children` con la misma forma; describe argumentos anidados, no valores ejecutables. Usa `FHostBindingRegistry::RegisterAnnotation(..., Targets, CaseSensitive)` para el registro nativo. Los metadatos del catálogo no instalan callbacks de procesador.

Cada argumento del vocabulario admite `name`, `detail` y `documentation`. Un vocabulario documenta los nombres de anotación disponibles; no aplica automáticamente una anotación a una función o tipo.

El campo `annotations` en una función, tipo o miembro contiene instancias de anotación:

```json
{
	"name": "HOST_FUNCTION",
	"arguments": [
		{ "name": "Category", "value": "Examples|Math" },
		{ "name": "ReadOnly" }
	]
}
```

El campo `value` puede omitirse. La omisión significa un argumento de indicador sin valor; `"value": ""` significa que el argumento tiene explícitamente una cadena vacía como valor. Estos significados son distintos. `paramAnnotations` es un array bidimensional de instancias de anotación de parámetros, y sus posiciones exteriores deben coincidir con `paramTypes`.

Obtén el [ejemplo de catálogo de bindings](../../../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) de la documentación integrada en Resources y guarda una copia como `bindings.sample.json` en un directorio de trabajo con permisos de escritura. Muestra metadatos de anotaciones personalizadas y tipos de host; no asumas que un archivo funcional del SDK lo incluye. Ejecuta los siguientes comandos desde ese directorio y sustituye `app.vs` por tu propio script.

## Validación, formateo y carga

La CLI proporciona comandos de mantenimiento del catálogo:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Sin `-o` ni `--output`, `bindings format` sobrescribe el catálogo de entrada. Con una ruta de salida, escribe en ese archivo en su lugar. La salida estándar contiene una confirmación de escritura, no el JSON formateado; usa el archivo de salida para leer el resultado.

`validate` comprueba los tipos JSON, los campos obligatorios, los valores de enumeración admitidos, los arrays paralelos y los rangos numéricos. `format` emite JSON en el formato estable de la cadena de herramientas. Al formatear a un archivo nuevo, utiliza una ruta temporal y revisa el resultado antes de sustituir el original.

Carga uno o varios catálogos al comprobar o ejecutar un script con la opción repetible `--binding-catalog`:

```powershell
veroscript --binding-catalog bindings.sample.json app.vs
```

Un catálogo importado proporciona visibilidad y metadatos en tiempo de compilación. Las descripciones importadas de funciones y miembros no sustituyen a los callbacks en tiempo de ejecución; si el host no ha registrado la implementación correspondiente, el script puede seguir fallando en tiempo de ejecución.

El importador también aplica límites de recursos: tamaño máximo de archivo de `128 MiB`, `4,194,304` valores JSON y profundidad de anidamiento de `256`. Estos límites evitan que un catálogo consuma recursos excesivos durante la validación.

## Registro de bindings en C++

Un host embebido normalmente utiliza `VeroScriptSession` para registrar bindings. La superficie pública de registro incluye:

- `RegisterNative` para funciones nativas simples o funciones estructuradas con metadatos de parámetros.
- `RegisterHostType` para clases, estructuras y enumeraciones de host.
- `RegisterHostMember` para constructores, métodos, miembros estáticos, propiedades y campos.
- `RegisterHostOperator` para operadores en tipos de host.
- `RegisterHostTypeClone` para el comportamiento de copia de tipos de host.
- `SetHostTypeInheritable` y `SetHostEnumScoped` para la semántica de tipos y enumeraciones.
- `RegisterHostTypeSubclassFactory` para construir instancias de tipos de host derivables.
- `RegisterGenericHostTypeTemplate` e `InstantiateGenericHostType` para plantillas genéricas de tipos de host.
- `GetBindingCatalog` para leer el catálogo exportado por la sesión actual.

Tras el registro en el host, exporta el catálogo y ejecuta el validador de la CLI para que la documentación, la comprobación estática y el registro en tiempo de ejecución permanezcan alineados. A los miembros estáticos de host se accede normalmente como `Type.staticMethod(...)`; las constantes de host usan `Type::Constant`. Para el ciclo de vida general del motor y el uso de `CheckSource`/`RunSource` o `CheckFile`/`RunFile`, consulta [Integración de host](embedding.md).

## Argumentos de objeto de host anulables

Un miembro estático de host cuyo parámetro explícito sea un `HostObject` puede recibir
`nullptr` desde el script. El callback recibe un identificador de objeto de host vacío y debe
comprobarlo antes de desreferenciar la carga útil. Un receptor de instancia nulo sigue siendo
inválido; esta regla se aplica al argumento explícito de una llamada estática de host
anulable.

## Principios de compatibilidad

Un catálogo de bindings forma parte de la interfaz pública. Añadir una función o miembro suele ser una extensión compatible; eliminar una entrada, cambiar un tipo de parámetro o un indicador de referencia, cambiar un valor de enumeración, cambiar el nombre de un tipo de host o cambiar la visibilidad de un miembro puede romper scripts. Al actualizar un catálogo o los bindings de host, ejecuta conjuntamente la validación del catálogo, las comprobaciones de scripts y las pruebas de integración del proyecto de destino.

## Sobrecargas de host

<a id="host-overload-resolution"></a>

Los métodos de instancia/estáticos ordinarios de host y las funciones libres nativas admiten sobrecargas por tipos de parámetros canónicos y calificadores de referencia. El registro rechaza firmas de parámetros duplicadas y diferencias únicamente en el tipo de retorno. Las llamadas utilizan los tipos de argumentos, conversiones numéricas y reglas de respaldo de variantes; los candidatos con la misma prioridad se diagnostican como ambiguos. Los miembros de host con nombre llevan identidades nativas estables derivadas de su firma. Los constructores y operadores mantienen sus protocolos existentes. `FindFunction` solo por nombre devuelve nulo para un conjunto de sobrecargas; enumera `GetFunctions()` para inspeccionar cada declaración y su propia documentación. La exportación/importación del catálogo de bindings preserva cada sobrecarga. Los registros existentes de una sola firma utilizan las mismas APIs públicas.

Omitir `ref` preserva el comportamiento nativo de entrada por valor/identificador; sustituir el almacenamiento del llamador sigue requiriendo `ref` explícito. Una sobrecarga por valor prevalece sobre una entrada implícita por referencia compatible. Las referencias explícitas preservan el tipo de almacenamiento y la mutabilidad; `const ref` acepta variables `const`. Las extensiones de compilación conservan todas las sobrecargas. VM, Mixed, JIT y Core AOT comparten la selección del núcleo. La exportación independiente de código fuente C++ mantiene su contrato separado de puente con enlace C e informa de sobrecargas de host con nombre no admitidas con una sugerencia de Core AOT.

## Metadatos de callbacks nativos

`IScriptCallInvoker::GetActiveModule()` expone metadatos semánticos prestados de solo lectura durante el callback nativo actual. Un host de ejecución puede devolver `nullptr` cuando no estén disponibles. No conserves ese puntero, el invocador prestado ni referencias a los metadatos después de que el callback retorne; un valor retenido o un propietario de programa no amplía este contrato de préstamo del callback.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/bindings.md) · [de-DE](../de-DE/bindings.md) · [es-ES](bindings.md) · [fr-FR](../fr-FR/bindings.md) · [it-IT](../it-IT/bindings.md) · [ja-JP](../ja-JP/bindings.md) · [ko-KR](../ko-KR/bindings.md) · [pt-BR](../pt-BR/bindings.md) · [ru-RU](../ru-RU/bindings.md) · [zh-CN](../zh-CN/bindings.md) · [zh-TW](../zh-TW/bindings.md)
