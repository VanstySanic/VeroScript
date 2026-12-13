# FontBackend

## Использование сервиса

`FontBackend::CreateFontService()` предоставляет сервис `font/font-backend`. FreeType загружает шрифты, метрики и глифы A8/цветные глифы; HarfBuzz выполняет шейпинг контекстных форм, лигатур, письменности, языка и направления письма. Каждая гарнитура владеет своими байтами и синхронизирует изменения. Публичные объекты сервиса не раскрывают типы FreeType/HarfBuzz.

Используйте нативные фабрики или зарегистрированный скриптовый API Font с бэкендом `font-backend` в совместимом хосте. Провайдер сохраняет аренду модуля за счёт удерживаемых гарнитур. Установите Font и FontBackend, а также при необходимости опциональные компоненты провайдера и привязок Font (Bindings). Шрифт по умолчанию и его отдельная лицензия принадлежат модулю Font. Двунаправленный анализ (bidi) абзацев относится к `FTextLayout`; поддержка шейпинга также зависит от выбранных шрифтов.

## SDK и интеграция

```cmake
find_package(VeroScriptFontBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::FontBackend)
```

Нативный SDK можно использовать без Core. Скриптовые привязки и нативные провайдеры являются необязательными и должны соответствовать фактической сборке Core, публичному ABI и инструментарию; одного совпадения версии продукта недостаточно. Установите нативные зависимости, а также все запрошенные компоненты Bindings.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/ru-RU/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/ru-RU/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

FontBackend включает FreeType, HarfBuzz и SheenBidi, в том числе реализацию анализа абзацев и исходные юридические уведомления. Нативные фабрики `CreateFontService()` и `CreateTextLayoutService()` предоставляют раздельные сервисы шрифтов и текстовой вёрстки; оба регистрируются под бэкендом `font-backend` при сборке опционального нативного провайдера.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
