# VeroScriptGraphics — Risorse e disegno 2D

<a id="graphics-service-contract"></a>

Graphics espone dispositivi, texture, sampler, geometria indicizzata e `Renderer2D` tramite `VS::Graphics`. I contratti nativi pubblici non contengono tipi SDL/Core. Sia il modulo sia il relativo contratto di servizio nativo utilizzano la versione 0.7.1. Ricompilare insieme host e provider.

Le query script su risorse, capacità e dimensioni, oltre ai risultati delle richieste completate (`GetDevice` e `GetPixels`), sono metodi `const` e funzionano con catture per valore in sola lettura. Disegno, aggiornamenti, polling/annullamento delle richieste e chiusura delle risorse richiedono un ricevitore scrivibile. Anche `GetError` esegue il polling della propria richiesta; usare `mutable` o una cattura per riferimento scrivibile per queste operazioni attive.

La geometria viene caricata una sola volta e riutilizzata. Ogni vertice negli script contiene otto double: `X,Y,U,V,R,G,B,A`; gli indici sono valori `int64` verificati. `UpdateTexture` accetta `array<uint8>` RGBA compatto. `CreateSampler` seleziona `Filter` e `AddressMode` U/V. `DrawList2D` acquisisce uno snapshot di `SetTexture`, `SetTint`, `SetTransform` e `SetBlendMode` al momento di `AddGeometry`; `PushClip` interseca i rettangoli e `PopClip` ripristina il clip precedente.

Le coordinate usano pixel disegnabili locali alla viewport, con Y verso il basso; i clip usano pixel assoluti della destinazione. `SetTransform` accetta sedici double in ordine column-major. Il layout GUI viene mappato ai pixel utilizzando `DisplayScale` di Platform. I colori dei vertici sono RGBA lineari, non premoltiplicati per impostazione predefinita; il tint è sempre non premoltiplicato. `StraightAlpha` campiona texture non premoltiplicate; `PremultipliedAlpha` campiona texture premoltiplicate. I layer traslucidi disegnati su nero trasparente memorizzano pixel premoltiplicati. La conversione sRGB segue i formati di texture/destinazione.

`RenderTexture` e `RenderSurface` accettano `target,list,clear,R,G,B,A`; le varianti `Viewport` aggiungono `x,y,width,height`. `Clear` interessa l’intera destinazione. Inizializzare le texture prima di caricare contenuti precedenti; le superfici finestra richiedono il clear. L’indisponibilità della swapchain riesce senza presentare. Chiudere geometria, sampler, texture, superfici e renderer prima del dispositivo sul suo thread proprietario. `Clear` rilascia i riferimenti della lista. Le risorse chiuse, di dispositivi estranei o in feedback vengono rifiutate. Valori predefiniti: 256 MiB per texture/trasferimento allineato, 64 MiB per geometria, 65.536 comandi/livelli di clip. Il readback sincrono usa l’API C++; gli script usano `Device.ReadTextureAsync`, quindi eseguono il polling della richiesta e leggono i pixel solo dopo il successo.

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

Le superfici finestra SDL richiedono la composizione `SDR_LINEAR` per un blending lineare coerente; una composizione non supportata fa fallire la creazione della superficie.

## Uso dell’SDK nativo installato

```cmake
find_package(VeroScriptGraphics 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Graphics)
```

<a id="vertex-color-mode"></a>

`SetVertexColorMode` seleziona `VertexColorMode::Straight` (predefinito) o `Premultiplied` indipendentemente da `Blend`. I colori RGB dei vertici già premoltiplicati restano premoltiplicati durante l’interpolazione; il tint rimane non premoltiplicato e l’output `PremultipliedAlpha` scala l’RGB per l’alfa del tint esattamente una volta. `AddGeometry` acquisisce uno snapshot di questa scelta e `Clear` ripristina `Straight`. Tutti i colori dei vertici devono comunque essere lineari; questa impostazione non decodifica sRGB.

## Composizione e ripristino manuale del dispositivo

`Composition2D` registra snapshot `AddDraw`, `BeginLayer`/`EndLayer`, `PushMask`/`PopMask`, `AddBlur`, `AddColorMatrix`, `AddShadow` e `AddBackdropBlur`. `Device.CreateCompositor2D()` riutilizza target temporanei; `CreateCompositor2DWithLimits(bytes,depth)` configura il loro budget. I valori predefiniti sono 256 MiB e 32 livelli; il builder consente 64 livelli e 65.536 comandi/disegni. L’opacità di gruppo si applica una sola volta al layer completato; le maschere alfa annidate si intersecano, incluse le maschere inverse. La sfocatura usa due passaggi separabili a 13 tap, con raggio 0..64 pixel; le ombre preservano il contenuto originale e la sfocatura dello sfondo sostituisce solo la regione mascherata. Le matrici colore contengono venti valori in ordine row-major. I pixel di composizione intermedi e finali sono RGBA lineari premoltiplicati; il compositore premoltiplica il proprio `ClearColor` non premoltiplicato e la modalità load richiede contenuti premoltiplicati. I disegni opachi devono scrivere pixel premoltiplicati compatibili. I formati delle texture gestiscono la conversione sRGB. Ambiti o budget non validi falliscono prima di modificare la destinazione finale. `Trim` rilascia i target nel pool; chiudere il compositore prima del dispositivo. `DrawList2D.SetAlphaMask`, `SetBlur`, `SetColorMatrix` e `ResetEffect` espongono effetti a singolo passaggio; `Additive` somma i canali sorgente premoltiplicati. I metodi surface del compositore accettano inoltre la larghezza/altezza disegnabile corrente prima della composizione; le varianti `Viewport` aggiungono `x,y,width,height`. Una presentazione fallita restituisce `false`. `GetPooledBytes` restituisce `int64`. `Device.GetGeneration` e `SupportsDeviceRecovery` identificano il supporto alla sostituzione manuale. `Service.RecoverDevice(previous,driver)` crea prima una sostituzione e invalida la generazione precedente solo dopo il successo. Il fallimento della creazione lascia invariata quella generazione. Dopo il successo, ricreare/ricaricare ogni asset, chiudere le vecchie superfici prima di recuperare le relative finestre, quindi chiudere le vecchie risorse e il vecchio dispositivo. `Close` sulle risorse resta valido dopo `Invalidate`. Il driver selezionato può segnalare la perdita del dispositivo tramite `Device.Poll`; il ripristino e la rigenerazione delle risorse restano azioni esplicite dell’host. `Renderer3D`, shader utente arbitrari e registrazione dei comandi dell’host non sono forniti da questa API.

Le texture temporanee del compositore usano come impostazione predefinita l’archiviazione RGBA8 sRGB; campionamento e blending degli attachment rimangono lineari. Ciò evita la perdita dei colori sRGB scuri attraverso un formato intermedio lineare a 8 bit. Il codice C++ può selezionare esplicitamente RGBA8 UNORM con la sua quantizzazione lineare; entrambi i costruttori script usano il valore predefinito sRGB. `ColorMatrix` e `AlphaMask` rispettano il campionamento `Clamp`/`Repeat`/`Mirror` per UV negativi e UV maggiori di uno. `Blur` e `Shadow` usano campionamento trasparente al di fuori del rettangolo sorgente; il loro raggio è misurato in pixel sorgente.

## Selezione dell’API grafica e lavoro asincrono

Vedere [VeroScriptSdl3 — Foundation — Selezione dell’API grafica e lavoro asincrono](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/it-IT/index.md#sdl-graphics-drivers).

<a id="asynchronous-requests"></a>

`CreateDeviceAsync`/`RecoverDeviceAsync` restituiscono `DeviceRequest`; `Device.ReadTextureAsync` restituisce `ReadbackRequest`. Eseguire il polling sul thread proprietario: `Pending` / `Succeeded` / `Failed` / `Cancelled`. `GetDevice`/`GetPixels` richiedono il successo; `GetError` restituisce diagnostica per gli script. Le impostazioni predefinite possono completarsi in modo sincrono. WebGPU nel browser rifiuta creazione sincrona, readback e `WaitIdle` con `graphics.async_required`. Cedere il ciclo del browser tra un polling e l’altro.

<a id="resource-retirement"></a>

Il ripristino invalida la generazione precedente solo dopo il successo; ricreare le risorse. `Cancel` scarta i risultati ma il lavoro nativo può comunque completarsi. Chiudere e rilasciare risorse, dispositivi e richieste, quindi raccogliere sul thread proprietario finché `Service.HasPendingRetirements()` non è `false`; cedere frame nel browser. Mantenere attivo un servizio proprietario Platform fino al termine della pulizia.

<a id="graphics-capabilities"></a>

Le capacità appartengono al dispositivo/driver selezionato. C++ usa `IDevice::GetCapabilities()`; gli script interrogano `SupportsGuiBasic`, `SupportsTransforms`, `SupportsClipMasks`, `SupportsFilters` e `SupportsDeviceRecovery`. Verificare il supporto al ripristino prima di richiedere la sostituzione e gestire gli errori; il solo nome del provider non è sufficiente. Le restrizioni SDL3 sono documentate in [Ripristino del dispositivo su UIKit](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/it-IT/index.md#uikit-device-recovery).

Ciascuno degli otto double di un vertice script deve rientrare in un `float` finito; gli indici `int64` vengono controllati prima della conversione in `uint32` nativo. `UpdateTexture` consuma esattamente `width × height × 4` byte RGBA compatti per la regione richiesta e ne preserva la codifica. `ResetTexture` ripristina il disegno a tinta unita. Le modifiche alle liste di disegno e il rendering usano il thread proprietario e non devono essere eseguiti contemporaneamente. Le eccezioni di allocazione nativa possono propagarsi attraverso C++; gli adattatori script traducono gli errori delle callback in diagnostica. Il readback restituisce i byte RGBA memorizzati e preserva l’output fornito in caso di errore; il readback nativo bloccante e `WaitIdle` non devono essere usati nei normali cicli di frame.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
