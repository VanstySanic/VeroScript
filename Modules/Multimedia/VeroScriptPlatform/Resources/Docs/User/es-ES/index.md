# VeroScriptPlatform — Fundamentos

Platform proporciona contratos de ventanas, métricas lógicas/de píxeles, teclado, ratón, entrada táctil, texto UTF-8/IME y portapapeles. Las interfaces nativas no tienen dependencias de Core ni de SDL; los adaptadores opcionales de scripts exponen `VS::Platform`.

Las consultas de capacidades, métricas de ventana e instantáneas de entrada en scripts son métodos `const` y funcionan con capturas por valor de solo lectura. El consumo de eventos, los restablecimientos de entrada y los cambios de ventana requieren un receptor modificable; utiliza `mutable` o una captura por referencia modificable para esas devoluciones de llamada.

Crea los servicios en el hilo principal de la aplicación. Bombea la cola nativa compartida una vez, o utiliza el modo externo y envía eventos normalizados. Cierra las superficies gráficas antes que las ventanas. Drena las retiradas de recursos desde hilos ajenos en el hilo propietario antes del cierre.

## Usar el SDK nativo instalado

```cmake
find_package(VeroScriptPlatform 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Platform)
```

Las coordenadas de ventana siguen a la plataforma nativa. `ScaleX`/`ScaleY` convierten coordenadas de ventana a píxeles dibujables; `DisplayScale` es la escala de interfaz de usuario preferida en píxeles. Pueden diferir. La entrada independiente de la densidad utiliza `guiX = windowX * ScaleX / DisplayScale`; el dibujo utiliza `pixelX = guiX * DisplayScale`. Los scripts consultan `window.GetDisplayScale()`. Actualiza las métricas cuando cambie el tamaño en píxeles o la escala de pantalla.

## Múltiples dispositivos de entrada

<a id="input-device-snapshots"></a>

`service.GetInputDevices()` devuelve una instantánea con `int64 Count` y `Get(index)`. Cada dispositivo expone `Kind`, `DeviceId`, `Name`, `Aggregate` y `Connected`. `service.GetInputState(kind,id)` devuelve una instantánea inmutable: `Device`, `KeyCount`, `PointerCount`, `Modifiers`, `GetKey(index)`, `GetPointer(index)`, `IsKeyDown(Key)` e `IsScanCodeDown(int)`. Los campos de tecla son `Key`/`ScanCode`/`WindowId`; los campos de puntero son `PointerId`/`WindowId`/`X`/`Y`/`Pressure`/`Buttons`. Los índices se comprueban. Consulta capacidades con `SupportsInputDevices`/`SupportsInputState`/`SupportsDeviceEvents()`.

Utiliza `(InputDeviceKind,DeviceId)` como identidad; los ID de puntero tienen ámbito por dispositivo. `Kind` es `Unknown`/`Keyboard`/`Mouse`/`Touch`/`Joystick`/`Gamepad`. Los ID cero significan explícitamente entrada agregada; la enumeración física no garantiza identidades de eventos nativos por ratón. El estado proviene de los eventos consumidos por este servicio; bombea antes de consultar. Los bits de modificadores de la instantánea describen sus propias teclas modificadoras pulsadas, sin el estado de bloqueo del sistema. Los cambios de dispositivos usan `InputDeviceAdded`/`Removed`; los eventos exponen `DeviceKind`, `DeviceName`, `AggregateDevice`, `Synthetic`.

La desconexión, los cambios de foco/ciclo de vida y la destrucción de ventanas limpian las teclas y contactos afectados, emitiendo liberaciones/cancelaciones sintéticas antes del evento de motivo. `ClearInputState(windowId)` limpia una ventana, o todas con cero, descarta la entrada normalizada en cola para ese ámbito y emite `InputStateReset`. Un restablecimiento enviado por el host conserva el orden de los eventos posteriores. Un restablecimiento global sintético también señala pérdida de notificaciones: limpia las capturas locales y el estado pulsado y vuelve a enumerar. Los servicios externos tienen un estado independiente alimentado por el host. El backend seleccionado define el descubrimiento nativo y las categorías de dispositivos admitidas; consulta su guía para conocer las limitaciones físicas de eventos. Recompila conjuntamente hosts nativos y proveedores.

Cuando se desconecta un dispositivo distinto de cero, la entrada agregada mantenida del mismo tipo también se libera de forma conservadora: no se puede identificar su origen físico. Otras pulsaciones agregadas necesitan entrada posterior para volver a observarse. Si cambia el enrutamiento de liberación o la distribución del teclado, la liberación/cancelación sintética también limpia el propietario original de la pulsación.

`COMPONENTS Platform` → `VeroScript::Platform`; `COMPONENTS PlatformBindings` → `VeroScript::PlatformBindings` + `VeroScript::Core`.

## Ventanas del host, cursores y captura

`Window.SetCursor(Cursor,bool visible)`, `SetMouseCapture(bool)`, `HasMouseCapture()` e `IsBorrowed()` están disponibles a través del adaptador común. `Service.SupportsSystemCursor`/`SupportsMouseCapture`/`SupportsBorrowedWindows` anuncian soporte de API; un controlador nativo aún puede rechazar una operación. La captura de SDL requiere que esta ventana posea tanto el foco del ratón como el del teclado. La pérdida de foco, ocultación, minimización, paso a segundo plano, salida y restablecimiento de entrada liberan la captura. La configuración del cursor se aplica mientras la ventana tiene el foco del ratón; al salir se restaura el cursor visible predeterminado. Los hosts deben coordinar la propiedad global de cursor/captura de SDL. `IService.AttachWindow` en C++ acepta `FBorrowedWindowOptions` con `HandleKind="sdl3.window"`, la dirección de confianza `SDL_Window` y un `Owner` compartido no nulo. Las direcciones no se exponen a los scripts. `Close` anula el registro del envoltorio sin destruir la ventana nativa; la destrucción nativa invalida el envoltorio y limpia la entrada observada. Cierra las superficies gráficas antes de que el host destruya su ventana. `Owner` se retiene hasta que se destruye la retirada del envoltorio; no puede impedir que un host destruya explícitamente la ventana nativa antes de tiempo.

Consulta [VeroScriptSdl3 — Fundamentos — Ventanas del host, cursores y captura](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/es-ES/index.md#host-window-retirement).

## Selección de API de gráficos y trabajo asíncrono

Crea ventanas compatibles con `FWindowOptions.GraphicsApi` o `Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi)`. La sugerencia debe coincidir con la API elegida; las ventanas prestadas ya deben ser compatibles.

Consulta [VeroScriptGraphics — Recursos y dibujo 2D — Selección de API de gráficos y trabajo asíncrono](../../../../../VeroScriptGraphics/Resources/Docs/User/es-ES/index.md#resource-retirement).

## Mandos y retroalimentación

<a id="controllers-and-feedback"></a>

`InputDeviceKind::Gamepad` expone las ranuras estándar `GamepadAxis` y `GamepadButton`; `Joystick` expone ejes/botones/hats en bruto con base cero. Un dispositivo físico tiene un flujo, seleccionado por su mapeo. Los ID de dispositivo son identidades de conexión distintas de cero, nunca ID agregados ni ID persistentes de hardware. Los mandos son globales (`WindowId=0`); utiliza `(Kind,DeviceId)` y bombea antes de leer instantáneas. Los cambios de mapeo liberan la disposición antigua y anuncian el reemplazo, así que vuelve a enumerar tras notificaciones de topología.

Los dispositivos y eventos de conexión exponen `AxisCount`, `ButtonCount`, `HatCount`, `SupportsRumble` (`bRumble` en C++). Los mandos estándar tienen 6 ranuras de ejes y 26 ranuras de botones, incluidos controles ausentes en un modelo concreto; los controles ausentes permanecen neutrales. Las instantáneas nativas contienen `Axes`, `ControllerButtons` y `Hats` densos; los scripts usan `GetAxis(int64)` / `GetGamepadAxis(GamepadAxis)`, `IsButtonDown(int64)` / `IsGamepadButtonDown(GamepadButton)`, `GetHat(int64)->Hat` y los tres recuentos. Los índices se comprueban. Los eventos `ControllerAxis`, `ControllerButtonDown/Up` y `ControllerHat` llevan `Control` y `Value`. Los ejes se normalizan a [-1,1] y los gatillos mapeados a [0,1]; no se impone ninguna zona muerta. Los valores de hat utilizan la enumeración pública `Hat`. El estado del botón proviene del tipo de evento pulsado/soltado.

`SupportsControllers()` y `SupportsRumble()` anuncian el soporte del servicio. Comprueba `SupportsRumble` de cada dispositivo antes de llamar a `Rumble(kind,id,lowFrequency,highFrequency,int64 milliseconds)`. Las amplitudes deben ser finitas entre 0..1 y la duración entre 0..65535 ms. Una nueva llamada reemplaza la retroalimentación de ese dispositivo; una duración cero o dos amplitudes cero la detienen. Los dispositivos no admitidos o desconectados y las llamadas desde un hilo incorrecto fallan explícitamente. El método predeterminado independiente del backend informa de no admitido.

El restablecimiento completo (`ClearInputState(0)`), el paso a segundo plano/salida, la desconexión, el desbordamiento de notificaciones y la retirada del servicio neutralizan los controles afectados y detienen la retroalimentación iniciada por este servicio. La pérdida de foco, ocultación o minimización de ventanas gestionadas también neutraliza conservadoramente los mandos globales; un restablecimiento explícito específico de una ventana no limpia los mandos globales. Las liberaciones de botones faltantes y la neutralización de ejes o hats se sintetizan antes del evento de motivo. SDL nativo ya puede suministrar liberaciones por desconexión; estas no necesitan ser sintéticas. Las instantáneas siguen siendo inmutables. Los flujos externos aceptan metadatos/entrada de mandos normalizados sin abrir dispositivos nativos; este proveedor SDL en modo externo no envía retroalimentación nativa. Los proveedores del host pueden implementar el mismo contrato `Rumble`.

Comprueba `SupportsControllers()` y las capacidades de retroalimentación de cada dispositivo. La disponibilidad física depende del sistema operativo, el dispositivo y el controlador. La política de entrada en segundo plano pertenece al host. Los giroscopios, paneles táctiles de mandos, trackballs y efectos avanzados de retroalimentación de fuerza están fuera de esta interfaz. Los recursos nativos y la retroalimentación se retiran en el hilo propietario; sigue drenando las retiradas antes de descargar.

<a id="window-and-events"></a>

Los hosts nativos incluyen `VeroScriptPlatformApi.h`: `IService` es propietario de las operaciones de ventana/eventos, `IWindow` expone el estado de la ventana y `FInputDevice` / `FInputState` representan instantáneas de entrada. Los ID son identidades opacas, no direcciones nativas. Una solicitud de cierre es un evento; el host decide cuándo cerrar. `PollEvent` separa el éxito de la operación de la disponibilidad de eventos y restablece un resultado vacío a `None`. `WaitEvent` acepta 0..50 milisegundos; los hosts con bombeo externo son propietarios de la espera y suministran eventos mediante `SubmitEvent`. Las cadenas de texto/IME son UTF-8 propias, mientras que los desplazamientos de selección IME cuentan caracteres Unicode. `ScanCode` es un uso USB HID de página de teclado, o cero si no está mapeado. Los códigos de botón de ratón son 1=izquierdo, 2=central, 3=derecho, 4=atrás, 5=adelante; la máscara de botones usa el bit N-1. Las áreas de entrada de texto usan coordenadas nativas de ventana; su desplazamiento de cursor es horizontal desde X.

## Servicios de plataforma de escritorio (0.6.1)

- **Portapapeles tipado (`PLAT-01`)**: `EClipboardFormat` (`Text`, `PngImage`, `FilePaths`) admite texto UTF-8, imágenes PNG y listas de rutas de archivo (`CF_HDROP` en Windows) junto con consultas de disponibilidad de formato.
- **Estado de ventana, DPI mixtos y multiventana (`PLAT-02`, `PLAT-03`)**: `EWindowState` (`Normal`, `Minimized`, `Maximized`, `Fullscreen`), transiciones de maximizar/restaurar/pantalla completa, seguimiento de `DisplayScale` con DPI mixtos y enrutamiento de eventos/diálogos multiventana.
- **Tema del sistema y preferencias de accesibilidad (`PLAT-04`, `PLAT-05`)**: `ESystemTheme` (`Unknown`, `Light`, `Dark`) y `FAccessibilityPreferences` (`bHighContrast`, `bReducedMotion`) con notificación en vivo de cambios; las instantáneas de accesibilidad de escritorio conectan con Win64 UI Automation (`FWin32UiaBridge`).
- **Archivos locales, impresión, bandeja, menús nativos, notificaciones, arrastre saliente y gestos (`PLAT-06..12`)**: `OpenLocalFile` / `RevealLocalFile`, `PrintFile` opcional (`FPrintOptions`, `FPrintResult`, `EPrintStatus`), bandeja del sistema (`FTrayOptions`, `FTrayMenuItem`, `FTrayActivation`), barra de menús nativa de ventana (`FMenuItem`, `FMenuActivation`), notificaciones de escritorio (`FNotificationOptions`, `FNotificationActivation`), arrastre saliente nativo de archivos (`EFileDragEffect`, `FFileDragOutResult`) y gestos de pellizco en trackpad (`PinchGesture`). La disponibilidad está sujeta a las capacidades de cada sistema operativo y proveedor.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
