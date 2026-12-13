# Manutenção do VeroScriptCEF

## Propriedade do código-fonte e limites

Este módulo é responsável pelo serviço CEF offscreen (`FBrowserService`, `IBrowserSession`, `FPaintFrame`) e pelo ponto de entrada de subprocesso (`Private/VeroScriptCefHelperMain.cpp`). Sua API pública é declarada em [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h), mantendo privados ao módulo todos os cabeçalhos do CEF e `libcef_dll_wrapper` (`VeroScriptCefWrapper`, compilado com C++20 e CRT correspondente ao host).

## Compilação, alvos e verificação

Controlado por `VEROSCRIPT_BUILD_CEF=OFF` (habilitado automaticamente por `VEROSCRIPT_BUILD_GUI_CEF=ON`) e `-DVEROSCRIPT_CEF_ROOT=<path>`. Instala `VeroScriptCEF`, `VeroScriptCefHelper`, `VeroScriptCefWrapper` opcional, runtime/recursos do CEF preparados e `Resources/Licenses/NOTICE.txt` (`licenses/CEF`) sob o componente `VeroScriptCEF`. Os testes ficam em [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp) (`VeroScriptCefTests`) e são executados tanto em compilações com SDK quanto em compilações de fallback diagnóstico.

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
