# Mantenimiento de VeroScriptFont

## Propiedad del código fuente y verificación

Este módulo es propietario de los contratos de fuentes, modelado y disposición de texto. Su superficie pública está declarada en [`Public/VeroScriptFontLayout.h`](../../../../Public/VeroScriptFontLayout.h); sus entradas específicas del módulo están en [`Resources/Tests`](../../../Tests).

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<a id="font-layout-maintenance"></a>

Las disposiciones inmutables retienen su texto y el servicio seleccionado. Su caché sincronizada de segmentos de línea guarda como máximo cuatro análisis inmutables; los fragmentos con estilo seleccionan los segmentos lógicos que se intersecan. Omite la validación UTF-8 solo cuando una disposición validada es propietaria del búfer y la longitud exactos. Preserva la validación de rangos de clústeres y el orden de glifos en el modelado de reserva. `VeroScriptFontContractTests` y `VeroScriptFontLayoutContractTests` usan simulaciones sin un proveedor concreto; las pruebas de corpus y scripts del backend pertenecen a FontBackend. Los enlaces deben seleccionar una VM explícitamente en lugar de depender de cabeceras de prueba privadas de Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
