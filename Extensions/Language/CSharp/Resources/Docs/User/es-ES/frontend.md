# Frontend de C#

`VeroScriptCSharpFrontend` es el frontend semántico de declaraciones de C# utilizado por el generador de enlaces de C#. Emplea Roslyn internamente, pero publica un modelo de declaraciones propiedad de VeroScript, de modo que los consumidores no dependen de la sintaxis de Roslyn ni del ciclo de vida de sus objetos semánticos en su frontera pública.

## Modelo de declaraciones

El frontend acepta varios archivos fuente y registra declaraciones parciales, espacios de nombres, clases, estructuras, interfaces, registros, enumeraciones, delegados, campos, propiedades, eventos, constructores, métodos, operadores, atributos, documentación XML, forma de tipos genéricos, ubicaciones de origen y metadatos de parámetros y retornos `ref`/`in`/`out`. Los ID de diagnóstico y las ubicaciones de origen de Roslyn se conservan para las herramientas posteriores.

El mapeo de tipos cubre primitivas de C#, arreglos unidimensionales, `List<T>`, `Dictionary<TKey,TValue>`, `SortedDictionary<TKey,TValue>`, `HashSet<T>`, `Queue<T>`, `Stack<T>`, enumeraciones declaradas y tipos del host explícitamente conocidos. Los tipos anulables, punteros, delegados, `dynamic`, tipos no resueltos y parámetros de tipo abiertos fallan de forma cerrada en lugar de perder su semántica.

La accesibilidad de las propiedades y de los tipos anidados se evalúa de forma independiente. Los tipos base implícitos del CLR se distinguen de la herencia escrita por el usuario para que un consumidor de enlaces no exponga mutaciones privadas ni confunda `System.ValueType` con una clase base del host.

## Relación con BindGen y el transpilador

Este módulo es una biblioteca semántica de tiempo de compilación, no el SDK de tiempo de ejecución administrado ni un motor de ejecución de VeroScript. `VeroScriptCSharpBindGen` consume su modelo para producir Binding Catalogs, código fuente de registro en vivo y código fuente de puente AOT. `VeroScriptCSharpTranspiler` consume el mismo modelo para la conversión estricta de código fuente de C# a VeroScript y para mapas de origen. Roslyn es una dependencia de compilación y herramientas únicamente del frontend; el SDK de tiempo de ejecución sigue sin dependencias y es compatible con NativeAOT.

Usa el frontend directamente cuando una herramienta de compilación necesite estructura de declaraciones o diagnósticos de código fuente. Usa la CLI de BindGen cuando el resultado deba ser consumido por la compilación de VeroScript o el registro del host.

## Aridad genérica de contenedores estándar

<a id="container-mapping-arity"></a>

El mapeo de contenedores estándar requiere la aridad genérica declarada: un argumento para `List<T>`, `HashSet<T>`, `Queue<T>` y `Stack<T>`, y dos para `Dictionary<TKey,TValue>` y `SortedDictionary<TKey,TValue>`. Un tipo personalizado con el mismo nombre y distinta aridad no se convierte en un contenedor integrado mal formado; necesita un mapeo explícito de host conocido o falla con `VSCF2008`.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
