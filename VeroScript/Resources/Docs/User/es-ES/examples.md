# Índice de ejemplos

Los archivos de ejemplo validan el comportamiento del lenguaje y del tiempo de ejecución y ofrecen referencias cruzadas ejecutables para la documentación; no constituyen la especificación de la API. Para firmas, condiciones de error y requisitos de compatibilidad, consulte las referencias del lenguaje, la biblioteca estándar y la cadena de herramientas. Los ejemplos se distribuyen a través de Resources o están disponibles en el repositorio de código fuente; sustituya los nombres de archivo siguientes por sus ubicaciones reales al ejecutarlos.

Ejecute un ejemplo:

```powershell
veroscript hello.vs
veroscript --check reflection.vs
```

## Backend de ejecución, recursos y permisos

Con un entorno de módulos instalado, omitir `--jit-backend` hereda su elección de JIT; una elección sin establecer usa `auto` de forma predeterminada. Sin un backend utilizable seleccionado automáticamente, la política `mixed` predeterminada utiliza la VM. Para fijar manualmente un archivo o directorio de backend compatible:

```powershell
veroscript --jit-backend="/absolute/path/to/backend" --backend=jit integer_aliases.vs
```

Sustituya la ruta por la de su instalación de backend. Utilice `--stdlib-path` para un directorio de biblioteca estándar fuera de la estructura de recursos del tiempo de ejecución. Los hosts integrados proporcionan los módulos o recursos de código fuente virtuales y capturan la salida explícitamente.

Comience la integración integrada o móvil con `portable_basics.vs`: importa `numeric.vs`, comprueba una lambda con captura por valor e imprime `portable basics: 42`. Solo necesita permiso de salida. `runtime_utilities.vs` necesita permiso de lectura de archivos para `std::filesystem::cwd()`, `script_tool.vs` necesita permiso de lectura de entorno y `concurrent_demo.vs` necesita permiso para crear tareas y trabajadores VM aislados. Una espera de tarea de tiempo cero puede devolver un resultado ya completado por el trabajador; consúmalo una sola vez. `path_helpers.vs` y `windows_path_text.vs` manipulan texto y no acceden a archivos. Ejecute los scripts en un hilo trabajador de la aplicación bajo el presupuesto de ejecución configurado por el host.

La guía móvil de C# contiene un ejemplo de MAUI; la guía móvil de Python contiene un script de aceptación con CPython integrado. La compilación móvil, la integración de aplicaciones y la aceptación en dispositivos siguen siendo independientes de las pruebas de scripts de escritorio.

## Lectura de los ejemplos

Elija un tema, lea el comentario del archivo y la referencia enlazada, luego cambie las entradas y vuelva a ejecutar el ejemplo. `int main()` devuelve un código de salida del proceso; `int main(string[] args)` también recibe los argumentos del script. `void main()` se admite cuando no se necesita valor de retorno.

## Primeros pasos y características combinadas

| Ejemplo | Tema principal |
| --- | --- |
| `hello.vs` | Script mínimo, `main` y salida. |
| `portable_basics.vs` | Importación explícita de `numeric`, arreglo, lambda con captura por valor y salida comprobada, con permisos de script solo de salida. |
| `argv_echo.vs` | `int main(string[] args)` y argumentos de línea de comandos. |
| `object_basics.vs` | Métodos de `struct`, instancia declarada con su tipo y referencias de clase anulables. |
| `language_features.vs` | Restricciones, empaquetado, sobrecargas, valores predeterminados y parámetros variádicos. |
| `fib.vs` | Funciones recursivas y flujo de control condicional. |
| `goto_demo.vs` | `goto` y etiquetas. |
| `exceptions.vs` | Excepciones tipadas, controladores catch-all, relanzamiento y `finally`. |

## Valores, arreglos, contenedores y referencias

| Ejemplo | Tema principal |
| --- | --- |
| `arrays.vs` | Arreglos nativos y acceso a arreglos. |
| `dynamic_array.vs` | Arreglos dinámicos. |
| `brace_initialization.vs` | Inicialización con llaves. |
| `integer_aliases.vs` | Alias de enteros y tipos explícitos. |
| `numeric_primitives.vs` | `float`/`double` diferenciados, sufijos numéricos, literales flotantes con punto inicial y enteros de 8/16/32/64 bits. |
| `numerics.vs` | `std::bigint` de precisión arbitraria, `std::rational` exacto, `std::numeric::pow`/`divmod` y análisis seguro. |
| `pair_map.vs` | `pair`, vistas de entradas de mapa, desestructuración y primeras escrituras de valores `struct` y `weak`. |
| `multimap.vs` | Multimapas. |
| `multiset.vs` | Multiconjuntos y elementos duplicados. |
| `priority_queue.vs` | Colas de prioridad. |
| `ref_foreach.vs` | Variables de referencia e iteración por rangos. |
| `reference_returns.vs` | Alias de referencia, retornos por referencia y reenlace de ranuras de identificadores de clase. |

## Tipos, genéricos y valores invocables

| Ejemplo | Tema principal |
| --- | --- |
| `operators.vs` | Argumentos de referencia en operadores, referencias de índice escribibles/`const`, referencias de asignación e instantáneas posfijas. |
| `definite_assignment.vs` | Inicialización local diferida entre ramas, poda por condición constante y primera inicialización frente a asignación por copia de `struct`. |
| `generic_type_aliases.vs` | `template<T> using` y `template<T> typedef Type Alias;` genéricos con valores predeterminados y deducción. |
| `two_level_const.vs` | Identificadores `const` de dos niveles, `null`, `shared<T>`/`handle<T>` explícitos, `get()`, reenvío, `weak<const C>::lock()` y `const_cast<T>`. |
| `parameter_annotations.vs` | Anotaciones de prefijo en miembros de enumeración y parámetros invocables con reflexión. |
| `static_members.vs` | Miembros estáticos e inicialización. |
| `default_delete.vs` | Miembros especiales predeterminados y eliminados. |
| `default_special_members.vs` | Constructor, construcción por copia, asignación por copia explícitamente predeterminados e igualdad opcional `==`/`!=`. |
| `nested_types.vs` | `struct` anidados, tipos genéricos anidados, enumeraciones anidadas, alias de tipos y tipos miembro privados. |
| `local_types.vs` | Tipos locales a funciones y bloques, parámetros de tipo envolventes, sombreado y `type<T>().is_local()`. |
| `constructor_initializers.vs` | Listas de inicialización de constructores, campos `const` y orden de inicialización. |
| `friend_access.vs` | Reglas de acceso `friend`. |
| `handle_struct.vs` | Identidad compartida de `struct` con `shared<T>` / `handle<T>`, construcción por copia y expiración de `weak`. |
| `pure_virtual_out_of_class.vs` | Definiciones fuera de clase y sintaxis virtual pura. |
| `template_prefix.vs` | Sintaxis de prefijo en definiciones de miembros de plantilla. |
| `method_templates.vs` | Parámetros propios de métodos y referencias invocables. |
| `value_template_parameters.vs` | Parámetros de valor comprobados, políticas de enumeración y dimensiones fijas de arreglos. |
| `constexpr.vs` | Valores escalares en tiempo de compilación, funciones puras y llamadas en tiempo de ejecución. |
| `template_methods_main.vs` (con `template_methods_decl.vs`, `template_methods_impl.vs`) | Declaraciones y definiciones de métodos de plantilla entre archivos; los archivos complementarios son solo para importación. |
| `generic_constraints.vs` | Restricciones genéricas y `where`. |
| `type_traits.vs` | [Rasgos de tipo en compilación](standard-library/traits.md) (`std::traits`), paquetes variádicos y expresiones de plegado, inicializadores designados, `decltype`, lambdas genéricas, inicializadores en `if` y enlaces estructurados. |
| `lambda.vs` | Lambdas, capturas inicializadas por valor/referencia, contadores mutables compartidos y variables estáticas locales de primer alcance. |
| `delegates.vs` | `std::delegate` / `std::multicast_delegate`, miembros en minúsculas, capturas, reenlace e instantáneas de difusión. |
| `delegate_functions.vs` | Delegados de funciones con nombre, de cero a tres argumentos; VM y AOT de C++/C#/Python. |
| `reflection.vs` | Reflexión de tipos, campos, métodos, metadatos de declaración y campos `mutable`. |
| `reflection_executable.vs` | Lecturas/escrituras tipadas de campos, llamadas de instancia/estáticas/de interfaz predeterminada, argumentos/retornos por referencia y aislamiento de argumentos por valor. |

## Módulos, preprocesamiento y paquetes

| Ejemplo | Tema principal |
| --- | --- |
| `include_alias.vs` | Alias de inclusión/importación. |
| `alias_exports.vs`, `alias_reexports.vs` (con `alias_exports_module.vs`, `alias_exports_facade.vs`) | `export using` / `export typedef` entre archivos, búsqueda en espacios de nombres y reexportación de fachada; los archivos complementarios de módulo/fachada son solo para importación. |
| `macro_scope.vs` y `macro_scope_module.vs` | Ejecute el script de entrada para verificar el aislamiento de `#define` privado; el segundo archivo es solo para importación. |
| `macro_exports.vs`, `macro_exports_module.vs`, `macro_exports_facade.vs` | Macros públicas de objeto/función/variádicas, reexportación de fachada y aislamiento privado; ejecute `macro_exports.vs`. |
| `macro_implicit.vs` | Macros públicas implícitas sin importación en el consumidor; ejecute `veroscript --implicit-import macro_exports_facade.vs macro_implicit.vs`. |
| `reexport_facade.vs` | Una fachada de reexportación de módulos. |
| `reexport_main.vs` | Reexportación de declaraciones desde un módulo de entrada. |
| `preprocessor.vs` | Condiciones y macros del preprocesador. |
| `package/package_library.vs` | Código fuente de biblioteca de paquete. |
| `package/package_app.vs` | Punto de entrada de aplicación de paquete. |
| Notas del ejemplo de paquete | Distribución y comandos del ejemplo de paquete. |

## Biblioteca estándar, tiempo de ejecución y herramientas

| Ejemplo | Tema principal |
| --- | --- |
| `memory_operations.vs` | Identidad de referencia, búferes binarios, orden de bytes, vistas compartidas y copias independientes. |
| `formatting.vs` | `print`, `printf`, `format` y `formatf`. |
| `path_helpers.vs` | Biblioteca estándar de rutas. |
| `standard_library_algorithms.vs` | Algoritmos genéricos, rangos aleatorios deterministas y mezclado reproducible. |
| `standard_namespace.vs` | Grafías recomendadas con `std::`, enlaces `const` de dos niveles y conversiones explícitas. |
| `windows_path_text.vs` | Texto de rutas al estilo de Windows en cualquier plataforma; sin acceso al sistema de archivos. |
| `runtime_utilities.vs` | `range`, directorio actual y utilidades de tiempo. |
| `concurrent_demo.vs` | Canales, tareas invocables con funciones, métodos estáticos y lambdas, y cancelación cooperativa. |
| `script_tool.vs` | Argumentos de herramienta de script, variables de entorno, cadenas, aserciones y código de salida. |
| `attribute_demo.vs`, `attribute_functions.vs`, `attribute_methods.vs`, `attribute_weak.vs` | [Atributos e invocables de método](standard-library/attribute.md): `std::attribute<T>`, enlaces de funciones/métodos y referencias débiles. |
| `console_demo.vs` | Controles de terminal `std::console`. |
| `i18n_demo.vs` | [Internacionalización de aplicaciones — std::i18n](standard-library/i18n.md) (con catálogos en `VeroScript/Resources/Examples/I18n/`). |
| `standard_library_foundation.vs` | [Base de la biblioteca estándar](standard-library/foundation.md): utilidades y convenciones básicas del tiempo de ejecución. |
| `variant.vs` | [variant — Contenedor dinámico de valores](standard-library/variant.md): contenedores dinámicos de valores (`veroscript variant.vs`). |

## Muestras de configuración de host y enlaces

| Archivo | Tema principal |
| --- | --- |
| `workspace.analysis.sample.json` | Configuración de análisis del servidor de lenguaje. |
| `bindings.sample.json` | Catálogo mínimo de enlaces con el host. |

Pase el contenido de `workspace.analysis.sample.json` como `initializationOptions.veroscript` o `workspace/didChangeConfiguration.settings.veroscript`, o aplique los ajustes equivalentes en el IDE. El servidor de lenguaje no carga automáticamente este archivo. Establezca `bindingCatalogPaths` en la ubicación real del catálogo; utilice rutas absolutas al reenviar la configuración directamente.

Consulte las [notas del directorio de ejemplos](../../../Scripts/examples/README.md) para ver todas las convenciones de los ejemplos. Utilice la [referencia del lenguaje](language-reference/index.md) para las reglas del lenguaje, la [referencia de la biblioteca estándar](standard-library/index.md) para las firmas y la [referencia de la CLI](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) para las opciones.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/examples.md) · [de-DE](../de-DE/examples.md) · [es-ES](examples.md) · [fr-FR](../fr-FR/examples.md) · [it-IT](../it-IT/examples.md) · [ja-JP](../ja-JP/examples.md) · [ko-KR](../ko-KR/examples.md) · [pt-BR](../pt-BR/examples.md) · [ru-RU](../ru-RU/examples.md) · [zh-CN](../zh-CN/examples.md) · [zh-TW](../zh-TW/examples.md)
