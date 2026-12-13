# VeroScriptSdl3 — Fundamentos

Los hosts de scripts deben seleccionar explícitamente un backend de VM; registrar enlaces de Platform, Graphics o Audio no selecciona ninguno. Ejecuta el host de ejemplo del código fuente con `VeroScriptVisualExample --vm-backend <VM-library-or-directory> program.vs`. `--check program.vs` valida scripts ordinarios sin VM. Cuando se proporciona una VM, el ejemplo pasa la misma fábrica a la compilación y a la ejecución para que los procesadores de compilación de scripts usen el backend seleccionado. Los SDK de servicios nativos permanecen independientes de las implementaciones de VM.

El backend SDL3 utiliza SDL 3.4.18 y el ID de proveedor `sdl3`. Proporciona `platform/sdl3`, además de `graphics/sdl3` y `audio/sdl3` cuando esas capacidades están incluidas en el paquete instalado. Platform, Graphics y Audio comparten el entorno de ejecución de SDL.

El registro no inicializa SDL. Crea y opera los servicios en el hilo principal/propietario de la aplicación. El renderizado fuera de pantalla sigue necesitando un controlador de vídeo/gráficos utilizable. Los recursos retenidos mantienen activo el proveedor; drena la retirada del hilo propietario antes del cierre. La disponibilidad depende de las capacidades instaladas, del sistema operativo y del dispositivo.

## Usar el SDK nativo instalado

```cmake
find_package(VeroScriptSdl3 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Sdl3)
```

`VeroScript::Platform`, `VeroScript::Graphics`, `VeroScript::Sdl3`; `VeroScript::PlatformBindings` / `VeroScript::GraphicsBindings` → `VeroScript::Core`.

Consulta [VeroScriptGraphics — Recursos y dibujo 2D](../../../../../../VeroScriptGraphics/Resources/Docs/User/es-ES/index.md#graphics-service-contract).

Consulta [VeroScriptGraphics — Recursos y dibujo 2D — Usar el SDK nativo instalado](../../../../../../VeroScriptGraphics/Resources/Docs/User/es-ES/index.md#vertex-color-mode).

## Dispositivos de entrada

[Platform: Múltiples dispositivos de entrada](../../../../../../VeroScriptPlatform/Resources/Docs/User/es-ES/index.md)

Consulta [VeroScriptPlatform — Fundamentos — Múltiples dispositivos de entrada](../../../../../../VeroScriptPlatform/Resources/Docs/User/es-ES/index.md#input-device-snapshots).

La desconexión, los cambios de foco/ciclo de vida y la destrucción de ventanas limpian las teclas y contactos afectados, emitiendo liberaciones/cancelaciones sintéticas antes del evento de motivo. `ClearInputState(windowId)` limpia una ventana, o todas con cero, descarta la entrada normalizada en cola para ese ámbito y emite `InputStateReset`. Un restablecimiento enviado por el host conserva el orden de los eventos posteriores. Un restablecimiento global sintético también señala pérdida de notificaciones: limpia las capturas locales y el estado pulsado y vuelve a enumerar. Los servicios externos tienen un estado independiente alimentado por el host. SDL concilia la topología táctil durante el bombeo/enumeración cada 250 ms; los cambios de teclado y ratón siguen los eventos ordenados de SDL. Los dispositivos de lápiz dedicados están fuera de esta implementación. Recompila conjuntamente hosts nativos y proveedores.

Consulta [VeroScriptPlatform — Fundamentos — Múltiples dispositivos de entrada](../../../../../../VeroScriptPlatform/Resources/Docs/User/es-ES/index.md#input-device-snapshots).

La versión fijada de SDL deduplica las transiciones de teclado usando el estado global de códigos de escaneo. Varios teclados físicos que mantengan pulsada la misma tecla pueden producir una repetición aparente y una liberación faltante. Los ID de origen o el modo de teclado sin procesar no garantizan un estado físico completo por teclado. Las instantáneas de Platform siguen con precisión el flujo de eventos entregado; utiliza un host externo con transiciones de dispositivo completas cuando se requiera esa garantía física.

## Ventanas del host, cursores y captura

`Window.SetCursor(Cursor,bool visible)`, `SetMouseCapture(bool)`, `HasMouseCapture()` e `IsBorrowed()` están disponibles a través del adaptador común. `Service.SupportsSystemCursor`/`SupportsMouseCapture`/`SupportsBorrowedWindows` anuncian soporte de API; un controlador nativo aún puede rechazar una operación. La captura de SDL requiere que esta ventana posea tanto el foco del ratón como el del teclado. La pérdida de foco, ocultación, minimización, paso a segundo plano, salida y restablecimiento de entrada liberan la captura. La configuración del cursor se aplica mientras la ventana tiene el foco del ratón o posee la captura; al salir se restaura el cursor visible predeterminado a menos que el arrastre retenga la captura. Los hosts deben coordinar la propiedad global de cursor/captura de SDL. `IService.AttachWindow` en C++ acepta `FBorrowedWindowOptions` con `HandleKind="sdl3.window"`, la dirección de confianza `SDL_Window` y un `Owner` compartido no nulo. Las direcciones no se exponen a los scripts. `Close` anula el registro del envoltorio sin destruir la ventana nativa; la destrucción nativa invalida el envoltorio y limpia la entrada observada. Cierra las superficies gráficas antes de que el host destruya su ventana. `Owner` se retiene hasta que se destruye la retirada del envoltorio; no puede impedir que un host destruya explícitamente la ventana nativa antes de tiempo.

Los cursores del sistema requieren un cursor predeterminado nativo. El SDL incluido anuncia captura explícita solo para `windows`, `cocoa` y `x11`. Otros controladores mantienen la captura lógica de GUI sin solicitar captura de SDL no admitida.

<a id="host-window-retirement"></a>

El backend de SDL libera su reclamación de ventana GPU durante el evento de destrucción nativa, incluida la retirada pendiente de superficies desde hilos ajenos; un `Close` posterior sigue siendo idempotente. Esta observación requiere que `SDL_EVENT_WINDOW_DESTROYED` permanezca habilitado y sin filtrar. Los hosts que supriman ese evento deben cerrar superficies y envoltorios antes de destruir la ventana nativa.

## Selección de API de gráficos y trabajo asíncrono

<a id="sdl-graphics-drivers"></a>

Selecciona un controlador disponible en el proveedor instalado: `direct3d11` o `direct3d11-warp` en Windows, `opengl` (3.3 core), `opengles` (ES 3.0) o `webgpu` opcional. `SDL_GPU` proporciona Direct3D 12, Vulkan o Metal donde sea compatible. Consulta el servicio seleccionado y gestiona un controlador no disponible como un error.

Crea ventanas compatibles con `FWindowOptions.GraphicsApi` o `Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi)`. La sugerencia debe coincidir con la API elegida; las ventanas prestadas ya deben ser compatibles.

Para Android y el controlador opcional `opengles` en iOS/iPadOS/tvOS, crea exactamente una ventana de Platform compatible con `GraphicsApi="opengles"` antes de crear el dispositivo. Los contextos EGL de Android pueden retener esa ventana de forma independiente, por lo que la recuperación puede preparar un reemplazo mientras el dispositivo anterior permanece activo; solo una superficie puede poseer la presentación a la vez. UIKit retiene un contexto para la ventana. Los dispositivos aceptan superficies solo para su ventana retenida. Cierra superficies y recursos antes de los dispositivos/ventanas; cerrar la ventana invalida sus dispositivos. El controlador predeterminado `SDL_GPU` tiene una ruta de alojamiento independiente.

Consulta [VeroScriptGraphics — Recursos y dibujo 2D — Selección de API de gráficos y trabajo asíncrono](../../../../../../VeroScriptGraphics/Resources/Docs/User/es-ES/index.md#asynchronous-requests).

Consulta [VeroScriptGraphics — Recursos y dibujo 2D — Selección de API de gráficos y trabajo asíncrono](../../../../../../VeroScriptGraphics/Resources/Docs/User/es-ES/index.md#resource-retirement).

WebGPU requiere el entorno de ejecución nativo correspondiente o el port de navegador y sus avisos originales. El trabajo en navegador requiere creación asíncrona y cesión de fotogramas; el soporte nativo y en navegador debe evaluarse por separado para el SDK y destino seleccionados.

La selección de API predeterminada es compartida por `CreateDevice` y `CreateDeviceAsync`. Una compilación nativa solo de WebGPU con un controlador vacío utiliza la ruta de solicitud asíncrona. `Device.Poll` de DX11 detecta la extracción e invalida los recursos del dispositivo; la recuperación sigue requiriendo reconstruir los activos. La cancelación de WebGPU es segura antes/después de la finalización y cuando se repite; un `GetPixels` fallido conserva su salida.

## Mandos y retroalimentación

Consulta [VeroScriptPlatform — Fundamentos — Mandos y retroalimentación](../../../../../../VeroScriptPlatform/Resources/Docs/User/es-ES/index.md#controllers-and-feedback).

## Audio

Cuando se incluye audio, el proveedor SDL proporciona `audio/sdl3` (`veroscript.audio`, 0.7.1). `CreateAudio` inicializa solo el audio, compartiendo el entorno de ejecución de SDL existente. `VS::Audio` proporciona flujos de reproducción/grabación, instantáneas de dispositivos y cambios de topología agrupados, colas PCM acotadas y control de ganancia/pausa. La conversión nativa de flujos gestiona las frecuencias de muestreo y canales; el módulo público Audio decodifica RIFF/WAVE PCM/float sin comprimir sin dispositivo.

Los flujos comienzan en pausa y son independientes. El desbordamiento de grabación limpia los datos no leídos y retiene su indicador; el hilo de audio no ejecuta devoluciones de llamada de scripts. Cierra los flujos y drena las retiradas en el hilo propietario. Un SDK de Linux desplegado necesita un controlador real como ALSA/PulseAudio. Los permisos de micrófono y los gestos de usuario del navegador pertenecen al host; la disponibilidad del dispositivo debe comprobarse en el destino real.

<a id="audio-event-pumping"></a>

Llama a `PollEvent()` o `GetDevices()` periódicamente en el hilo propietario. El adaptador SDL3 bombea las devoluciones de llamada del hilo principal y las notificaciones nativas sin eliminar los eventos SDL del host, incluso en aplicaciones solo de audio. El estado de conexión utiliza enumeración de dispositivos en vivo; un formato retenido por un flujo antiguo no demuestra que su dispositivo esté en línea.

<a id="uikit-device-recovery"></a>

En iOS/iPadOS/tvOS, el dispositivo `opengles` informa `bDeviceRecovery == false` (`SupportsDeviceRecovery()` en scripts). Su ventana permite un único contexto EAGL retenido, así que no prepares un reemplazo junto al dispositivo antiguo con `RecoverDevice`/`RecoverDeviceAsync`. Cierra y libera las superficies, recursos y dispositivo antiguos, drena las retiradas del hilo propietario y, a continuación, crea un nuevo dispositivo y vuelve a cargar los activos. Otros controladores tienen sus propias capacidades de dispositivo; las reglas de reemplazo EGL de Android no establecen soporte de recuperación en UIKit.

## Capacidades de escritorio e integración con host de Android (0.6.1)

- **Portapapeles, ventanas, tema y archivos (`PLAT-01..04`, `PLAT-06/07`)**: Implementa portapapeles tipado (texto UTF-8, imágenes PNG, rutas de archivo `CF_HDROP` en Windows), maximización/restauración/pantalla completa de ventanas y seguimiento de `DisplayScale` con DPI mixtos, enrutamiento de eventos/diálogos multiventana, detección de tema del sistema y movimiento reducido/alto contraste, `OpenLocalFile`/`RevealLocalFile` y `PrintFile` opcional (incluido `NSPrintOperation` de PDF en Cocoa para macOS).
- **Bandeja Win64, barra de menús nativa, notificaciones y arrastre saliente OLE (`PLAT-08..11`)**: Proporciona iconos de bandeja del sistema `SDL_tray` en Win64, barras de menús nativas Win32, notificaciones de escritorio y arrastre saliente de archivos OLE `DoDragDrop` en Win64.
- **Pellizco en trackpad de Cocoa y host SDL3 en Android (`PLAT-12`, `MOBILE-03`)**: Traduce los gestos de pellizco en el trackpad de Cocoa en macOS a eventos `PinchGesture`. Las aplicaciones GUI de Android consumen el host Java `SDLActivity` de SDL3 directamente desde las fuentes Java incluidas/instaladas de SDL3.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
