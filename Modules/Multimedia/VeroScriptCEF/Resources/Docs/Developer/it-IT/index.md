# Manutenzione di VeroScriptCEF

## Proprietà del codice e confini

Questo modulo detiene il servizio CEF off-screen (`FBrowserService`, `IBrowserSession`, `FPaintFrame`) e il punto di ingresso del sottoprocesso (`Private/VeroScriptCefHelperMain.cpp`). La sua API pubblica è dichiarata in [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h), mantenendo tutti gli header CEF e `libcef_dll_wrapper` (`VeroScriptCefWrapper`, compilato con C++20 e CRT host corrispondente) privati del modulo.

## Compilazione, target e verifica

Controllato da `VEROSCRIPT_BUILD_CEF=OFF` (abilitato automaticamente da `VEROSCRIPT_BUILD_GUI_CEF=ON`) e `-DVEROSCRIPT_CEF_ROOT=<path>`. Installa `VeroScriptCEF`, `VeroScriptCefHelper`, l’opzionale `VeroScriptCefWrapper`, il runtime/le risorse CEF preparati e `Resources/Licenses/NOTICE.txt` (`licenses/CEF`) sotto il componente `VeroScriptCEF`. I test risiedono in [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp) (`VeroScriptCefTests`) e vengono eseguiti sia nelle build con SDK sia in quelle con fallback diagnostico.

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
