# Frontend de C++, BindGen y Transpiler

## AST del frontend

`VeroScriptCppFrontend` analiza un subconjunto acotado de C++17 en un modelo estable de
tokens, ubicaciones de código fuente, atributos, tipos, parámetros, plantillas, registros,
enumeraciones, variables, funciones, alias `typedef`/`using` ordinarios, espacios de nombres
y cuerpos. Conserva
nombres cualificados, enlace C, calificadores de almacenamiento y semánticos, constructores,
destructores, `friend` y definiciones fuera de clase en el mismo archivo cuando son representables.

`FParseOptions` controla el manejo de includes/`#pragma`, directivas de preprocesador
desconocidas y análisis de cuerpos de funciones. `FTypeMapOptions` controla punteros de host sin procesar,
referencias rvalue, tipos de host y enumeración conocidos, parámetros de tipo conocidos
y alias de proyecto. Son opciones explícitas, no políticas globales ocultas.

El recopilador combina declaraciones compatibles y declaraciones adelantadas entre
entradas. También empareja una definición convencional de miembro fuera de clase de una
entrada con la declaración completa del registro en otra. Rechaza definiciones
duplicadas, rutas de entrada repetidas, colisiones de enlazado interno, espacios de nombres
anónimos, plantillas no admitidas y construcciones cuyo significado de propiedad o
flujo de control no puede preservarse.

## Generación del catálogo de bindings

BindGen emite JSON de catálogo de bindings legible por máquina. También puede emitir una referencia
de API para cada entrada y un manifiesto de proyecto. El catálogo autoritativo es el
combinado; las referencias de API son artefactos de revisión y no deben compilarse. Los atributos
estructurados, alias, identidad de enumeraciones, información de sobrecargas, indicadores de miembros y
documentación se conservan únicamente cuando el esquema del catálogo puede representarlos.

La generación de proyecto resuelve primero todas las declaraciones suministradas, asigna nombres
deterministas a los nombres base de entrada que colisionen y sustituye catálogo, referencias y
manifiesto como una única transacción.

## Transpiler de código fuente

Transpiler desciende únicamente construcciones con un significado directo en VeroScript. Emite
código fuente VeroScript y mapas de código fuente a nivel de declaración, y el modo proyecto emite un
módulo y un mapa por entrada además de un manifiesto. El código fuente generado se compila por defecto con el
compilador real de VeroScript. La propiedad no admitida, RTTI, acceso por punteros,
plantillas avanzadas, utilidades de `std` no admitidas y atributos no representables
fallan explícitamente.

Los miembros `operator()` y `operator[]` conservan sobrecargas y parámetros por referencia. La conversión de código fuente utiliza `T&` / `const T&` para firmas por referencia, incluidos retornos por referencia; los argumentos de operador enlazan referencias implícitamente según las reglas del núcleo. BindGen preserva los indicadores de operador y de parámetro por referencia, pero rechaza retornos nativos por referencia porque el catálogo de bindings actual no puede representar su almacenamiento y tiempo de vida.

<!-- docs-navigation -->

---

[Documentación de desarrollo](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/frontend-and-tools.md) · [de-DE](../de-DE/frontend-and-tools.md) · [es-ES](frontend-and-tools.md) · [fr-FR](../fr-FR/frontend-and-tools.md) · [it-IT](../it-IT/frontend-and-tools.md) · [ja-JP](../ja-JP/frontend-and-tools.md) · [ko-KR](../ko-KR/frontend-and-tools.md) · [pt-BR](../pt-BR/frontend-and-tools.md) · [ru-RU](../ru-RU/frontend-and-tools.md) · [zh-CN](../zh-CN/frontend-and-tools.md) · [zh-TW](../zh-TW/frontend-and-tools.md)
