# FontBackend

## Dienst verwenden

`FontBackend::CreateFontService()` stellt `font/font-backend` bereit. FreeType lädt Schriftarten, Metriken sowie A8- und Farbglyphen; HarfBuzz übernimmt das Shaping für kontextabhängige Formen, Ligaturen, Schriftsystem, Sprache und Schreibrichtung. Jedes Face besitzt seine eigenen Bytes und synchronisiert Änderungen. Öffentliche Dienstobjekte legen keine FreeType-/HarfBuzz-Typen offen.

Verwenden Sie die nativen Factories oder die registrierte Font-Skript-API mit dem Backend `font-backend` in einem kompatiblen Host. Der Provider hält über gehaltene Faces ein Modul-Lease aufrecht. Installieren Sie Font und FontBackend sowie bei Bedarf die optionalen Provider-/Font-Bindings-Komponenten. Die Standardschriftart und ihre gesonderte Lizenz gehören zu Font. Die bidirektionale Absatzanalyse gehört zu `FTextLayout`; die Shaping-Unterstützung hängt zudem von den gewählten Schriftarten ab.

## SDK und Integration

```cmake
find_package(VeroScriptFontBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::FontBackend)
```

Das native SDK ist ohne Core verwendbar. Skript-Bindings und native Provider sind optional und müssen zum konkreten Core-Build, zur öffentlichen ABI und zur Toolchain passen; eine übereinstimmende Produktversion allein genügt nicht. Installieren Sie die nativen Abhängigkeiten sowie alle angeforderten Bindings-Komponenten.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/de-DE/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/de-DE/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

FontBackend besitzt FreeType, HarfBuzz und SheenBidi einschließlich der Implementierung der Absatzanalyse und der ursprünglichen Lizenzhinweise. Die nativen Factories `CreateFontService()` und `CreateTextLayoutService()` stellen getrennte Font- und Text-Layout-Dienste bereit; beide werden unter dem Backend `font-backend` registriert, wenn der optionale native Provider gebaut wird.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
