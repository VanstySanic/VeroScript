# VeroScriptPlatform

Consulte [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/pt-BR/index.md#provider-boundary).

## Compilação de contrato nativo

Execute estes comandos a partir da raiz do repositório para compilar os contratos públicos sem adaptadores de script. Executar scripts também exige um provedor e um host que registre os adaptadores RegisterScriptBindings correspondentes com o Core compatível.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform
```

## Manutenção e verificação

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/pt-BR/index.md)

[README](../../../../README.md) · [Usuário](../../User/pt-BR/index.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
