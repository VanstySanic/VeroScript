# Cadena de herramientas y contrato de paquetes de C#

## Límites estrictos de las herramientas

Cuando existe un punto de entrada, el transpilador de C# reduce el seleccionado por el compilador de C#, no una heurística basada en el nombre de la clase. Solo acepta `static void Main()` o `static int Main()` sin parámetros declarados en un tipo estático; los puntos de entrada ambiguos, con argumentos o en contenedores de instancia fallan con `VSCT2001`. BindGen rechaza los indexadores de C# porque Binding Catalog v1 no tiene reducción para índices del host. Ninguna herramienta omite silenciosamente una entrada o un miembro no admitidos, y la generación confirma su salida únicamente cuando la validación tiene éxito.

## Marcos y SDK

`VeroScriptCSharp` tiene como destino `net8.0` y `net9.0`, usa la versión de lenguaje C# 12.0, genera documentación XML y habilita la validación de API del paquete. El paquete de tiempo de ejecución es `VeroScript.CSharp`. CMake comprueba el SDK de .NET instalado antes de compilar y ejecuta las pruebas administradas para ambos marcos de destino.

Los proyectos del frontend de C#, el transpilador y BindGen también tienen como destino `net8.0` y `net9.0`. Sus herramientas de tiempo de compilación requieren un SDK de .NET 9.0 o posterior en la cadena de herramientas de CMake actual. Este es un requisito previo de compilación de herramientas y no debe confundirse con los marcos de destino admitidos por el paquete de tiempo de ejecución. Las herramientas empaquetadas de línea de comandos utilizan avance de versión de tiempo de ejecución `Major` cuando no está instalado el tiempo de ejecución .NET 8 o 9 solicitado, lo que les permite ejecutarse en un tiempo de ejecución principal compatible más reciente.

## Contenido del paquete

El `.nupkg` de tiempo de ejecución contiene los ensamblados administrados net8.0/net9.0, la documentación XML de la API, los objetivos de integración `buildTransitive` y la licencia. Los símbolos de depuración se distribuyen por separado en `.snupkg`. Los archivos fuente README.md, API.md y MOBILE.md no se empaquetan; obtén las guías de uso en la documentación independiente de Resources. El tiempo de ejecución nativo de Interop sigue siendo una entrada de despliegue del host. CMake instala las salidas administradas específicas de cada marco y los paquetes NuGet generados en el área de paquetes del SDK.

## Paquetes fuente de C# AOT

`VeroScriptCSharpAot` expone tanto una única unidad de compilación C# generada como un `FCSharpAotSourceBundle` determinista. Un paquete fuente contiene archivos fuente relativos para el soporte de tiempo de ejecución, el programa reducido y el punto de entrada, junto con un proyecto SDK y un `ManifestJson` legible por máquina. `BuildCSharpSourceBundle` empaqueta código C# ya emitido sin reescribir el código fuente generado.

Los puntos de entrada de origen, archivo y programa verificado aceptan los mismos controles del cargador: rutas de importación, rutas de importación implícita, `Defines`, política de importaciones circulares y política de acceso a nivel de proyecto. Las sobrecargas con opciones transportan además el catálogo del host y los ajustes de generación de código. Un fallo en la carga, la comprobación semántica, el paso de reducción o la construcción del paquete debe devolver un error sin un paquete parcial listo para compilar. Las rutas relativas y los campos del manifiesto forman parte del contrato de salida, no son texto de presentación y nunca deben localizarse.

## Comprobaciones del registro generado

El empaquetado de BindGen incluye generación de catálogos, compilación del registro generado y pruebas de tiempo de ejecución, pruebas de importación de catálogos en C++ y verificación de paquetes. Un cambio en el código fuente C# generado o en la forma del catálogo queda incompleto hasta que todos los consumidores de registro generado sigan compilando y ejecutándose.

## Transpilación de código fuente

`VeroScript.CSharpTranspiler` y `VeroScript.CSharpTranspiler.Tool` proporcionan una conversión estricta de C# a VeroScript. El modo proyecto resuelve todos los archivos fuente como una única compilación de Roslyn, emite importaciones semánticas entre archivos, mapas de origen y un manifiesto determinista, y confirma el conjunto de salida de forma atómica. Las fuentes generadas son compiladas de forma predeterminada por el validador real de VeroScript.

## Avisos de dependencias de herramientas

Las salidas del frontend de C#, la CLI de BindGen y la CLI del transpilador conservan los avisos originales de Roslyn bajo `licenses/`; el NuGet del frontend y ambos paquetes de herramientas .NET también los incluyen. Estos complementan el aviso MIT del proyecto. Al cambiar la versión de Roslyn, actualiza las [fuentes de avisos](../../../Licenses/README.md) y conserva completos `Roslyn-LICENSE.txt` y `Roslyn-ThirdPartyNotices.rtf`, incluida la codificación RTF. La verificación de paquetes los compara con los avisos fuente. No localices el texto de licencias de terceros.

## Aridad genérica de contenedores estándar

Consulta [Frontend de C# — Aridad genérica de contenedores estándar](../../User/es-ES/frontend.md#container-mapping-arity).

## Reducción de enteros y límites numéricos

El transpilador preserva la suma, resta, multiplicación, negación, incrementos, asignaciones compuestas y conversiones integrales sin comprobación predeterminadas mediante desbordamiento cíclico al ancho resuelto. Los recuentos de desplazamiento se enmascaran a 31 o 63. Las asignaciones compuestas evalúan el destino y su valor anterior una sola vez antes del operando derecho; las propiedades automáticas se emiten como campos. La división y el resto de enteros lanzan excepciones de script capturables para divisores cero y para el desbordamiento de mínimo con signo entre -1. Las constantes `double` con valor entero conservan el tipo flotante. Las pruebas de paridad de ejecución CLR/VeroScript cubren estos límites.

Consulta [Transpilador de C# — Reducción de enteros y límites numéricos](../../User/es-ES/transpiler.md#numeric-and-console-boundaries).

La puerta de validación del paquete de herramienta instala el transpilador y lo usa para generar código fuente, validarlo con el compilador real y ejecutarlo. Comprueba la división/resto sin signo, el desbordamiento cíclico con signo, el texto booleano y el comportamiento de saltos de línea, la división por cero capturable y el rechazo de constantes de cadena con comprobación no admitidas incluso cuando la validación está deshabilitada.

Las conversiones de punto flotante a entero en C# AOT truncan hacia cero y comprueban el valor binario frente al rango de destino antes de convertir. Conservan los valores enteros de 64 bits representables sin redondeo decimal. Los destinos sin signo rechazan entradas negativas, incluidas fracciones negativas; NaN, infinito y valores fuera de rango fallan. Las comprobaciones de regresión cubren los límites enteros en ejecución administrada y NativeAOT.

Consulta [C# AOT — Elección entre C# AOT o el SDK de C#](../../User/es-ES/aot.md#aot-floating-conversions).

El transpilador de C# aplica las promociones de operandos de Roslyn antes de las comparaciones mixtas entre enteros y flotantes, preservando el redondeo de `float` en C# antes de la comparación del núcleo.

Las ramas condicionales numéricas aplican las conversiones implícitas seleccionadas por Roslyn, preservando los anchos enteros y el redondeo flotante; solo se evalúa la rama seleccionada. Las conversiones no constantes de entero de 64 bits a flotante también se rechazan dentro de las ramas condicionales.

Consulta [Tiempo de ejecución de C# y adaptador de Interop — Liberación de invocables retenidos](runtime-and-interop.md#managed-marshalling-maintenance).

[Android e iOS / MAUI](../../User/es-ES/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

El empaquetado con soporte móvil utiliza este mismo proyecto y la misma identidad de paquete: `VeroScriptIncludeMobile=true` incluye los destinos de escritorio .NET 8/9 y ambos destinos móviles .NET 10 para Android/iOS con el SDK nativo verificado.

Cuando se eliminan implementaciones no utilizadas importadas mediante `core.vs`, las llamadas de bytecode resueltas retienen las dependencias ejecutables, los cuerpos genéricos retienen sus dependencias de símbolos libres y las dependencias de tipo se recopilan a partir de declaraciones y expresiones del AST con ámbito, resolviendo los nombres de tipos públicos mediante la tabla de alias de Core. Llamadas como `std::sqrt`, `std::algorithm::sort` y tipos como `std::delegate` retienen sus implementaciones requeridas. Los nombres locales, nombres de miembros de instancia y contenidos ordinarios de cadenas no se tratan como referencias a funciones globales.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](../de-DE/toolchain-and-packaging.md) · [es-ES](toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](../it-IT/toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](../pt-BR/toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
