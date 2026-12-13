# VeroScriptSdl3 — Fundação

Hosts de script devem selecionar explicitamente um backend de VM; registrar ligações de Platform, Graphics ou Audio não seleciona um. Execute o host de exemplo a partir do código-fonte com `VeroScriptVisualExample --vm-backend <VM-library-or-directory> program.vs`. `--check program.vs` valida scripts comuns sem uma VM. Quando uma VM é fornecida, o exemplo passa a mesma fábrica para compilação e execução para que processadores de compilação de script usem o backend selecionado. SDKs de serviços nativos permanecem independentes das implementações de VM.

O backend SDL3 usa SDL 3.4.18 e o ID de provedor `sdl3`. Ele fornece `platform/sdl3`, além de `graphics/sdl3` e `audio/sdl3` quando essas capacidades estão incluídas no pacote instalado. Platform, Graphics e Audio compartilham o runtime do SDL.

O registro não inicializa o SDL. Crie e opere serviços na thread principal/proprietária da aplicação. A renderização offscreen ainda precisa de um driver de vídeo/gráficos utilizável. Recursos retidos mantêm o provedor ativo; drene o descarte na thread proprietária antes do encerramento. A disponibilidade depende das capacidades instaladas, do sistema operacional e do dispositivo.

## Usar o SDK nativo instalado

```cmake
find_package(VeroScriptSdl3 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Sdl3)
```

`VeroScript::Platform`, `VeroScript::Graphics`, `VeroScript::Sdl3`; `VeroScript::PlatformBindings` / `VeroScript::GraphicsBindings` → `VeroScript::Core`.

Consulte [VeroScriptGraphics — Recursos e desenho 2D](../../../../../../VeroScriptGraphics/Resources/Docs/User/pt-BR/index.md#graphics-service-contract).

Consulte [VeroScriptGraphics — Recursos e desenho 2D — Usar o SDK nativo instalado](../../../../../../VeroScriptGraphics/Resources/Docs/User/pt-BR/index.md#vertex-color-mode).

## Dispositivos de entrada

[Platform: Múltiplos dispositivos de entrada](../../../../../../VeroScriptPlatform/Resources/Docs/User/pt-BR/index.md)

Consulte [VeroScriptPlatform — Fundação — Múltiplos dispositivos de entrada](../../../../../../VeroScriptPlatform/Resources/Docs/User/pt-BR/index.md#input-device-snapshots).

Desconexão, alterações de foco/ciclo de vida e destruição de janela limpam teclas/contatos afetados, emitindo liberações/cancelamentos sintéticos antes do evento de motivo. `ClearInputState(windowId)` limpa uma janela, ou todas para zero, descarta entradas normalizadas enfileiradas para esse escopo e emite `InputStateReset`. Uma redefinição enviada pelo host preserva a ordem dos eventos subsequentes. Uma redefinição global sintética também sinaliza perda de notificações: limpe capturas locais/estado pressionado e re-enumere. Serviços externos têm estado independente alimentado pelo host. O SDL reconcilia a topologia de toque durante o bombeamento/enumeração a cada 250 ms; alterações de teclado/mouse seguem eventos ordenados do SDL. Dispositivos de caneta dedicados estão fora desta implementação. Recompile hosts nativos e provedores juntos.

Consulte [VeroScriptPlatform — Fundação — Múltiplos dispositivos de entrada](../../../../../../VeroScriptPlatform/Resources/Docs/User/pt-BR/index.md#input-device-snapshots).

O SDL fixado desduplica transições de teclado usando o estado global de scan-code. Múltiplos teclados físicos mantendo a mesma tecla pressionada podem produzir uma repetição aparente e uma liberação ausente. IDs de origem ou o modo bruto de teclado não garantem estado físico completo por teclado. Snapshots de Platform rastreiam com precisão o fluxo de eventos entregue; use um host externo com transições completas de dispositivo quando essa garantia física for necessária.

## Janelas do host, cursores e captura

Window.SetCursor(Cursor,bool visible), SetMouseCapture(bool), HasMouseCapture() e IsBorrowed() estão disponíveis por meio do adaptador comum. Service.SupportsSystemCursor/SupportsMouseCapture/SupportsBorrowedWindows anunciam suporte da API; um driver nativo ainda pode rejeitar uma operação. A captura do SDL exige que essa janela possua tanto o foco de mouse quanto o foco de teclado. Perda de foco, ocultação, minimização, envio para segundo plano, encerramento e redefinição de entrada liberam a captura. A configuração do cursor se aplica enquanto a janela tem foco de mouse ou possui captura; sair restaura o cursor padrão visível, a menos que o arrasto retenha a captura. Hosts devem coordenar a propriedade global de cursor/captura do SDL. Em C++, IService.AttachWindow aceita FBorrowedWindowOptions com HandleKind="sdl3.window", o endereço confiável de SDL_Window e um Owner compartilhado não nulo. Endereços não são expostos a scripts. Close cancela o registro do wrapper sem destruir a janela nativa; a destruição nativa invalida o wrapper e limpa a entrada observada. Feche superfícies gráficas antes de o host destruir sua janela. Owner é retido até que o descarte do wrapper seja concluído; ele não pode impedir que um host destrua explicitamente a janela nativa antecipadamente.

Cursores de sistema exigem um cursor padrão nativo. O SDL empacotado anuncia captura explícita apenas para windows, cocoa e x11. Outros drivers mantêm captura lógica na GUI sem solicitar captura SDL sem suporte.

<a id="host-window-retirement"></a>

O backend SDL libera sua reivindicação de janela GPU durante o evento de destruição nativa, incluindo descarte pendente de superfície em thread estrangeira; um Close posterior permanece idempotente. Essa observação exige que SDL_EVENT_WINDOW_DESTROYED permaneça habilitado e sem filtragem. Hosts que suprimem esse evento devem fechar superfícies e wrappers antes de destruir a janela nativa.

## Seleção de API gráfica e trabalho assíncrono

<a id="sdl-graphics-drivers"></a>

Selecione um driver disponível no provedor instalado: `direct3d11` ou `direct3d11-warp` no Windows, `opengl` (3.3 core), `opengles` (ES 3.0) ou o `webgpu` opcional. SDL_GPU fornece Direct3D 12, Vulkan ou Metal onde houver suporte. Consulte o serviço selecionado e trate um driver indisponível como erro.

Crie janelas compatíveis com FWindowOptions.GraphicsApi ou Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi). A dica deve corresponder à API escolhida; janelas emprestadas já devem ser compatíveis.

Para Android e o driver opcional `opengles` em iOS/iPadOS/tvOS, crie exatamente uma janela Platform compatível com `GraphicsApi="opengles"` antes de criar o dispositivo. Contextos EGL do Android podem reter essa janela de forma independente, de modo que a recuperação pode preparar um substituto enquanto o dispositivo antigo permanece ativo; apenas uma superfície pode deter a apresentação por vez. O UIKit retém um contexto para a janela. Dispositivos aceitam superfícies apenas para sua janela retida. Feche superfícies e recursos antes de dispositivos/janelas; fechar a janela invalida seus dispositivos. O driver padrão SDL_GPU tem um caminho de hospedagem separado.

Consulte [VeroScriptGraphics — Recursos e desenho 2D — Seleção de API gráfica e trabalho assíncrono](../../../../../../VeroScriptGraphics/Resources/Docs/User/pt-BR/index.md#asynchronous-requests).

Consulte [VeroScriptGraphics — Recursos e desenho 2D — Seleção de API gráfica e trabalho assíncrono](../../../../../../VeroScriptGraphics/Resources/Docs/User/pt-BR/index.md#resource-retirement).

WebGPU exige o runtime nativo correspondente ou o port de navegador e seus avisos originais. Trabalho no navegador exige criação assíncrona e cessão de quadros; o suporte nativo e o suporte de navegador devem ser avaliados separadamente para o SDK e alvo selecionados.

A seleção padrão de API é compartilhada por CreateDevice e CreateDeviceAsync. Uma compilação nativa somente WebGPU com driver vazio usa o caminho de requisição assíncrona. No DX11, Device.Poll detecta remoção e invalida recursos do dispositivo; a recuperação ainda exige reconstruir ativos. O cancelamento em WebGPU é seguro antes/depois da conclusão e quando repetido; uma falha em GetPixels preserva sua saída.

## Controles e feedback

Consulte [VeroScriptPlatform — Fundação — Controles e feedback](../../../../../../VeroScriptPlatform/Resources/Docs/User/pt-BR/index.md#controllers-and-feedback).

## Áudio

Quando o áudio está incluído, o provedor SDL fornece `audio/sdl3` (`veroscript.audio`, 0.7.1). `CreateAudio` inicializa apenas o áudio, compartilhando o runtime SDL existente. `VS::Audio` fornece fluxos de reprodução/gravação, snapshots de dispositivos e alterações de topologia coalescidas, filas PCM limitadas e controle de ganho/pausa. A conversão nativa de fluxo trata taxas de amostragem e canais; o módulo público Audio decodifica RIFF/WAVE PCM/float não comprimido sem dispositivo.

Fluxos iniciam pausados e são independentes. Estouro de gravação limpa dados não lidos e retém seu sinalizador; a thread de áudio não executa callbacks de script. Feche fluxos e drene o descarte na thread proprietária. Um SDK Linux implantado precisa de um driver real como ALSA/PulseAudio. Permissões de microfone e gestos de usuário no navegador pertencem ao host; a disponibilidade de dispositivos deve ser verificada no alvo real.

<a id="audio-event-pumping"></a>

Chame `PollEvent()` ou `GetDevices()` regularmente na thread proprietária. O adaptador SDL3 bombeia callbacks da thread principal e notificações nativas sem remover os eventos SDL do host, inclusive para aplicações somente de áudio. O estado de conexão usa enumeração de dispositivos ao vivo; um formato retido por um fluxo antigo não comprova que seu dispositivo está online.

<a id="uikit-device-recovery"></a>

Em iOS/iPadOS/tvOS, o dispositivo `opengles` relata `bDeviceRecovery == false` (`SupportsDeviceRecovery()` em scripts). Sua janela permite um contexto EAGL retido, portanto não prepare um substituto ao lado do dispositivo antigo com RecoverDevice/RecoverDeviceAsync. Feche e libere as superfícies, os recursos e o dispositivo antigos, drene o descarte na thread proprietária e então crie um novo dispositivo e envie os ativos novamente. Outros drivers têm suas próprias capacidades de dispositivo; regras de substituição EGL no Android não estabelecem suporte de recuperação no UIKit.

## Capacidades desktop e integração de host Android (0.6.1)

- **Área de transferência, janelas, tema e arquivos (`PLAT-01..04`, `PLAT-06/07`)**: Implementa área de transferência tipada (texto UTF-8, imagens PNG, caminhos de arquivo `CF_HDROP` no Windows), maximizar/restaurar/tela cheia de janelas e rastreamento de `DisplayScale` em DPI misto, roteamento de eventos/diálogos em múltiplas janelas, detecção de tema do sistema e movimento reduzido/alto contraste, `OpenLocalFile`/`RevealLocalFile` e `PrintFile` opcional (incluindo `NSPrintOperation` de PDF do Cocoa no macOS).
- **Bandeja Win64, barra de menus nativa, notificações e arrasto OLE para fora (`PLAT-08..11`)**: Fornece ícones na bandeja do sistema `SDL_tray` no Win64, barras de menus nativas Win32 em janelas, notificações da área de trabalho e arrasto de arquivos para fora via OLE `DoDragDrop` no Win64.
- **Pinça em trackpad Cocoa e host SDL3 no Android (`PLAT-12`, `MOBILE-03`)**: Traduz gestos de pinça em trackpad do Cocoa no macOS em eventos `PinchGesture`. Apps GUI no Android consomem o host Java `SDLActivity` do SDL3 diretamente dos arquivos-fonte Java incorporados/instalados do SDL3.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
