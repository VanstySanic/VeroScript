# VeroScriptGraphics — Recursos y dibujo 2D

<a id="graphics-service-contract"></a>

Graphics expone dispositivos, texturas, muestreadores, geometría indexada y `Renderer2D` a través de `VS::Graphics`. Los contratos nativos públicos no contienen tipos de SDL ni de Core. Tanto el módulo como su contrato de servicio nativo utilizan la versión 0.8.1. Recompila conjuntamente hosts y proveedores.

Las consultas de recursos, capacidades y tamaños en scripts, además de los resultados de solicitudes completadas (`GetDevice` y `GetPixels`), son métodos `const` y funcionan con capturas por valor de solo lectura. El dibujo, las actualizaciones, el sondeo/cancelación de solicitudes y el cierre de recursos requieren un receptor modificable. `GetError` también sondea su solicitud; utiliza `mutable` o una captura por referencia modificable para estas operaciones activas.

La geometría se carga una vez y se reutiliza. Cada vértice en scripts contiene ocho doubles: `X,Y,U,V,R,G,B,A`; los índices son valores `int64` comprobados. `UpdateTexture` acepta `array<uint8>` RGBA empaquetado. `CreateSampler` selecciona `Filter` y `AddressMode` U/V. `DrawList2D` toma instantáneas de `SetTexture`, `SetTint`, `SetTransform` y `SetBlendMode` en `AddGeometry`; `PushClip` interseca rectángulos y `PopClip` restaura el recorte anterior.

Las coordenadas usan píxeles dibujables locales al viewport, con Y hacia abajo; los recortes usan píxeles absolutos del destino. `SetTransform` toma dieciséis doubles en orden de columnas. La disposición de GUI se asigna a píxeles usando `DisplayScale` de Platform. Los colores de vértice son RGBA lineales, directos por defecto; el tinte es siempre directo. `StraightAlpha` muestrea texturas directas; `PremultipliedAlpha` muestrea texturas premultiplicadas. Las capas translúcidas dibujadas sobre negro transparente almacenan píxeles premultiplicados. La conversión sRGB sigue los formatos de textura y destino.

`RenderTexture` y `RenderSurface` reciben `target,list,clear,R,G,B,A`; las variantes `Viewport` añaden `x,y,width,height`. `Clear` afecta a todo el destino. Inicializa las texturas antes de cargar contenidos previos; las superficies de ventana requieren limpieza. La indisponibilidad de la cadena de intercambio tiene éxito sin presentar. Cierra geometría, muestreadores, texturas, superficies y renderizadores antes del dispositivo en su hilo propietario. `Clear` libera las referencias de la lista. Se rechazan recursos cerrados, de dispositivos ajenos y de retroalimentación. Valores predeterminados: 256 MiB de textura/transferencia alineada, 64 MiB de geometría, 65,536 comandos/niveles de recorte. La lectura síncrona usa la API de C++; los scripts usan `Device.ReadTextureAsync`, luego sondean la solicitud y leen sus píxeles solo tras tener éxito.

```veroscript
VS::Graphics::Service graphics = VS::Graphics::Service::Create("sdl3");
VS::Graphics::Device device = graphics.CreateDevice("");
VS::Graphics::Renderer2D renderer = device.CreateRenderer2D();
array<double> vertices = {0.0,0.0,0.0,0.0,1.0,0.0,0.0,1.0,
						 32.0,0.0,1.0,0.0,1.0,0.0,0.0,1.0,
						 0.0,32.0,0.0,1.0,1.0,0.0,0.0,1.0};
array<int64> indices = {0,1,2};
VS::Graphics::Geometry2D geometry = renderer.CreateGeometry(vertices,indices);
VS::Graphics::DrawList2D list = VS::Graphics::DrawList2D::Create();
list.PushClip(0,0,64,64);
list.AddGeometry(geometry);
list.PopClip();
VS::Graphics::Texture target = device.CreateTextureWithFormat(64,64,VS::Graphics::TextureFormat::Rgba8Unorm);
renderer.RenderTexture(target,list,true,0.0,0.0,0.0,0.0);
list.Clear();
geometry.Close();
target.Close();
renderer.Close();
device.Close();
```

Las superficies de ventana SDL requieren composición `SDR_LINEAR` para una mezcla lineal coherente; una composición no admitida falla la creación de la superficie.

## Usar el SDK nativo instalado

```cmake
find_package(VeroScriptGraphics 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Graphics)
```

<a id="vertex-color-mode"></a>

`SetVertexColorMode` selecciona `VertexColorMode::Straight` (predeterminado) o `Premultiplied` independientemente de `Blend`. El RGB de vértice ya premultiplicado permanece premultiplicado durante la interpolación; el tinte sigue siendo directo, y la salida `PremultipliedAlpha` escala RGB por el alfa del tinte exactamente una vez. `AddGeometry` toma una instantánea de esta elección y `Clear` restaura `Straight`. Todos los colores de vértice deben seguir siendo lineales; este ajuste no decodifica sRGB.

## Composición y recuperación manual de dispositivos

`Composition2D` registra instantáneas `AddDraw`, `BeginLayer`/`EndLayer`, `PushMask`/`PopMask`, `AddBlur`, `AddColorMatrix`, `AddShadow` y `AddBackdropBlur`. `Device.CreateCompositor2D()` reutiliza objetivos temporales; `CreateCompositor2DWithLimits(bytes,depth)` configura su presupuesto. Los valores predeterminados son 256 MiB y 32 niveles; el constructor permite 64 niveles y 65,536 comandos/dibujos. La opacidad de grupo se aplica una vez a la capa completada; las máscaras alfa anidadas se intersecan, incluidas las máscaras inversas. El desenfoque utiliza dos pases separables de 13 muestras, con radio de 0..64 píxeles; las sombras conservan el contenido original y el desenfoque de fondo reemplaza solo la región enmascarada. Las matrices de color contienen veinte valores en orden de filas. Los píxeles de composición intermedios y finales son RGBA lineales premultiplicados; el compositor premultiplica su `ClearColor` directo, y el modo de carga requiere contenidos premultiplicados. Los dibujos opacos deben escribir píxeles premultiplicados compatibles. Los formatos de textura gestionan la conversión sRGB. Los ámbitos o presupuestos no válidos fallan antes de modificar el destino final. `Trim` libera los objetivos agrupados; cierra el compositor antes del dispositivo. `DrawList2D.SetAlphaMask`, `SetBlur`, `SetColorMatrix` y `ResetEffect` exponen efectos de un solo pase; `Additive` suma canales fuente premultiplicados. Los métodos de superficie del compositor además reciben el ancho y alto dibujables actuales antes de la composición; las variantes `Viewport` añaden `x,y,width,height`. Una presentación fallida devuelve `false`. `GetPooledBytes` devuelve `int64`. `Device.GetGeneration` y `SupportsDeviceRecovery` identifican el soporte de reemplazo manual. `Service.RecoverDevice(previous,driver)` crea primero un reemplazo e invalida la generación anterior solo tras tener éxito. Un fallo de creación deja esa generación sin cambios. Tras el éxito, recrea/carga cada activo, cierra las superficies antiguas antes de reclamar sus ventanas y luego cierra los recursos antiguos y el dispositivo antiguo. `Close` de recursos sigue siendo válido tras `Invalidate`. El controlador seleccionado puede informar pérdida de dispositivo mediante `Device.Poll`; la recuperación y restauración de recursos siguen siendo acciones explícitas del host. Esta API no proporciona `Renderer3D`, sombreadores de usuario arbitrarios ni grabación de comandos del host.

Las texturas temporales del compositor usan por defecto almacenamiento RGBA8 sRGB; el muestreo y la mezcla de adjuntos permanecen lineales. Esto evita perder colores sRGB oscuros a través de un intermedio lineal de 8 bits. C++ puede seleccionar explícitamente RGBA8 UNORM con su cuantización lineal; ambos constructores en scripts usan el valor predeterminado sRGB. `ColorMatrix` y `AlphaMask` respetan el muestreo `Clamp`/`Repeat`/`Mirror` para UV negativas y UV superiores a uno. `Blur` y `Shadow` usan muestreo transparente fuera del rectángulo fuente; su radio se mide en píxeles de origen.

## Selección de API de gráficos y trabajo asíncrono

Consulta [VeroScriptSdl3 — Fundamentos — Selección de API de gráficos y trabajo asíncrono](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/es-ES/index.md#sdl-graphics-drivers).

<a id="asynchronous-requests"></a>

`CreateDeviceAsync`/`RecoverDeviceAsync` devuelven `DeviceRequest`; `Device.ReadTextureAsync` devuelve `ReadbackRequest`. Sondea en el hilo propietario: `Pending` / `Succeeded` / `Failed` / `Cancelled`. `GetDevice`/`GetPixels` requieren éxito; `GetError` devuelve diagnósticos de scripts. Los valores predeterminados pueden completarse síncronamente. WebGPU en navegador rechaza la creación/lectura/WaitIdle síncronos con `graphics.async_required`. Cede el bucle del navegador entre sondeos.

<a id="resource-retirement"></a>

La recuperación invalida la generación anterior solo tras tener éxito; reconstruye los recursos. `Cancel` descarta resultados, pero el trabajo nativo aún puede completarse. Cierra y libera recursos, dispositivos y solicitudes, luego recoge en el hilo propietario hasta que `Service.HasPendingRetirements()` sea `false`; cede fotogramas del navegador. Mantén un servicio propietario de Platform hasta que finalice la limpieza.

<a id="graphics-capabilities"></a>

Las capacidades pertenecen al dispositivo/controlador seleccionado. C++ utiliza `IDevice::GetCapabilities()`; los scripts consultan `SupportsGuiBasic`, `SupportsTransforms`, `SupportsClipMasks`, `SupportsFilters` y `SupportsDeviceRecovery`. Comprueba el soporte de recuperación antes de solicitar el reemplazo y gestiona el fallo; un nombre de proveedor por sí solo no es suficiente. Las restricciones de SDL3 se mantienen en [Recuperación de dispositivos en UIKit](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/es-ES/index.md#uikit-device-recovery).

Los ocho doubles de cada vértice en scripts deben caber en un float finito; los índices `int64` se comprueban antes de la conversión a `uint32` nativo. `UpdateTexture` consume exactamente `width × height × 4` bytes RGBA empaquetados para la región solicitada y conserva su codificación. `ResetTexture` restaura el dibujo sólido. Las mutaciones de listas de dibujo y el renderizado usan el hilo propietario y no deben ejecutarse concurrentemente. Las excepciones de asignación nativas pueden propagarse a través de C++; los adaptadores de scripts traducen los fallos de devoluciones de llamada en diagnósticos. La lectura devuelve los bytes RGBA almacenados y conserva la salida proporcionada en caso de fallo; la lectura nativa bloqueante y `WaitIdle` pertenecen fuera de los bucles ordinarios de fotogramas.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
