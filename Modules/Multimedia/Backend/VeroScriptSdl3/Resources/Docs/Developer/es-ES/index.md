# VeroScriptSdl3

<a id="provider-boundary"></a>

Los contratos públicos de Platform/Graphics/Audio permanecen independientes de SDL y Core. La implementación concreta de SDL, el entorno de ejecución, las opciones de controladores y los avisos pertenecen a VeroScriptSdl3. Valida los contratos coincidentes, los SDK instalados o reubicados, los arrendamientos de módulos y la retirada en el hilo propietario al cambiar proveedores. Las comprobaciones de código fuente no pueden reemplazar la verificación real en dispositivos y plataformas.

## Compilación y alojamiento

```sh
cmake -S . -B build/visual -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF -DVEROSCRIPT_BUILD_VISUAL=ON
cmake --build build/visual --config Release
cmake --install build/visual --config Release --component VeroScriptVisual --prefix out/visual-sdk
```

## Mantenimiento y verificación

`VEROSCRIPT_SDL3_GRAPHICS` selecciona el registro del servicio de gráficos. Sus controladores se controlan de forma independiente mediante `VEROSCRIPT_SDL3_GPU`, `VEROSCRIPT_SDL3_D3D11`, `VEROSCRIPT_SDL3_OPENGL` y `VEROSCRIPT_SDL3_WEBGPU`; WebGPU está desactivado por defecto (`OFF`). La selección de mandos y audio utiliza `VEROSCRIPT_SDL3_CONTROLLERS` y `VEROSCRIPT_SDL3_AUDIO`. WebGPU nativo usa la versión fijada wgpu-native v29.0.1.1 mediante `VEROSCRIPT_WEBGPU_ROOT`; WebGPU en navegador usa el port fijado Emdawn. Mantén los resultados reales de validación separados de la compatibilidad de compilación.

<a id="sdl-audio-build"></a>

La compilación raíz de audio utiliza `VEROSCRIPT_BUILD_AUDIO=ON`; la implementación de SDL utiliza además `VEROSCRIPT_BUILD_SDL3=ON` y `VEROSCRIPT_SDL3_AUDIO=ON`. La entrada independiente de foundation también admite Audio. Califica los controladores reales de Linux por separado de las pruebas con dispositivos ficticios.

SDL3 es propietario de los identificadores nativos y abre cada mando una sola vez. `VEROSCRIPT_SDL3_CONTROLLERS=ON` (predeterminado) habilita la entrada de joystick/mando; `OFF` elimina el soporte nativo de mandos mientras el estado normalizado externo permanece disponible. El audio se selecciona por separado con `VEROSCRIPT_SDL3_AUDIO`; la cámara, `SDL_Renderer` y el subsistema háptico independiente permanecen deshabilitados. El backend conserva las sugerencias de entrada en segundo plano del host; la disponibilidad real y la vibración dependen del sistema operativo, el dispositivo y el controlador. Los giroscopios, paneles táctiles de mandos, trackballs y efectos avanzados de retroalimentación de fuerza están fuera de esta interfaz. Los identificadores nativos y la retroalimentación activa se retiran en el hilo propietario, incluso tras la liberación final desde un hilo ajeno. Sigue drenando las retiradas antes de descargar. Recompila conjuntamente hosts, proveedores, enlaces y consumidores del SDK.

`VeroScriptSdl3ControllerTests` ejercita mandos virtuales y joysticks en bruto de SDL, enumeración preconectada, conexión en caliente, transiciones de mapeo, estado independiente, normalización, devoluciones de llamada de vibración, parámetros no válidos, limpieza y retirada en el hilo propietario. Las pruebas con backend en memoria y las pruebas de scripts SDL verifican el mismo enlace público sin requerir un mando físico. Estas pruebas no certifican todos los mandos físicos ni todos los controladores de dispositivos móviles/Apple/navegador.

`VeroScriptSdl3OpenGl.cpp` utiliza la ruta de ventana del host para `SDL_PLATFORM_ANDROID`, `SDL_PLATFORM_IOS` y `SDL_PLATFORM_TVOS`; requiere OpenGL ES y exactamente una ventana de Platform compatible, sin ventana auxiliar oculta. Android cuenta los contextos EGL retenidos por separado de las reclamaciones de presentación de superficie para que el reemplazo o la cancelación conserven el dispositivo anterior hasta la confirmación. UIKit mantiene la regla de contexto exclusivo. Inicializa Android a través de la integración del hilo de eventos nativo `SDLActivity`/`SDL_main` del host; la disponibilidad de la interfaz de usuario de Java no es la inicialización del hilo propietario nativo de SDL. Otras plataformas siguen requiriendo inicialización en el hilo principal de la aplicación. Mantén las operaciones de ventana, dispositivo, bombeo y retirada en su hilo propietario requerido. Califica por separado el comportamiento en SDK y dispositivos.

[README](../../../../README.md) · [Usuario](../../User/es-ES/index.md)

Las pruebas de eventos sintéticos omiten la deduplicación ascendente de SDL.

`VEROSCRIPT_SDL3_GRAPHICS` se deriva de los controladores de gráficos habilitados; configura esas opciones de controlador en lugar de sobrescribir este valor derivado.

Los renderizadores `SDL_GPU` reutilizan pares retirados de búferes de vértices/índices dentro de 128 pares / 8 MiB, acotados además por `MaxGeometryBytes`. El almacenamiento de carga se reutiliza; tanto el mapeo de transferencia como las cargas de destino rotan el almacenamiento que todavía es referenciado por trabajo en cola en la GPU. El cierre del renderizador libera el almacenamiento inactivo, mientras que la geometría pendiente mantiene sus reglas existentes de propiedad y retirada en el hilo propietario.

<a id="uikit-recovery-capability"></a>

Mantén `Graphics/VeroScriptSdl3GraphicsBackend.cpp::GetCapabilities` alineado con la propiedad de contextos retenidos: bajo `SDL_PLATFORM_IOS`/`SDL_PLATFORM_TVOS`, solo el controlador `opengles` desactiva `bDeviceRecovery`. No infieras la recuperación a partir del ID del proveedor ni de las otras siete capacidades habilitadas. UIKit no puede crear el reemplazo junto a su antiguo propietario EAGL; los contextos retenidos de forma independiente de Android usan un contrato diferente. El informe de capacidades en tiempo de ejecución y la documentación pública de recuperación deben cambiar juntos.

<a id="native-provider-maintenance"></a>

El código fuente del proveedor es propietario de los descriptores de servicio específicos de SDL y de la consulta estática con nombre `veroscript_sdl3_query`; las compilaciones de extensión nativa exponen `veroscript_extension_query`. Registra solo los servicios y controladores de gráficos incluidos por la compilación, comprobando cada contrato público y las capacidades reales de forma independiente. Mantén las entradas de sombreadores, las dependencias de controladores y los arrendamientos de proveedores en SDL3 en lugar de en los contratos independientes del backend. Valida el descubrimiento estático/dinámico, el enrutamiento de entrada, los gráficos, el audio y la retirada en el hilo propietario frente a consumidores coincidentes; las comprobaciones sintéticas o con controladores ficticios no certifican dispositivos físicos.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
