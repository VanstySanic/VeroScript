# Image

## Usar el servicio

`Image::IService::Decode` produce sRGB RGBA8 con alfa directo empaquetado de forma compacta; una decodificación fallida conserva el resultado anterior. `Image::Validate` comprueba las dimensiones y el tamaño del búfer. `FDecodeOptions` toma por defecto 16,384 por dimensión, 16,777,216 píxeles y 64 MiB de bytes de origen. El llamador es propietario de la búsqueda de recursos, el almacenamiento en caché y la carga en GPU. Contrato: `image` / `veroscript.image` / `0.1.0`.

Un proveedor como `stb` proporciona el decodificador. Con los enlaces de Image registrados, usa `VS::Image::Service::Create("stb").Load("image.png")` o `Decode(bytes)`. Los tamaños e índices en scripts son `int64`; el adaptador de scripts aplica los límites predeterminados, incluso antes de copiar una cadena de origen sobredimensionada. Un lector inyectado resuelve los recursos; sin uno, las rutas de archivo usan el directorio de trabajo del proceso.

## SDK e integración

```cmake
find_package(VeroScriptImage 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Image)
```

El SDK nativo se puede usar sin Core. Los enlaces de scripts y los proveedores nativos son opcionales y deben coincidir con la compilación real de Core, la ABI pública y la cadena de herramientas; una versión de producto coincidente por sí sola no es suficiente. Instala las dependencias nativas así como cualquier componente de Bindings solicitado.

- [Image](index.md) · [Font](../../../../../VeroScriptFont/Resources/Docs/User/es-ES/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Decodificación SVG estática en el host e imágenes animadas acotadas (0.6.1)

- **Decodificación SVG estática en RGBA8 en el host (`IMG-01`)**: Los hosts pueden suministrar una devolución de llamada personalizada `FImageDecoder` (usada por las rutas `DecodeImage` de GUI/RmlUi) para rasterizar activos SVG estáticos en sRGB RGBA8 con alfa directo dentro de los límites de `FDecodeOptions`; devolver `false` con un error vacío delega los formatos no reconocidos al decodificador `IService` predeterminado.
- **Decodificación animada multifotograma acotada (`IMG-02`)**: `IService::DecodeAnimated` decodifica imágenes animadas en `FDecodedAnimatedImage` (`Width`, `Height`, `LoopCount`, `bAnimated`, `Frames` con RGBA8 + `DelayMilliseconds`), validado por `Image::ValidateAnimated` frente a `FAnimatedDecodeOptions` (`FrameOptions`, `MaxFrames = 1024`, `MaxTotalBytes = 128 MiB`). Un fallo conserva el parámetro de salida; GUI reproduce los fotogramas decodificados mediante `Gui::FAnimatedImagePlayer`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
