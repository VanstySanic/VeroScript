# CEF

## Usar o serviço

`VeroScript::Cef` fornece um serviço de navegador Chromium Embedded Framework (CEF) offscreen (`cef` / `veroscript.cef` / `0.1.0`) sem exigir uma janela filha nativa.

Use `FBrowserService::ProbeRuntime(Config)` para verificar a disponibilidade do executável auxiliar e dos recursos do CEF, depois chame `Initialize(Config, Error)`, acione `DoMessageLoopWork()` (com `OnScheduleMessagePumpWork` para despertares em inatividade) e crie instâncias `IBrowserSession` com `CreateSession(Options, Error)`. As sessões entregam buffers BGRA8 `FPaintFrame` de propriedade própria com `DirtyRects` e `DeviceScaleFactor`, e oferecem suporte a `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript` e encaminhamento de entrada de mouse/roda/teclado.

## SDK e integração

```cmake
find_package(VeroScriptCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

Nome do pacote: `vs-cef`. Habilite com `-DVEROSCRIPT_BUILD_CEF=ON` (padrão `OFF`; habilitado automaticamente quando `VEROSCRIPT_BUILD_GUI_CEF=ON`) e aponte `-DVEROSCRIPT_CEF_ROOT=<path>` para uma distribuição binária isolada do CEF. Compila `VeroScript::CEF` e o executável de subprocesso `VeroScriptCefHelper` (preparando os binários de runtime do CEF e `Resources/` ao lado do executável auxiliar). Sem `VEROSCRIPT_CEF_ROOT`, o módulo compila um fallback diagnóstico (`VEROSCRIPT_CEF_HAS_SDK=0`).

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/pt-BR/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/pt-BR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

Suporta desktop Windows (`Release/libcef.lib`), macOS (`Release/Chromium Embedded Framework.framework`) e Linux (`Release/libcef.so`). O código do VeroScript é licenciado sob MIT (`LICENSE`). O CEF é licenciado sob a Licença BSD 3-Clause e empacota o Chromium e componentes de terceiros; aplicações que distribuem binários de runtime do CEF devem incluir o `LICENSE.txt` do CEF e os créditos/avisos do Chromium da distribuição CEF escolhida (consulte [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
