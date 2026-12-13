# Mantenimiento de VeroScriptFontBackend

## Propiedad del código fuente y verificación

Este módulo es propietario de los proveedores de modelado de fuentes, rasterización y análisis de texto bidireccional. Su superficie pública está declarada en [`Public/VeroScriptFontBackend.h`](../../../../Public/VeroScriptFontBackend.h); sus entradas específicas del módulo están en [`Resources/Tests`](../../../Tests).

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<a id="native-provider-maintenance"></a>

El módulo opcional `VeroScriptFontBackendModule` registra los servicios de fuentes y de disposición de texto por separado. Los hosts estáticos usan `veroscript_font_backend_query`; los hosts de extensiones dinámicas usan `veroscript_extension_query`. Valida cada servicio solicitado contra el propio contrato de Font antes de convertir el tipo. Las caras y los objetos de análisis retenidos deben mantener activo el arrendamiento del proveedor de forma independiente al identificador original del registro. Mantén aquí las entradas de FreeType/HarfBuzz/SheenBidi, los avisos y la compilación del proveedor nativo; Font es propietario de los contratos públicos, la fuente predeterminada y las pruebas independientes de contratos simulados.

## Compilación y ciclo de vida del proveedor

`VEROSCRIPT_BUILD_FONT_BACKEND` selecciona este módulo. `VEROSCRIPT_FONT_BACKEND_NATIVE_EXTENSION` compila su proveedor emparejado con Core; `VEROSCRIPT_FONT_BACKEND_STATIC_PROVIDER` selecciona su punto de entrada estático con nombre. Font es propietario de las interfaces genéricas y nunca descubre un backend concreto. Mantén aquí las caras de FreeType/HarfBuzz y el análisis de SheenBidi, las entradas fijadas y los recursos legales. Font y text-layout siguen siendo descriptores de servicio independientes, incluso cuando sus ID de backend coinciden.

Las pruebas de regresión de scripts enlazan explícitamente con el `VeroScriptBytecodeVm` correspondiente y utilizan su fábrica pública. Retén caras, objetos de análisis e instantáneas de disposición por separado tras liberar los identificadores del registro al comprobar los arrendamientos de módulos. Comprueba las compilaciones solo nativas y emparejadas con Core, el aislamiento de dependencias y los consumidores de SDK reubicados cuando se permita la ejecución; registra los fallos reales y los objetivos omitidos.

[Contratos públicos de fuentes y disposición](../../../../../../VeroScriptFont/Resources/Docs/User/es-ES/index.md) · [Mantenimiento del consumidor GUI](../../../../../../VeroScriptGui/Resources/Docs/Developer/es-ES/index.md#gui-text-layout-maintenance)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
