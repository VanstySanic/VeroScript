# VeroScriptPlatform — Fundação

Platform fornece contratos de janelas, métricas lógicas/em pixels, teclado, mouse, toque, texto UTF-8/IME e área de transferência. Interfaces nativas não têm dependência do Core nem do SDL; adaptadores de script opcionais expõem `VS::Platform`.

Consultas de script de capacidade, métricas de janela e snapshots de entrada são métodos const e funcionam com capturas de valor somente leitura. Consumo de eventos, redefinições de entrada e alterações de janela exigem um receptor gravável; use `mutable` ou uma captura de referência gravável para esses callbacks.

Crie serviços na thread principal da aplicação. Bombeie a fila nativa compartilhada uma vez ou use o modo externo e envie eventos normalizados. Feche superfícies gráficas antes de janelas. Drene o descarte de recursos de threads estrangeiras na thread proprietária antes do encerramento.

## Usar o SDK nativo instalado

```cmake
find_package(VeroScriptPlatform 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Platform)
```

As coordenadas de janela seguem a plataforma nativa. `ScaleX/ScaleY` convertem coordenadas de janela para pixels desenháveis; `DisplayScale` é a escala de UI preferencial em pixels. Elas podem diferir. Entrada independente de densidade usa `guiX = windowX * ScaleX / DisplayScale`; desenho usa `pixelX = guiX * DisplayScale`. Scripts consultam `window.GetDisplayScale()`. Atualize as métricas quando o tamanho em pixels ou a escala de exibição mudar.

## Múltiplos dispositivos de entrada

<a id="input-device-snapshots"></a>

`service.GetInputDevices()` retorna um snapshot com `int64 Count` e `Get(index)`. Cada dispositivo expõe `Kind`, `DeviceId`, `Name`, `Aggregate` e `Connected`. `service.GetInputState(kind,id)` retorna um snapshot imutável: `Device`, `KeyCount`, `PointerCount`, `Modifiers`, `GetKey(index)`, `GetPointer(index)`, `IsKeyDown(Key)` e `IsScanCodeDown(int)`. Campos de tecla são `Key/ScanCode/WindowId`; campos de ponteiro são `PointerId/WindowId/X/Y/Pressure/Buttons`. Índices são verificados. Consulte capacidades com `SupportsInputDevices/SupportsInputState/SupportsDeviceEvents()`.

Use `(InputDeviceKind,DeviceId)` como identidade; IDs de ponteiro têm escopo por dispositivo. Kind é `Unknown/Keyboard/Mouse/Touch/Joystick/Gamepad`. IDs zero significam explicitamente entrada agregada; enumeração física não garante identidades de evento nativo por mouse. O estado vem de eventos consumidos por este serviço; bombeie antes de consultar. Bits de modificadores no snapshot descrevem suas próprias teclas modificadoras mantidas pressionadas, sem o estado de bloqueio do sistema. Alterações de dispositivos usam `InputDeviceAdded/Removed`; eventos expõem `DeviceKind`, `DeviceName`, `AggregateDevice`, `Synthetic`.

Desconexão, alterações de foco/ciclo de vida e destruição de janela limpam teclas/contatos afetados, emitindo liberações/cancelamentos sintéticos antes do evento de motivo. `ClearInputState(windowId)` limpa uma janela, ou todas para zero, descarta entradas normalizadas enfileiradas para esse escopo e emite `InputStateReset`. Uma redefinição enviada pelo host preserva a ordem dos eventos subsequentes. Uma redefinição global sintética também sinaliza perda de notificações: limpe capturas locais/estado pressionado e re-enumere. Serviços externos têm estado independente alimentado pelo host. O backend selecionado define a descoberta nativa e as categorias de dispositivos suportadas; consulte seu guia para limitações de eventos físicos. Recompile hosts nativos e provedores juntos.

Quando um dispositivo com ID diferente de zero se desconecta, a entrada agregada mantida pressionada do mesmo tipo também é liberada de forma conservadora: sua origem física não pode ser identificada. Outras pressões agregadas precisam de entrada subsequente para serem observadas novamente. Se o roteamento de liberação ou o layout de teclado mudar, a liberação/cancelamento sintético também limpa o proprietário original da pressão.

`COMPONENTS Platform` → `VeroScript::Platform`; `COMPONENTS PlatformBindings` → `VeroScript::PlatformBindings` + `VeroScript::Core`.

## Janelas do host, cursores e captura

Window.SetCursor(Cursor,bool visible), SetMouseCapture(bool), HasMouseCapture() e IsBorrowed() estão disponíveis por meio do adaptador comum. Service.SupportsSystemCursor/SupportsMouseCapture/SupportsBorrowedWindows anunciam suporte da API; um driver nativo ainda pode rejeitar uma operação. A captura do SDL exige que essa janela possua tanto o foco de mouse quanto o foco de teclado. Perda de foco, ocultação, minimização, envio para segundo plano, encerramento e redefinição de entrada liberam a captura. A configuração do cursor se aplica enquanto a janela tem foco de mouse; sair restaura o cursor padrão visível. Hosts devem coordenar a propriedade global de cursor/captura do SDL. Em C++, IService.AttachWindow aceita FBorrowedWindowOptions com HandleKind="sdl3.window", o endereço confiável de SDL_Window e um Owner compartilhado não nulo. Endereços não são expostos a scripts. Close cancela o registro do wrapper sem destruir a janela nativa; a destruição nativa invalida o wrapper e limpa a entrada observada. Feche superfícies gráficas antes de o host destruir sua janela. Owner é retido até que o descarte do wrapper seja concluído; ele não pode impedir que um host destrua explicitamente a janela nativa antecipadamente.

Consulte [VeroScriptSdl3 — Fundação — Janelas do host, cursores e captura](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/pt-BR/index.md#host-window-retirement).

## Seleção de API gráfica e trabalho assíncrono

Crie janelas compatíveis com FWindowOptions.GraphicsApi ou Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi). A dica deve corresponder à API escolhida; janelas emprestadas já devem ser compatíveis.

Consulte [VeroScriptGraphics — Recursos e desenho 2D — Seleção de API gráfica e trabalho assíncrono](../../../../../VeroScriptGraphics/Resources/Docs/User/pt-BR/index.md#resource-retirement).

## Controles e feedback

<a id="controllers-and-feedback"></a>

`InputDeviceKind::Gamepad` expõe os slots padrão `GamepadAxis` e `GamepadButton`; `Joystick` expõe eixos/botões/hats brutos com base zero. Um dispositivo físico tem um fluxo, selecionado por seu mapeamento. IDs de dispositivo são identidades de conexão diferentes de zero, nunca IDs agregados nem IDs persistentes de hardware. Controles são globais (`WindowId=0`); use `(Kind,DeviceId)` e bombeie antes de ler snapshots. Alterações de mapeamento liberam o layout antigo e anunciam a substituição, portanto re-enumere após notificações de topologia.

Dispositivos e eventos de conexão expõem `AxisCount`, `ButtonCount`, `HatCount`, `SupportsRumble` (C++ `bRumble`). Gamepads padrão têm 6 slots de eixo e 26 slots de botão, incluindo controles ausentes em um modelo específico; controles ausentes permanecem neutros. Snapshots nativos contêm `Axes`, `ControllerButtons` e `Hats` densos; scripts usam `GetAxis(int64)` / `GetGamepadAxis(GamepadAxis)`, `IsButtonDown(int64)` / `IsGamepadButtonDown(GamepadButton)`, `GetHat(int64)->Hat` e as três contagens. Índices são verificados. Eventos `ControllerAxis`, `ControllerButtonDown/Up` e `ControllerHat` carregam `Control` e `Value`. Eixos são normalizados para [-1,1], gatilhos mapeados para [0,1]; nenhuma zona morta é imposta. Valores de hat usam o enum público `Hat`. O estado do botão vem do tipo de evento down/up.

`SupportsControllers()` e `SupportsRumble()` anunciam o suporte do serviço. Verifique `SupportsRumble` de cada dispositivo antes de chamar `Rumble(kind,id,lowFrequency,highFrequency,int64 milliseconds)`. Amplitudes devem ser finitas em 0..1 e a duração em 0..65535 ms. Uma nova chamada substitui o feedback daquele dispositivo; duração zero ou duas amplitudes zero o interrompem. Dispositivos sem suporte/desconectados e chamadas em thread incorreta falham explicitamente. O método padrão independente de backend relata sem suporte.

Redefinição completa (`ClearInputState(0)`), segundo plano/encerramento, desconexão, estouro de notificações e descarte do serviço neutralizam os controles afetados e interrompem o feedback iniciado por este serviço. Perda de foco/ocultação/minimização de janela gerenciada também neutraliza controles globais de forma conservadora; uma redefinição explícita específica de janela não limpa controles globais. Liberações de botão ausentes ou neutralização de eixo/hat são sintetizadas antes do evento de motivo. O SDL nativo já pode fornecer liberações de desconexão; estas não precisam ser sintéticas. Snapshots permanecem imutáveis. Fluxos externos aceitam metadados/entrada normalizados de controle sem abrir dispositivos nativos; este provedor SDL em modo externo não envia feedback nativo. Provedores de host podem implementar o mesmo contrato de Rumble.

Verifique `SupportsControllers()` e as capacidades de feedback de cada dispositivo. A disponibilidade física depende do sistema operacional, do dispositivo e do driver. A política de entrada em segundo plano pertence ao host. Giroscópios, touchpads de controles, trackballs e efeitos avançados de force-feedback estão fora desta interface. Recursos nativos e feedback são descartados na thread proprietária; continue drenando o descarte antes de descarregar.

<a id="window-and-events"></a>

Hosts nativos incluem `VeroScriptPlatformApi.h`: `IService` é proprietário das operações de janela/evento, `IWindow` expõe o estado da janela, e `FInputDevice` / `FInputState` representam snapshots de entrada. IDs são identidades opacas, não endereços nativos. Uma solicitação de fechamento é um evento; o host decide quando fechar. `PollEvent` separa o sucesso da operação da disponibilidade de evento e redefine um resultado vazio para `None`. `WaitEvent` aceita 0..50 milissegundos; hosts com bombeamento externo controlam a espera e fornecem eventos por meio de `SubmitEvent`. Strings de texto/IME são UTF-8 de propriedade própria, enquanto deslocamentos de seleção IME contam caracteres Unicode. `ScanCode` é um uso USB HID de página de teclado, ou zero se não mapeado. Códigos de botão do mouse são 1=esquerdo, 2=meio, 3=direito, 4=voltar, 5=avançar; a máscara de botões usa o bit N-1. Áreas de entrada de texto usam coordenadas nativas de janela; seu deslocamento do cursor é horizontal a partir de X.

## Serviços de plataforma desktop (0.6.1)

- **Área de transferência tipada (`PLAT-01`)**: `EClipboardFormat` (`Text`, `PngImage`, `FilePaths`) oferece suporte a texto UTF-8, imagens PNG e listas de caminhos de arquivo (`CF_HDROP` no Windows) junto com consultas de disponibilidade de formato.
- **Estado de janela, DPI misto e múltiplas janelas (`PLAT-02`, `PLAT-03`)**: `EWindowState` (`Normal`, `Minimized`, `Maximized`, `Fullscreen`), transições de maximizar/restaurar/tela cheia, rastreamento de `DisplayScale` em DPI misto e roteamento de eventos/diálogos em múltiplas janelas.
- **Tema do sistema e preferências de acessibilidade (`PLAT-04`, `PLAT-05`)**: `ESystemTheme` (`Unknown`, `Light`, `Dark`) e `FAccessibilityPreferences` (`bHighContrast`, `bReducedMotion`) com relato de alterações ao vivo; snapshots de acessibilidade desktop fazem ponte com o UI Automation do Win64 (`FWin32UiaBridge`).
- **Arquivos locais, impressão, bandeja, menus nativos, notificações, arrasto para fora e gestos (`PLAT-06..12`)**: `OpenLocalFile` / `RevealLocalFile`, `PrintFile` opcional (`FPrintOptions`, `FPrintResult`, `EPrintStatus`), bandeja do sistema (`FTrayOptions`, `FTrayMenuItem`, `FTrayActivation`), barra de menus nativa de janela (`FMenuItem`, `FMenuActivation`), notificações da área de trabalho (`FNotificationOptions`, `FNotificationActivation`), arrasto nativo de arquivos para fora (`EFileDragEffect`, `FFileDragOutResult`) e gestos de pinça em trackpad (`PinchGesture`). A disponibilidade é controlada por capacidades por sistema operacional e provedor.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
