# Mantenimiento de VeroScriptRmlUi

## Propiedad del código fuente y verificación

Este módulo es propietario del adaptador de renderizado, disposición y entrada de GUI y de sus dependencias incluidas. Su superficie pública está declarada en [`Public/VeroScriptRmlUi.h`](../../../../Public/VeroScriptRmlUi.h); sus entradas específicas del módulo están en [`Resources/Tests`](../../../Tests).

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

La medición de texto utiliza cachés de contenido acotadas: los anchos incluyen los rangos de párrafo y línea, la dirección, el idioma, el espaciado, el kerning y la revisión de la cara de reserva; el análisis de párrafos también usa como clave el servicio real de disposición de texto. Recrear un propietario de párrafo inmutable no requiere un nuevo análisis. La caché de anchos por cara está limitada a 1,024 entradas / 512 KiB, y el análisis de párrafos a 2,048 entradas / 8 MiB de texto. La disposición completa de glifos, cursor y selección conserva la ruta normal de modelado.

Los contenedores verticales anidados de altura automática utilizan flujo en bloque con elementos de separación privados para evitar mediciones intrínsecas repetidas en disposiciones flex anidadas. Los hijos ocultos conservan su espacio; los hijos colapsados y flotantes no entran en este flujo. Las disposiciones horizontales, de cuadrícula, de ajuste, divisores y contenido editable conservan sus rutas especializadas. Los degradados lineales afines de dos paradas pueden usar colores de vértice; otros degradados conservan la rasterización. Los pases aislados de máscara de recorte usan objetivos temporales acotados y recurren al compositor general cuando el presupuesto es insuficiente. Las máscaras anidadas, suaves e inversas conservan la semántica source-over premultiplicada.

El análisis de párrafo más reciente permanece disponible mientras se mide, incluido un único párrafo mayor que el presupuesto de texto LRU; se reemplaza por el siguiente análisis de párrafo o se libera con los recursos de fuente.

<a id="native-provider-maintenance"></a>

El módulo opcional `VeroScriptRmlUiModule` proporciona el proveedor nativo de GUI y debe coincidir con la compilación de Core/Gui. Mantén sincronizados las cabeceras de RmlUi parcheadas localmente, la biblioteca compilada y el inventario de parches/avisos; no mezcles una compilación del sistema de RmlUi con estas cabeceras del adaptador. La ruta de datos del SDK nativo no requiere el proveedor opcional de enlaces de Core. Font, text-layout, Image y Graphics siguen siendo dependencias seleccionadas; el ciclo de vida de la instancia de servicio y los fallos del atlas siguen la guía pública de RmlUi. Preserva esos límites al modificar cachés de recursos o sincronización.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
