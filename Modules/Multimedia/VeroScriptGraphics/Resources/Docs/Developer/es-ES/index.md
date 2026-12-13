# VeroScriptGraphics

Consulta [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/es-ES/index.md#provider-boundary).

## Compilación de contratos nativos

Ejecuta estos comandos desde la raíz del repositorio para compilar los contratos públicos sin adaptadores de scripts. La ejecución de scripts también requiere un proveedor y un host que registre los adaptadores `RegisterScriptBindings` correspondientes con el Core coincidente.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_BUILD_GRAPHICS=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform VeroScriptGraphics
```

## Mantenimiento y verificación

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/es-ES/index.md)

[README](../../../../README.md) · [Usuario](../../User/es-ES/index.md)

## Ámbitos opcionales de envío nativo

`IRenderSubmission2D` es una interfaz nativa opcional, consultada desde `IRenderer2D` con `dynamic_cast`; no cambia la tabla virtual del renderizador existente ni la API de scripts. `SDL_GPU` la admite y el módulo SDL3 la reenvía. `BeginSubmission` rechaza el anidamiento; `EndSubmission` envía pases consecutivos en ese renderizador. `CancelSubmission` es idempotente y también debe usarse en caso de fallo o excepciones. Todas las llamadas permanecen en el hilo propietario y los recursos permanecen abiertos hasta que termina el ámbito. Finaliza el ámbito antes de que otro renderizador consuma su salida. Durante un ámbito, `bPresented` de `RenderSurface` informa la adquisición de imagen; un `EndSubmission` exitoso confirma el envío, no la finalización en GPU ni la visualización. La cancelación después de adquirir una imagen de cadena de intercambio sigue las reglas de envío obligatorio del proveedor.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
