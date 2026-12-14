# Font

## Usar el servicio

`Font::IService` es propietario de los bytes de fuente cargados a través de sus caras; `IFace` proporciona metadatos, métricas, modelado y rasterización. Las posiciones modeladas usan unidades de píxel con signo 26.6 y los clústeres conservan los desplazamientos de bytes UTF-8 originales. `FShapeOptions` toma por defecto 16 píxeles, dirección automática, kerning habilitado y el rango completo de bytes. Los mapas de bits contienen cobertura A8 o sRGB RGBA8 premultiplicado, lo cual difiere de la salida de Image. Contrato: `font` / `veroscript.font` / `0.1.2`.

Pasa un `ITextLayoutService` explícito como primer argumento a `FTextLayout::Create(service, text, direction, error)`. Font es propietario de las interfaces genéricas de servicio y análisis; el módulo independiente FontBackend proporciona `CreateTextLayoutService()` mediante SheenBidi 3.0.0 / Unicode 17.0.0. Su contrato de servicio es `text-layout` / `veroscript.text-layout` / `0.1.0`. Conserva la instancia del servicio en la identidad de la caché de disposición; el ID del backend por sí solo no es suficiente.

`FTextLayout::Create(service, text, direction, error)` analiza texto lógico inmutable a través del servicio de disposición seleccionado explícitamente. `GetVisualRuns` aplica el ordenamiento bidireccional específico de línea; una línea debe permanecer en un solo párrafo y comenzar/terminar en límites UTF-8. `ShapeLine` retiene el contexto circundante y devuelve clústeres visuales y paradas de cursor. El llamador sigue seleccionando los saltos de línea y es propietario de los atlas y recursos de GPU. `ShapeWithFallback` retiene las caras seleccionadas. La fuente latina predeterminada Lato se registra como `Vero Sans`; otras escrituras requieren fuentes suministradas adecuadas. Los scripts registrados usan `VS::Font::Service::Create("font-backend").LoadDefault()`; las posiciones en scripts están en píxeles.

## SDK e integración

```cmake
find_package(VeroScriptFont 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Font)
```

El SDK nativo se puede usar sin Core. Los enlaces de scripts y los proveedores nativos son opcionales y deben coincidir con la compilación real de Core, la ABI pública y la cadena de herramientas; una versión de producto coincidente por sí sola no es suficiente. Instala las dependencias nativas así como cualquier componente de Bindings solicitado.

- [Image](../../../../../VeroScriptImage/Resources/Docs/User/es-ES/index.md) · [Font](index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

`ShapeLine` aplica el espaciado entre letras una vez en el último glifo de cada clúster visible; las métricas de glifo devueltas conservan sus avances originales. Una coordenada X del cursor es un punto final lógico de la pluma, no un borde de cuadro delimitador visual. El espaciado negativo puede colocar ese punto final dentro de la envolvente visual de un clúster.

<a id="font-layout-boundaries"></a>

La dirección automática de párrafo utiliza su primer carácter fuerte; izquierda a derecha o derecha a izquierda explícito fija la dirección base. Los segmentos visuales de línea siguen UAX #9 L1/L2 después del ajuste de línea. `FTextLine` expone glifos en orden visual, rangos lógicos de clústeres de bytes y paradas de cursor; un límite de dirección puede tener dos posiciones de cursor seleccionadas por afinidad. Los clústeres invisibles de solo formato conservan puntos finales lógicos de cursor sin glifos ni espaciado. Mantén lógicos el texto y los desplazamientos del portapapeles. Aunque `VeroScriptFontGrapheme.h` proporciona consultas O(1) de límites de grafemas UAX #29 (`FONT-01`), los cursores precisos internos a ligaduras, el ajuste de línea y la alineación siguen siendo responsabilidades del host.

## Límites locales O(1) de grafemas y avisos de Unicode 17.0.0 (0.6.1)

- **Consultas locales O(1) de grafemas UAX #29 (`FONT-01`)**: `VeroScriptFontGrapheme.h` expone `kGraphemeUnicodeVersion` (`"17.0.0"`), `FindGraphemeBoundaries`, `IsGraphemeBoundary`, `NextGraphemeBoundary`, `PrevGraphemeBoundary` y `SnapToGraphemeBoundary` usando ventanas locales de contexto hacia atrás y hacia adelante para que las consultas individuales de cursor o edición sigan siendo O(1) en textos grandes (hasta 1 MiB). Para consultas repetidas sobre una instantánea UTF-8 fija, `FGraphemeBoundaryIndex` precalcula los límites para búsquedas O(log N).
- **Avisos de derechos de autor y licencia de Unicode 17.0.0 (`REL-02`)**: Los archivos fuente y los archivos binarios del SDK de Font que contienen las tablas de grafemas generadas de Unicode 17.0.0 incluyen el aviso completo de derechos de autor y licencia de Unicode.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
