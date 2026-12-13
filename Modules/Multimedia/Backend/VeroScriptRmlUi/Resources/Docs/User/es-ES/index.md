# RmlUi

## Usar el servicio

`RmlUi::CreateBackend` adapta árboles de GUI al renderizador Graphics. Un host nativo proporciona tanto servicios de fuentes como de disposición de texto, además de Image a menos que suministre un decodificador para imágenes cargadas. El renderizado toma prestado un dispositivo y exactamente un destino de superficie/textura; el modo explícito solo de disposición no requiere ningún destino de renderizado. Sincroniza y actualiza correctamente antes de renderizar. El servicio de GUI `gui` / `veroscript.gui` usa la versión de interfaz de la compilación de Gui.

El adaptador admite disposición tipada, texto, controles básicos, entrada y las capacidades de composición de Graphics que declara. ML/CSS usan el frontend de GUI, no CSS arbitrario de navegador ni RML nativo. Cierra el backend en su hilo propietario y recoge las retiradas diferidas antes de cerrar los recursos prestados. Una limpieza fallida retiene los recursos para reintentarlo. Las capacidades y límites de disposición/renderizador/fuentes forman parte de los proveedores nativos seleccionados; instalar un complemento de editor no los suministra.

## SDK e integración

Para un proyecto CMake de escritorio, apunta CMake a un conjunto coincidente de SDK de RmlUi y Gui instalados. Para una actualización desde el código fuente, recompila RmlUi y sus dependencias contra el SDK seleccionado.

```cmake
find_package(VeroScriptRmlUi CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::RmlUi)
```

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/es-ES/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/es-ES/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

<a id="composition-resources"></a>

## Composición y límites de recursos

RmlUi admite máscaras anidadas/inversas, capturas de capas, opacidad, brillo, contraste, inversión, escala de grises, saturación, sepia, rotación de tono, desenfoque y sombra paralela. Las máscaras y los filtros requieren soporte de composición de Graphics; las operaciones no admitidas informan errores. El sigma de desenfoque es como máximo de 64 píxeles y el sigma de sombra paralela es como máximo de 64/3 píxeles. Los degradados se rasterizan una vez por geometría en texturas en caché, limitadas a 8192 por dimensión y 16,777,216 píxeles.

Las identidades de recursos cargados son inmutables. Las imágenes faltantes o no válidas producen errores de actualización/renderizado; utiliza una nueva identidad o recrea el contexto después de reemplazar los bytes fallidos. La entrada de imagen está limitada a 64 MiB, las imágenes decodificadas a 16,384 por dimensión y 16,777,216 píxeles, y los datos de fuentes personalizadas retenidos a 128 MiB en total. El lector estándar `ReadGuiResourceFile` también limita cada archivo a 64 MiB; un lector personalizado no elimina los límites de imagen ni del total de fuentes. Configura los lectores antes de que las texturas estén en uso.

<a id="font-atlas-and-services"></a>

Las texturas del atlas de fuentes son de 1024 × 1024 píxeles; los glifos y efectos deben caber incluido el relleno de empaquetado. Un fallo informa `rmlui.font_atlas_failed` y permanece sucio para que los reintentos también lo informen en lugar de descartar texto silenciosamente. Los contextos activos de RmlUi comparten el registro de fuentes y deben usar las mismas instancias de servicio de fuentes y disposición de texto; los ID de backend iguales por sí solos no son suficientes. Se pueden seleccionar instancias diferentes después de cerrar todos los contextos. Proporciona estos recursos mediante `RmlUi::FOptions` o las opciones del backend de GUI; no los reemplaces mientras haya contextos activos.

## Actualizaciones de renderizado, imagen y licencias en 0.6.1

- **Texturas externas y formatos de imagen (`GUI-29`, `IMG-01/02`)**: RmlUi renderiza mallas `Graphics::ITexture` propiedad del llamador o de la extensión enviadas a través de `FPaintContext::DrawTexture`, consume imágenes SVG estáticas decodificadas por el host en RGBA8 mediante `FImageDecoder` y controla la visualización de GIF animados de múltiples fotogramas con reproducción limitada por inactividad mediante `FAnimatedImagePlayer`.
- **Transformaciones 2D, inspección y avisos (`GUI-17`, `GUI-25`, `REL-02`)**: Las animaciones de transformación 2D participan en las pruebas de impacto inversas; `gui-preview --inspect` captura instantáneas de solo lectura de disposición/foco/estilo; el SDK de RmlUi y los archivos `vs-rmlui` incluyen el aviso completo de derechos de autor y licencia de Unicode 17.0.0 que acompaña a las tablas de grafemas integradas.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
