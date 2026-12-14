# FontBackend

## Usar el servicio

`FontBackend::CreateFontService()` proporciona `font/font-backend`. FreeType carga fuentes, métricas y glifos A8/color; HarfBuzz modela formas contextuales, ligaduras, escritura, idioma y dirección. Cada cara es propietaria de sus bytes y sincroniza la mutación. Los objetos de servicio públicos no exponen tipos de FreeType ni de HarfBuzz.

Utiliza las fábricas nativas o la API de scripts de Font registrada con el backend `font-backend` en un host compatible. El proveedor mantiene un arrendamiento de módulo a través de las caras retenidas. Instala Font y FontBackend, además de los componentes opcionales del proveedor y de Bindings de Font cuando sea necesario. La fuente predeterminada y su licencia independiente pertenecen a Font. El análisis bidireccional de párrafos pertenece a `FTextLayout`; el soporte de modelado también depende de las fuentes seleccionadas.

## SDK e integración

```cmake
find_package(VeroScriptFontBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::FontBackend)
```

El SDK nativo se puede usar sin Core. Los enlaces de scripts y los proveedores nativos son opcionales y deben coincidir con la compilación real de Core, la ABI pública y la cadena de herramientas; una versión de producto coincidente por sí sola no es suficiente. Instala las dependencias nativas así como cualquier componente de Bindings solicitado.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/es-ES/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/es-ES/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

FontBackend es propietario de FreeType, HarfBuzz y SheenBidi, incluida la implementación del análisis de párrafos y los avisos originales. Las fábricas nativas CreateFontService() y CreateTextLayoutService() proporcionan servicios independientes de fuentes y de disposición de texto; ambos se registran bajo el backend font-backend cuando se compila el proveedor nativo opcional.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
