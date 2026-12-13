# Compilación y recursos en tiempo de ejecución del núcleo

[Backends de VM reemplazables](vm-backends.md)

## Destino de compilación

Consulte [Backends de VM reemplazables](vm-backends.md#vm-provider-assembly).

## Dependencia de recursos

El destino depende de `VeroScriptRuntimeAssets`. Prepara los catálogos con el perfil de despliegue compartido `Resources/Tools/CMake/VeroScriptLocalization.cmake`, elimina archivos JSON de catálogo obsoletos, copia los catálogos modificados y copia los archivos de la biblioteca estándar al directorio de salida en tiempo de ejecución. La dependencia explícita también se aplica a destinos de prueba individuales para que sus recursos de catálogo reflejen el código fuente actual.

El cargador de configuraciones regionales acepta `VERO_LOCALIZATION_DIR` y luego busca raíces desplegadas y del árbol de código fuente; consulte [Localización de diagnósticos](localization-and-resources.md) para el orden exacto. Un árbol válido requiere una línea base `en-US`, directorios de cultura BCP 47 canónicos cualificados e identificadores de mensaje únicos. Los archivos y claves traducidos pueden ser subconjuntos del inglés y recurrir a esa línea base. Los módulos y las raíces de biblioteca estándar pueden fusionar catálogos válidos sin sobrescribir identificadores existentes. Los idiomas disponibles se descubren a partir de los catálogos cargados.

## Compatibilidad

El comportamiento público de bytecode, paquetes, diagnósticos, enlaces con el host y configuración regional es independiente de si asmjit está habilitado. Las hojas nativas específicas de arquitectura deben describirse como capacidades de ejecución, no como una nueva versión del lenguaje o del bytecode.

## Infraestructura de compilación y extensión de catálogos de origen

El repositorio independiente es propietario de las utilidades bajo `Resources/Tools/CMake`; utilice estas rutas directamente desde la raíz del repositorio, sin un prefijo `Script/`. `InitializeModuleFromEnvironment` está declarada en la API pública de configuración regional y utiliza una ruta relativa al módulo fuente descubierto, por ejemplo `VeroScriptTooling` o `Extensions/Language/Cpp/VeroScriptCpp`. Fusiona sin sobrescribir identificadores existentes únicamente cuando el núcleo seleccionó catálogos de origen. Una sustitución explícita de catálogos limpia ese estado de descubrimiento de origen. `VeroScriptLocaleSourceTests` verifica el descubrimiento de módulos renombrados y la extensión de catálogos de módulo.

- [Recursos de localización y despliegue](localization-and-resources.md)

<a id="source-core-sdk-selection"></a>

## Selección del SDK del núcleo para compilaciones desde código fuente de adaptadores

Json y la familia Network utilizan `vs_select_source_core` para enlaces de script. Esta utilidad también da servicio a las integraciones del núcleo en Image, Font, Stb, FontBackend, Gui y RmlUi. Sin un requisito explícito, la utilidad usa como mínimo la versión nativa declarada en `VeroScriptVersion.h`. Comprueba primero un destino Core existente. Si la compilación no tiene un destino Core, busca un SDK instalado utilizando la versión nativa registrada por ese SDK.

Para compilaciones desde código fuente de los enlaces de Json, Network, Http, WebSocket, P2P, Boost, Curl y DataChannel, una variable `VEROSCRIPT_<MODULE>_CORE_REQUIREMENT` no establecida o vacía exige la versión nativa exacta del núcleo indicada en `VeroScriptVersion.h` (`0.7.1` en este código fuente). Para una compilación de desarrollo independiente, utilice el nombre del módulo en mayúsculas, como `VEROSCRIPT_JSON_CORE_REQUIREMENT`, para establecer una versión exacta (`0.7.1`), un mínimo (`>=0.7.1`) o un rango (`>=0.7.1 <0.8.0`). El límite superior es exclusivo. Borre el valor en caché o establézcalo en una cadena vacía para restaurar el valor predeterminado exacto. El destino Core seleccionado debe proporcionar su contrato nativo e identidades de implementación.

Las exportaciones instaladas de Bindings fijan la versión de producto del SDK del núcleo seleccionada. Las exportaciones de Json y de la familia Network también comprueban la identidad de implementación del núcleo. El scripting de GUI también utiliza el SDK de tiempo de ejecución de C++ compilado con ese núcleo y registra la versión de producto propia del SDK de C++. La reutilización en tiempo de ejecución de un paquete dinámico compatible se comprueba por separado frente a su `requires.core`, ABI de destino y dependencias. Los módulos instalables oficiales utilizan la versión exacta de lanzamiento del núcleo en `requires.core` y fijan la compilación correspondiente del núcleo en `target.coreBuild`.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/build-and-assets.md) · [de-DE](../de-DE/build-and-assets.md) · [es-ES](build-and-assets.md) · [fr-FR](../fr-FR/build-and-assets.md) · [it-IT](../it-IT/build-and-assets.md) · [ja-JP](../ja-JP/build-and-assets.md) · [ko-KR](../ko-KR/build-and-assets.md) · [pt-BR](../pt-BR/build-and-assets.md) · [ru-RU](../ru-RU/build-and-assets.md) · [zh-CN](../zh-CN/build-and-assets.md) · [zh-TW](../zh-TW/build-and-assets.md)
