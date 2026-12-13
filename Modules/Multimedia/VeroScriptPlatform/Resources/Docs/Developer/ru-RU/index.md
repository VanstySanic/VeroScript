# VeroScriptPlatform

См. [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/ru-RU/index.md#provider-boundary).

## Сборка нативных контрактов

Выполните эти команды из корня репозитория, чтобы собрать публичные контракты без скриптовых адаптеров. Для выполнения скриптов также требуются провайдер и хост, регистрирующий соответствующие адаптеры `RegisterScriptBindings` в совместимой сборке Core.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform
```

## Поддержка и проверка

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/ru-RU/index.md)

[README](../../../../README.md) · [Руководство пользователя](../../User/ru-RU/index.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
