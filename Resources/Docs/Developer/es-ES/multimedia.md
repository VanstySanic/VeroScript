# Mantenimiento multimedia

Esta guía compartida para responsables de mantenimiento define los límites de los proveedores y el procedimiento de verificación usado en todos los módulos multimedia. El comportamiento público y las API permanecen en la guía `User` de cada módulo; los detalles de implementación permanecen en su guía `Developer`.

Mantén los encabezados públicos independientes de tipos de terceros. Los contratos genéricos pertenecen a su módulo multimedia; las bibliotecas concretas y avisos originales pertenecen al backend seleccionado. Preserva los contratos de error/salida y propiedad al actualizar un proveedor. Recompila juntos proveedor y consumidor tras cualquier cambio de contrato de servicio o identidad de Core.

Usa el punto de entrada CMake del módulo y las pruebas registradas por su `CMakeLists.txt` cuando la ejecución esté permitida. Valida por separado los consumidores CMake instalados, los consumidores opcionales de script/proveedores nativos y cada plataforma declarada. Las comprobaciones estáticas de documentación o recursos no certifican renderizado, fuentes, dispositivos, destinos móviles ni integración con IDE. Mantén las mediciones temporales fuera de las guías `User`.

Conserva las licencias originales y los inventarios de fuentes fijadas de cada dependencia redistribuida. Los textos legales de terceros conservan su idioma original.

Para compilaciones desde el código fuente que activen enlaces de Core, sigue la [selección del Core SDK](../../../../VeroScript/Resources/Docs/Developer/es-ES/build-and-assets.md#source-core-sdk-selection).

## Guías de módulos

| Módulo | Uso | Mantenimiento |
| --- | --- | --- |
| VeroScriptPlatform | [User](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptGraphics | [User](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptAudio | [User](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptImage | [User](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptFont | [User](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptGui | [User](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptSdl3 | [User](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptStb | [User](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptFontBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptRmlUi | [User](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptMedia | [User](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptMediaGStreamer | [User](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptCEF | [User](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptWebView | [User](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptWebViewBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptGuiMedia | [User](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptGuiCEF | [User](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/es-ES/index.md) |
| VeroScriptGuiWebView | [User](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/es-ES/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/es-ES/index.md) |

La instalación agregada de componentes de GUI y base utiliza ámbitos `block(SCOPE_FOR VARIABLES ...)` de CMake 3.25+. Restaura cada selección de componente anidado propagando `CMAKE_INSTALL_MANIFEST_FILES` y `CMAKE_ABSOLUTE_DESTINATION_FILES`. Esto mantiene intactos la instalación de dependencias y su inventario de archivos entre componentes anidados de Gui/RmlUi/recursos; los consumidores de SDK instalados y el filtrado final de publicación siguen siendo comprobaciones independientes.

<!-- docs-navigation -->

---

[Mantenimiento de la documentación](index.md)

[en-US](../en-US/multimedia.md) · [de-DE](../de-DE/multimedia.md) · [es-ES](multimedia.md) · [fr-FR](../fr-FR/multimedia.md) · [it-IT](../it-IT/multimedia.md) · [ja-JP](../ja-JP/multimedia.md) · [ko-KR](../ko-KR/multimedia.md) · [pt-BR](../pt-BR/multimedia.md) · [ru-RU](../ru-RU/multimedia.md) · [zh-CN](../zh-CN/multimedia.md) · [zh-TW](../zh-TW/multimedia.md)
