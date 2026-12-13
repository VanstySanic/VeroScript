# VeroScriptSdl3

<a id="provider-boundary"></a>

Os contratos públicos de Platform/Graphics/Audio permanecem independentes de SDL e do Core. A implementação concreta de SDL, o runtime, as opções de driver e os avisos pertencem ao VeroScriptSdl3. Valide contratos compatíveis, SDKs instalados/realocados, concessões de módulo e descarte na thread proprietária ao alterar provedores. Verificações no código-fonte não substituem a verificação real em dispositivo e plataforma.

## Compilação e hospedagem

```sh
cmake -S . -B build/visual -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF -DVEROSCRIPT_BUILD_VISUAL=ON
cmake --build build/visual --config Release
cmake --install build/visual --config Release --component VeroScriptVisual --prefix out/visual-sdk
```

## Manutenção e verificação

`VEROSCRIPT_SDL3_GRAPHICS` seleciona o registro do serviço gráfico. Seus drivers são controlados independentemente por `VEROSCRIPT_SDL3_GPU`, `VEROSCRIPT_SDL3_D3D11`, `VEROSCRIPT_SDL3_OPENGL` e `VEROSCRIPT_SDL3_WEBGPU`; WebGPU tem padrão OFF. A seleção de controles e áudio usa `VEROSCRIPT_SDL3_CONTROLLERS` e `VEROSCRIPT_SDL3_AUDIO`. WebGPU nativo usa wgpu-native v29.0.1.1 fixado via `VEROSCRIPT_WEBGPU_ROOT`; WebGPU no navegador usa o port Emdawn fixado. Mantenha os resultados reais de validação separados do suporte de compilação.

<a id="sdl-audio-build"></a>

A compilação raiz de áudio usa `VEROSCRIPT_BUILD_AUDIO=ON`; a implementação SDL usa adicionalmente `VEROSCRIPT_BUILD_SDL3=ON` e `VEROSCRIPT_SDL3_AUDIO=ON`. O ponto de entrada autônomo de fundação também oferece suporte a Audio. Qualifique drivers reais do Linux separadamente de fixtures de dispositivo fictício.

O SDL3 é proprietário dos identificadores nativos e abre cada controle uma vez. `VEROSCRIPT_SDL3_CONTROLLERS=ON` (padrão) habilita entrada de joystick/gamepad; OFF remove o suporte nativo a controles enquanto o estado externo normalizado permanece disponível. O áudio é selecionável separadamente com `VEROSCRIPT_SDL3_AUDIO`; câmera, SDL_Renderer e o subsistema háptico separado permanecem desabilitados. O backend preserva as dicas de entrada em segundo plano do host; a disponibilidade real e a vibração dependem do sistema operacional/dispositivo/driver. Giroscópios, touchpads de controles, trackballs e efeitos avançados de force-feedback estão fora desta interface. Identificadores nativos e feedback ativo são descartados na thread proprietária, inclusive após liberação final em thread estrangeira. Continue drenando o descarte antes de descarregar. Recompile hosts/provedores/ligações/consumidores de SDK juntos.

`VeroScriptSdl3ControllerTests` exercita gamepads virtuais e joysticks brutos do SDL, enumeração pré-conectada, hotplug, transições de mapeamento, estado independente, normalização, callbacks de vibração, parâmetros inválidos, limpeza e descarte na thread proprietária. Testes do backend em memória e testes de script SDL verificam a mesma ligação pública sem exigir um controle físico. Esses testes não certificam todos os controles físicos nem todos os drivers de dispositivos móveis/Apple/navegador.

`VeroScriptSdl3OpenGl.cpp` usa o caminho de janela do host para `SDL_PLATFORM_ANDROID`, `SDL_PLATFORM_IOS` e `SDL_PLATFORM_TVOS`; ele exige OpenGL ES e exatamente uma janela Platform compatível, sem uma janela auxiliar oculta. O Android conta contextos EGL retidos separadamente das reivindicações de apresentação de superfície, de modo que substituição/cancelamento preserva o dispositivo antigo até o commit. O UIKit mantém a regra de contexto exclusivo. Inicialize o Android por meio da integração da thread de eventos nativa SDLActivity/`SDL_main` do host; a prontidão da UI Java não equivale à inicialização da thread proprietária nativa do SDL. Outras plataformas ainda exigem inicialização na thread principal da aplicação. Mantenha operações de janela, dispositivo, bombeamento de eventos e descarte na thread proprietária exigida. Qualifique separadamente o comportamento de SDK/dispositivo.

[README](../../../../README.md) · [Usuário](../../User/pt-BR/index.md)

Testes de eventos sintéticos ignoram a desduplicação upstream do SDL.

`VEROSCRIPT_SDL3_GRAPHICS` é derivado dos drivers gráficos habilitados; configure essas opções de driver em vez de sobrescrever este valor derivado.

Renderizadores SDL_GPU reutilizam pares descartados de buffers de vértices/índices dentro de 128 pares / 8 MiB, limitados adicionalmente por MaxGeometryBytes. O armazenamento de upload é reutilizado; tanto o mapeamento de transferência quanto os uploads de destino alternam armazenamento que ainda esteja referenciado por trabalho em fila na GPU. O fechamento do renderizador libera armazenamento ocioso, enquanto a geometria pendente mantém sua propriedade existente e as regras de descarte na thread proprietária.

<a id="uikit-recovery-capability"></a>

Mantenha `Graphics/VeroScriptSdl3GraphicsBackend.cpp::GetCapabilities` alinhado à propriedade de contexto retido: sob SDL_PLATFORM_IOS/SDL_PLATFORM_TVOS, apenas o driver opengles limpa bDeviceRecovery. Não infira recuperação a partir do ID do provedor nem das outras sete capacidades habilitadas. O UIKit não pode criar o substituto ao lado de seu antigo proprietário EAGL; os contextos retidos independentemente no Android usam um contrato diferente. O relato de capacidades em tempo de execução e a documentação pública de recuperação devem mudar juntos.

<a id="native-provider-maintenance"></a>

O código-fonte do provedor é responsável pelos descritores de serviço específicos do SDL e pela consulta estática nomeada `veroscript_sdl3_query`; compilações de extensão nativa expõem `veroscript_extension_query`. Registre apenas os serviços e drivers gráficos incluídos na compilação, verificando cada contrato público e as capacidades reais de forma independente. Mantenha entradas de shader, dependências de driver e concessões de provedor com o SDL3 em vez de nos contratos independentes de backend. Valide descoberta estática/dinâmica, roteamento de entrada, gráficos, áudio e descarte na thread proprietária em relação a consumidores compatíveis; verificações sintéticas ou com driver fictício não certificam dispositivos físicos.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
