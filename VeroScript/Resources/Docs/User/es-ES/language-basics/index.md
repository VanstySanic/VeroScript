# Fundamentos del lenguaje

Esta sección describe las reglas básicas del lenguaje VeroScript por tema. Cada página cubre un tema relativamente independiente y utiliza ejemplos breves para definir la sintaxis y el comportamiento. Las API completas y los mecanismos del entorno de ejecución se documentan por separado.

## Código fuente, módulos y ámbito

- [Sintaxis básica](basic-syntax.md): archivos fuente, sentencias, bloques, identificadores y palabras clave.
- [Comentarios](comments.md): comentarios de una sola línea y de bloque.
- [Ámbito](scope.md): ámbitos de módulo, espacio de nombres, función y bloque.
- [Espacios de nombres](namespaces.md): declaraciones de espacios de nombres, nombres cualificados y `using namespace`.
- [El espacio de nombres `std`](standard-namespace.md): lista completa de tipos integrados, funciones del entorno de ejecución y alias de compatibilidad.
- [Módulos](modules.md): importaciones, exportaciones, reexportaciones de módulos e importaciones de paquetes de biblioteca.
- [Preprocesador](preprocessor.md): macros, compilación condicional, conversión a cadena, concatenación de tokens e inclusión de módulos.
- [Anotaciones y metadatos del código fuente](annotations.md): anotaciones prefijo en declaraciones, miembros de enumeración y parámetros, además de metadatos de reflexión.

## Valores y tipos

- [Literales](literals.md): enteros, valores de punto flotante, cadenas, cadenas anchas, booleanos y valores nulos.
- [Tipos de datos](data-types.md): tipos integrados, enteros de ancho fijo, contenedores e inferencia de tipos.
- [Tipos utilitarios de valor](value-utility-types.md): valores opcionales, referencias débiles, identificadores de estructuras compartidas y pares de entradas de mapa.
- [Variables](variables.md): declaraciones, inicialización, asignación definitiva, asignación y variables inferidas.
- [Constantes](constants.md): variables `const`, identificadores `const` de dos niveles y miembros constantes.
- [Declaraciones](declarations.md): `using`, `typedef Type Alias;`, alias de tipos genéricos, `= default` y `= delete`.
- [Estructuras](structs.md): tipos de valor, campos, métodos, construcción y semántica de copia de estructuras.
- [Clases](classes.md): identidad compartida, acceso a miembros, construcción, herencia y métodos virtuales.
- [Interfaces](interfaces.md): contratos de métodos, implementaciones predeterminadas, herencia de interfaces y conversiones.
- [Enumeraciones](enums.md): enumeradores, ámbito, tipos enteros subyacentes y valores de enumeración.
- [Arreglos](arrays.md): arreglos dinámicos, arreglos nativos de tamaño fijo, indexación e iteración por rango.
- [Contenedores](containers.md): mapas, conjuntos, colas, pilas, colas dobles y canales.
- [Cadenas](strings.md): `string`, `wstring`, operaciones con cadenas y funciones auxiliares de la biblioteca estándar.
- [Referencias](references.md): parámetros por referencia, referencias de solo lectura e iteración por rango con referencias.
- [Reflexión](reflection.md): `type<T>`, información de campos y métodos, información de enumeraciones y metadatos de declaración.
- [Miembros estáticos](static-members.md): tipos utilitarios estáticos, campos a nivel de tipo, métodos estáticos y almacenamiento independiente en tipos genéricos.

## Expresiones y operadores

- [Operadores](operators.md): aritméticos, de comparación, lógicos, a nivel de bits, de asignación y sobrecarga de operadores.

## Genéricos, funciones y flujo de control

- [Genéricos](generics.md): tipos genéricos, funciones genéricas, argumentos de tipo predeterminados y restricciones `where`.
- [Funciones](functions.md): declaraciones, parámetros, valores de retorno, valores predeterminados y sobrecargas.
- [Lambdas y valores de función](lambdas.md): tipos de función, expresiones lambda, capturas y parámetros por referencia.
- [Flujo de control](control-flow.md): condiciones, bucles, `switch`, saltos y retornos.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/index.md) · [de-DE](../../de-DE/language-basics/index.md) · [es-ES](index.md) · [fr-FR](../../fr-FR/language-basics/index.md) · [it-IT](../../it-IT/language-basics/index.md) · [ja-JP](../../ja-JP/language-basics/index.md) · [ko-KR](../../ko-KR/language-basics/index.md) · [pt-BR](../../pt-BR/language-basics/index.md) · [ru-RU](../../ru-RU/language-basics/index.md) · [zh-CN](../../zh-CN/language-basics/index.md) · [zh-TW](../../zh-TW/language-basics/index.md)
