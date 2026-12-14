# GUI CEF

## Usar o serviço

`VeroScript::Gui::CefExt` fornece `FCefViewWidget` (`CefView`), incorporando um navegador `VeroScript::Cef` offscreen dentro de uma árvore de widgets de GUI com upload de BGRA8 para RGBA8 por meio de `FExternalTextureSurface` e `FPaintContext::DrawTexture` com recorte.

Crie instâncias com `FCefViewWidget::Create(Host, Service, Options, Error)`, vincule um dispositivo gráfico via `BindGraphicsDevice`, chame `SyncLayoutToSession` e `Synchronize` na thread proprietária e controle navegação ou scripting com `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage` e `ExecuteJavaScript`. Fechar um `FCefViewWidget` descarta repinturas tardias e callbacks de forma limpa sem interromper views CEF irmãs. Em scripts de UI do VeroScript (`VeroScriptGuiCEF.vs`), use `VS::Gui::Cef::CefView`.

## SDK e integração

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

Nome do pacote: `vs-gui-cef`. Habilite com `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON` (padrão `OFF`; habilita automaticamente `VeroScriptCEF`). Vincula `VeroScript::Gui`, `VeroScript::CEF` e `VeroScript::Graphics`, e compila a extensão dinâmica de GUI `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`) exportando `veroscript_gui_extension_query` para `FGuiExtensionRegistry`.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/pt-BR/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/pt-BR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

Suportado em desktop Windows, macOS e Linux onde `VeroScriptGui` e `VeroScriptCEF` são compilados. Passe `-DVEROSCRIPT_CEF_ROOT=<path>` para habilitar a renderização Chromium ao vivo; sem ele, o serviço subjacente `VeroScriptCEF` opera no modo de fallback diagnóstico. O código do VeroScript é licenciado sob MIT (`LICENSE`); os avisos de redistribuição do CEF/Chromium aplicam-se por meio de `VeroScriptCEF`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
