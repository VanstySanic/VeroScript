# Stb

Las muestras binarias PGM/PPM se normalizan a RGBA8 utilizando `Maxval` (1–65535). Los máximos no válidos o las muestras fuera de 0–Maxval fallan sin modificar la salida. La decodificación de rango completo 255/65535 conserva su comportamiento anterior de cuantización y orden de bytes.

## Usar el servicio

`Stb::CreateImageService()` proporciona `image/stb`. PNG, JPEG, BMP, TGA y los demás formatos habilitados de `stb_image` se decodifican a sRGB RGBA8 con alfa directo; GIF proporciona su primer fotograma. La salida HDR/float está deshabilitada. Las filas BMP de arriba hacia abajo, el orden de bytes PGM/PPM de 16 bits y PNG CgBI se normalizan a ese contrato. Un fallo conserva la salida y se aplican los límites explícitos de decodificación.

Un servicio admite llamadas concurrentes con salidas/errores independientes y entrada inmutable durante cada llamada. Las compilaciones sin almacenamiento local de hilo para el decodificador serializan la decodificación entre instancias. Utiliza los enlaces de scripts de Image para `VS::Image`; el módulo opcional `VeroScriptStbModule` proporciona el proveedor, no esa API de scripts. Instala conjuntamente Image, Stb y sus componentes Bindings aplicables.

## SDK e integración

```cmake
find_package(VeroScriptStb 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Stb)
```

El SDK nativo se puede usar sin Core. Los enlaces de scripts y los proveedores nativos son opcionales y deben coincidir con la compilación real de Core, la ABI pública y la cadena de herramientas; una versión de producto coincidente por sí sola no es suficiente. Instala las dependencias nativas así como cualquier componente de Bindings solicitado.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/es-ES/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/es-ES/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Decodificación acotada de GIF animados (0.6.1)

`DecodeAnimated` decodifica imágenes GIF de múltiples fotogramas en `Image::FDecodedAnimatedImage` (fotogramas sRGB RGBA8 con alfa directo con retardos en milisegundos por fotograma y recuento de bucles) mientras aplica `FAnimatedDecodeOptions` (`MaxFrames`, `MaxTotalBytes` y `FrameOptions`). La función `Decode` de un solo fotograma continúa devolviendo el primer fotograma del GIF.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
