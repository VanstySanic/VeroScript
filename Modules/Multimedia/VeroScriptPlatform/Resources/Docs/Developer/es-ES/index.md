# VeroScriptPlatform

Consulta [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/es-ES/index.md#provider-boundary).

## Compilación de contratos nativos

Ejecuta estos comandos desde la raíz del repositorio para compilar los contratos públicos sin adaptadores de scripts. La ejecución de scripts también requiere un proveedor y un host que registre los adaptadores `RegisterScriptBindings` correspondientes con el Core coincidente.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform
```

## Mantenimiento y verificación

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/es-ES/index.md)

[README](../../../../README.md) · [Usuario](../../User/es-ES/index.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
