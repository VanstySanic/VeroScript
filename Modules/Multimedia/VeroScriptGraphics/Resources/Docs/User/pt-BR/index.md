# VeroScriptGraphics — Recursos e desenho 2D

<a id="graphics-service-contract"></a>

Graphics expõe dispositivos, texturas, amostradores, geometria indexada e Renderer2D por meio de VS::Graphics. Contratos nativos públicos não contêm tipos de SDL/Core. O módulo e seu contrato de serviço nativo usam ambos a versão 0.7.1. Recompile hosts e provedores juntos.

Consultas de script de recursos, capacidades e tamanhos, além de resultados de requisições concluídas (`GetDevice` e `GetPixels`), são métodos const e funcionam com capturas de valor somente leitura. Desenho, atualizações, polling/cancelamento de requisições e fechamento de recursos exigem um receptor gravável. `GetError` também faz polling de sua requisição; use `mutable` ou uma captura de referência gravável para essas operações ativas.

A geometria é enviada uma vez e reutilizada. Cada vértice de script contém oito doubles: X,Y,U,V,R,G,B,A; índices são valores int64 verificados. UpdateTexture aceita array<uint8> RGBA empacotado. CreateSampler seleciona Filter e AddressMode U/V. DrawList2D captura um snapshot de SetTexture, SetTint, SetTransform e SetBlendMode em AddGeometry; PushClip intersecta retângulos e PopClip restaura o recorte anterior.

As coordenadas usam pixels desenháveis locais à viewport, com Y para baixo; recortes usam pixels absolutos do alvo. SetTransform recebe dezesseis doubles em ordem column-major. O layout de GUI mapeia para pixels usando DisplayScale de Platform. Cores de vértice são RGBA lineares, não pré-multiplicadas por padrão; tint é sempre não pré-multiplicado. StraightAlpha amostra texturas não pré-multiplicadas; PremultipliedAlpha amostra texturas pré-multiplicadas. Camadas translúcidas desenhadas sobre preto transparente armazenam pixels pré-multiplicados. A conversão sRGB segue os formatos de textura/alvo.

RenderTexture e RenderSurface recebem target,list,clear,R,G,B,A; variantes Viewport acrescentam x,y,width,height. Clear afeta o alvo inteiro. Inicialize texturas antes de carregar conteúdo anterior; superfícies de janela exigem limpeza. Indisponibilidade de swapchain tem sucesso sem apresentar. Feche geometria, amostradores, texturas, superfícies e renderizadores antes do dispositivo em sua thread proprietária. Clear libera referências da lista. Recursos fechados, de dispositivos estrangeiros e de realimentação são rejeitados. Padrões: 256 MiB de textura/transferência alinhada, 64 MiB de geometria, 65.536 comandos/níveis de recorte. Leitura síncrona usa a API C++; scripts usam `Device.ReadTextureAsync`, depois fazem polling da requisição e leem seus pixels somente após sucesso.

```veroscript
VS::Graphics::Service graphics = VS::Graphics::Service::Create("sdl3");
VS::Graphics::Device device = graphics.CreateDevice("");
VS::Graphics::Renderer2D renderer = device.CreateRenderer2D();
array<double> vertices = {0.0,0.0,0.0,0.0,1.0,0.0,0.0,1.0,
						 32.0,0.0,1.0,0.0,1.0,0.0,0.0,1.0,
						 0.0,32.0,0.0,1.0,1.0,0.0,0.0,1.0};
array<int64> indices = {0,1,2};
VS::Graphics::Geometry2D geometry = renderer.CreateGeometry(vertices,indices);
VS::Graphics::DrawList2D list = VS::Graphics::DrawList2D::Create();
list.PushClip(0,0,64,64);
list.AddGeometry(geometry);
list.PopClip();
VS::Graphics::Texture target = device.CreateTextureWithFormat(64,64,VS::Graphics::TextureFormat::Rgba8Unorm);
renderer.RenderTexture(target,list,true,0.0,0.0,0.0,0.0);
list.Clear();
geometry.Close();
target.Close();
renderer.Close();
device.Close();
```

Superfícies de janela SDL exigem composição SDR_LINEAR para mistura linear consistente; uma composição sem suporte falha na criação da superfície.

## Usar o SDK nativo instalado

```cmake
find_package(VeroScriptGraphics 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Graphics)
```

<a id="vertex-color-mode"></a>

SetVertexColorMode seleciona VertexColorMode::Straight (padrão) ou Premultiplied independentemente de Blend. RGB de vértice já pré-multiplicado permanece pré-multiplicado durante a interpolação; tint permanece não pré-multiplicado, e a saída PremultipliedAlpha escala o RGB pelo alfa de tint exatamente uma vez. AddGeometry captura um snapshot dessa escolha e Clear restaura Straight. Todas as cores de vértice ainda devem ser lineares; esta configuração não decodifica sRGB.

## Composição e recuperação manual de dispositivo

Composition2D registra snapshots de AddDraw, BeginLayer/EndLayer, PushMask/PopMask, AddBlur, AddColorMatrix, AddShadow e AddBackdropBlur. Device.CreateCompositor2D() reutiliza alvos temporários; CreateCompositor2DWithLimits(bytes,depth) configura seu orçamento. Os padrões são 256 MiB, 32 níveis; o construtor permite 64 níveis e 65.536 comandos/desenhos. A opacidade de grupo aplica-se uma vez à camada concluída; máscaras alfa aninhadas se intersectam, incluindo máscaras inversas. Desfoque usa duas passagens separáveis de 13 taps, raio 0..64 pixels; sombras preservam o conteúdo original e desfoque de fundo substitui apenas a região mascarada. Matrizes de cor contêm vinte valores em ordem row-major. Pixels de composição intermediários e finais são RGBA lineares pré-multiplicados; o compositor pré-multiplica seu ClearColor não pré-multiplicado, e o modo load exige conteúdo pré-multiplicado. Desenhos opacos devem gravar pixels pré-multiplicados compatíveis. Formatos de textura cuidam da conversão sRGB. Escopos/orçamentos inválidos falham antes de alterar o alvo final. Trim libera alvos em pool; feche o compositor antes do dispositivo. DrawList2D.SetAlphaMask, SetBlur, SetColorMatrix e ResetEffect expõem efeitos de passagem única; Additive soma canais de origem pré-multiplicados. Métodos de superfície do compositor recebem adicionalmente a largura/altura desenháveis atuais antes da composição; variantes Viewport acrescentam x,y,width,height. Apresentação com falha retorna false. GetPooledBytes retorna int64. Device.GetGeneration e SupportsDeviceRecovery identificam suporte a substituição manual. Service.RecoverDevice(previous,driver) cria um substituto primeiro e invalida a geração anterior somente após sucesso. Falha na criação mantém essa geração inalterada. Após sucesso, recrie/envie todos os ativos, feche superfícies antigas antes de recuperar suas janelas e então feche recursos antigos e o dispositivo antigo. Resource Close permanece válido após Invalidate. O driver selecionado pode relatar perda de dispositivo por meio de Device.Poll; recuperação e restauração de recursos permanecem ações explícitas do host. Renderer3D, shaders arbitrários de usuário e gravação de comandos do host não são fornecidos por esta API.

Texturas temporárias do compositor têm como padrão armazenamento RGBA8 sRGB; amostragem e mistura de anexo permanecem lineares. Isso evita perder cores sRGB escuras por meio de um intermediário linear de 8 bits. C++ pode selecionar explicitamente RGBA8 UNORM com sua quantização linear; ambos os construtores de script usam o padrão sRGB. ColorMatrix e AlphaMask respeitam amostragem Clamp/Repeat/Mirror para UVs negativos e UVs acima de um. Blur e Shadow usam amostragem transparente fora do retângulo de origem; seu raio é medido em pixels de origem.

## Seleção de API gráfica e trabalho assíncrono

Consulte [VeroScriptSdl3 — Fundação — Seleção de API gráfica e trabalho assíncrono](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/pt-BR/index.md#sdl-graphics-drivers).

<a id="asynchronous-requests"></a>

CreateDeviceAsync/RecoverDeviceAsync retornam DeviceRequest; Device.ReadTextureAsync retorna ReadbackRequest. Faça polling na thread proprietária: Pending / Succeeded / Failed / Cancelled. GetDevice/GetPixels exigem sucesso; GetError retorna diagnósticos de script. Padrões podem ser concluídos de forma síncrona. WebGPU no navegador rejeita criação/leitura/WaitIdle síncronos com graphics.async_required. Ceda o loop do navegador entre chamadas de polling.

<a id="resource-retirement"></a>

A recuperação invalida a geração anterior somente após sucesso; reconstrua os recursos. Cancel descarta resultados, mas o trabalho nativo ainda pode ser concluído. Feche e libere recursos, dispositivos e requisições, depois colete na thread proprietária até que Service.HasPendingRetirements() seja false; ceda quadros do navegador. Mantenha um serviço proprietário de Platform até o fim da limpeza.

<a id="graphics-capabilities"></a>

Capacidades pertencem ao dispositivo/driver selecionado. C++ usa `IDevice::GetCapabilities()`; scripts consultam `SupportsGuiBasic`, `SupportsTransforms`, `SupportsClipMasks`, `SupportsFilters` e `SupportsDeviceRecovery`. Verifique o suporte de recuperação antes de solicitar substituição e trate falhas; apenas o nome de um provedor não é suficiente. As restrições do SDL3 são mantidas em [Recuperação de dispositivo no UIKit](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/pt-BR/index.md#uikit-device-recovery).

Os oito doubles de cada vértice de script devem caber em float finito; índices int64 são verificados antes da conversão para uint32 nativo. `UpdateTexture` consome exatamente largura × altura × 4 bytes RGBA empacotados para a região solicitada e preserva sua codificação. `ResetTexture` restaura o desenho sólido. Mutações da lista de desenho e renderização usam a thread proprietária e não devem ser executadas concorrentemente. Exceções de alocação nativa podem se propagar por C++; adaptadores de script traduzem falhas de callback em diagnósticos. A leitura retorna os bytes RGBA armazenados e preserva a saída fornecida em caso de falha; leitura nativa bloqueante/WaitIdle devem ficar fora de loops normais de quadros.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
