# Mobile — Documentación para desarrolladores

Mantén el despacho de interfaz de usuario y el ciclo de vida de la aplicación en el adaptador o host de la plataforma; Core sigue siendo independiente de la plataforma. Las compilaciones solo integradas excluyen la CLI/herramientas de escritorio y los exportadores de lenguajes. Interop estático pertenece al grafo de dependencias desde código fuente o al archivo iOS combinado; el paquete Interop de escritorio sigue siendo compartido. La identidad de plataforma debe distinguir Android/Linux, iOS/macOS y dispositivo/simulador. Que una plataforma esté permitida no demuestra que un backend esté compilado/seleccionado ni la aceptación en dispositivo. Prueba importaciones de recursos, invalidación/corrupción de caché, límites de entrada/salida, cancelación y destrucción.

```text
cmake -S . -B build/embedded -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF -DBUILD_TESTING=ON
cmake --build build/embedded --config Release --target VeroScriptMobileTests
```

`package-veroscript-mobile.py` produce una salida experimental separada y rechaza un destino existente; no publica en la colección de lanzamientos de escritorio.

Las versiones de herramientas y la aceptación específica de plataforma se mantienen en [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/es-ES/index.md) e [iOS](../../../../../VeroScriptIOS/Resources/Docs/Developer/es-ES/index.md).

[Documentación para usuarios](../../User/es-ES/index.md)


## Recursos móviles y localización

<a id="mobile-localization"></a>

El perfil de localización `mobile` ensambla Core, Session de C++, Interop y `Extensions/Platform/Mobile/VeroScriptMobile/Resources/Localization`; excluye los catálogos de Tooling/UI de escritorio. Gradle de Android prepara catálogos idénticos en los activos del AAR y el empaquetador verifica los bytes exactos y el inventario. iOS los copia a `assets/localization`. Las aplicaciones los desempaquetan y cargan explícitamente antes de seleccionar un idioma; el despliegue no debe introducir detección por entorno ni búsqueda automática de recursos en móvil. Los paquetes móviles contienen archivos funcionales, recursos en tiempo de ejecución y avisos legales. Omiten README, manuales y ejemplos; obtén la documentación para usuarios integrada desde la distribución independiente de Resources. Las rutas de recursos nativos y los requisitos de aceptación en dispositivo no cambian.

`TranslateMessage` de Mobile delega a través de la ABI pública de C. La propiedad de los búferes de traducción y el comportamiento ante errores se especifican en [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/es-ES/abi-and-lifetime.md); la codificación JNI de Android se mantiene en [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/es-ES/index.md).

Las huellas de implementación de Core y AOT de destino incluyen `Shared/Private/VeroScriptFloatParsing.h`, `VeroScriptFloatFormatting.h` y `VeroScriptJsonString.h`. Las distribuciones fuente de Python incluyen todas las entradas `Shared/Private` necesarias, incluido `VeroScriptDarwinPaths.h` para el runtime de Application/paquetes. El resumen fuente de Python para Android también cubre Application y sus fuentes en C. Estas son entradas privadas de compilación, no encabezados públicos del SDK ni evidencia de aceptación en dispositivo.

<a id="mobile-execution-worker"></a>

`Private/VeroScriptMobile.cpp::WithCompilerStack` comprueba la pila del llamador en Android/Apple. Por debajo de 8 MiB crea un pthread de 8 MiB y lo une síncronamente; en caso contrario, la ejecución permanece en el llamador. El hilo de trabajo es propietario de la creación, ejecución y destrucción de toda la FSession, no solo del análisis. Captura las excepciones y las vuelve a lanzar tras el join. Preserva la limpieza del puntero de sesión activa bajo el mutex de cancelación antes de la destrucción de la sesión y la limpieza del estado de ejecución exterior en cada salida. Las llamadas directas a FSession no usan este auxiliar; el host proporciona su pila. El presupuesto no eleva los límites de anidamiento del lenguaje, profundidad de llamada ni ejecución. Prueba entradas válidas con pila pequeña, diagnósticos de límite del analizador, propagación de excepciones, cancelación y reutilización. El entorno de pruebas de Android incluye recuperación de anidamiento acotado; las regresiones de Apple fijan explícitamente la pila del llamador en 512 KiB.

<a id="mobile-message-coverage"></a>

Mantén completo el catálogo de Mobile para errores de sesión/ejecutor de C++, validación AOT/Java de Android y errores de fábrica/backend de iOS. La validación nativa en C++ y Java usa los puntos de entrada de traducción existentes; JNI/NSError traducen las excepciones del adaptador en su frontera. Para std::system_error, traduce el contexto del proyecto sin sustituir su código/categoría de error; el sufijo del SO sigue el idioma de la biblioteca del sistema. Los fallos de recursos conservan el respaldo existente. Las claves de catálogo y los conjuntos de marcadores de posición deben coincidir en todos los idiomas registrados.

Los hosts desde código fuente puros de Core/C++/C pueden deshabilitar los adaptadores con `VEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF`. `VEROSCRIPT_INTEROP_STATIC=ON` es una opción de compilación desde fuente/móvil estática, no un cambio en la distribución compartida de Interop de escritorio.

Un SDK móvil oficial registra las versiones exactas `bundledNativeVersions` procedentes de las exportaciones CMake instaladas. El mapa de componentes debe coincidir en todas las porciones. La versión de un componente puede diferir de la publicación del SDK contenedor o de la versión de Core.

Las exportaciones del SDK móvil de Core con el contrato de extensión nativa proporcionan la versión nativa y las identidades de compilación para la selección de fuentes en CMake. C++ e Interop resuelven `VeroScriptBytecodeVm` en la versión exacta del producto VM seleccionada por `VS_VEROSCRIPT_VM_VERSION`. Los destinos móviles importados rechazan una identidad fuente de Core o una versión de componente en conflicto dentro de la misma configuración CMake. [Selección del SDK de Core](../../../../../../../../VeroScript/Resources/Docs/Developer/es-ES/build-and-assets.md#source-core-sdk-selection)

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
