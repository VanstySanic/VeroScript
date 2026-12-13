# Manutenção de multimídia

Este guia compartilhado para mantenedores define as fronteiras de provedores e o procedimento de verificação usados entre os módulos multimídia. Comportamento público e APIs permanecem no guia User de cada módulo; detalhes de implementação permanecem em seu guia Developer.

Mantenha cabeçalhos públicos independentes de tipos de terceiros. Contratos genéricos pertencem ao respectivo módulo Media; bibliotecas concretas e avisos originais pertencem ao backend selecionado. Preserve contratos de erro/saída e propriedade ao atualizar um provedor. Recompile provedor e consumidor juntos após uma mudança de contrato de serviço ou identidade do Core.

Use a entrada CMake do módulo e os testes registrados pelo seu `CMakeLists.txt` quando a execução for permitida. Valide consumidores CMake instalados, consumidores opcionais de script/provedor nativo e cada plataforma declarada separadamente. Verificações estáticas de documentos/recursos não certificam renderização, fontes, dispositivos, alvos móveis ou integração com IDEs. Mantenha medições temporárias fora dos guias User.

Preserve as licenças originais e os inventários de código-fonte fixados de cada dependência redistribuída. Textos legais de terceiros mantêm seu idioma original.

Para builds a partir do código-fonte que habilitam vinculações do Core, siga [Seleção do Core SDK](../../../../VeroScript/Resources/Docs/Developer/pt-BR/build-and-assets.md#source-core-sdk-selection).

## Guias de módulos

| Módulo | Uso | Manutenção |
| --- | --- | --- |
| VeroScriptPlatform | [User](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptGraphics | [User](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptAudio | [User](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptImage | [User](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptFont | [User](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptGui | [User](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptSdl3 | [User](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptStb | [User](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptFontBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptRmlUi | [User](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptMedia | [User](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptMediaGStreamer | [User](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptCEF | [User](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptWebView | [User](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptWebViewBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptGuiMedia | [User](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptGuiCEF | [User](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/pt-BR/index.md) |
| VeroScriptGuiWebView | [User](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/pt-BR/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/pt-BR/index.md) |

A instalação agregada de componentes de GUI e fundação usa escopos `block(SCOPE_FOR VARIABLES ...)` do CMake 3.25+. Restaure cada seleção de componente aninhado propagando `CMAKE_INSTALL_MANIFEST_FILES` e `CMAKE_ABSOLUTE_DESTINATION_FILES`. Isso mantém a instalação de dependências e seu inventário de arquivos intactos entre componentes aninhados de Gui/RmlUi/recursos; consumidores de SDK instalados e a filtragem final de lançamento permanecem verificações separadas.

<!-- docs-navigation -->

---

[Manutenção da documentação](index.md)

[en-US](../en-US/multimedia.md) · [de-DE](../de-DE/multimedia.md) · [es-ES](../es-ES/multimedia.md) · [fr-FR](../fr-FR/multimedia.md) · [it-IT](../it-IT/multimedia.md) · [ja-JP](../ja-JP/multimedia.md) · [ko-KR](../ko-KR/multimedia.md) · [pt-BR](multimedia.md) · [ru-RU](../ru-RU/multimedia.md) · [zh-CN](../zh-CN/multimedia.md) · [zh-TW](../zh-TW/multimedia.md)
