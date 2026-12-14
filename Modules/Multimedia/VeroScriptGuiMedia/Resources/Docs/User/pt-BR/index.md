# GUI Media

## Usar o serviço

`VeroScript::Gui::MediaExt` fornece `FMediaPlayerWidget` (`MediaPlayer`), um reprodutor de mídia de GUI que combina uma superfície de vídeo (`FExternalTextureSurface` + `FPaintContext::DrawTexture` com despertar via `RequestFrame()`), botão de reproduzir/pausar, barra de busca/progresso, exibição de tempo e diagnósticos de provedor ausente.

Crie instâncias com `FMediaPlayerWidget::Create(Host, Options, Error)`, vincule um dispositivo gráfico via `BindGraphicsDevice`, acione `Synchronize` na thread proprietária e controle a reprodução com `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized` e `SetAspectRatioMode` (`Contain`, `Cover`, `Stretch`). Instâncias `Media::ISession` de propriedade da aplicação anexadas via `AttachExternalSession` continuam reproduzindo quando o widget é desvinculado ou desmontado. Em scripts de UI do VeroScript (`VeroScriptGuiMedia.vs`), importe `VS::Gui::Media::MediaPlayer` e `VS::Gui::Media::AspectRatioMode`.

## SDK e integração

```cmake
find_package(VeroScriptGuiMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

Nome do pacote: `vs-gui-media`. Habilite com `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON` (padrão `OFF`). Vincula `VeroScript::Gui`, `VeroScript::Media` e `VeroScript::Graphics`, e permanece independente de vinculação em relação a provedores concretos como `VeroScriptMediaGStreamer`. Também compila a extensão dinâmica de GUI `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`) exportando `veroscript_gui_extension_query` para `FGuiExtensionRegistry`.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/pt-BR/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/pt-BR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

Suportado em plataformas desktop onde `VeroScriptGui` e `VeroScriptMedia` estão habilitados (Windows, macOS, Linux). A reprodução exige um provedor `Media::IService` registrado (como `VeroScriptMediaGStreamer`) ou um serviço/sessão injetado; caso contrário, o widget renderiza um espaço reservado de diagnóstico. Licenciado sob a Licença MIT (`LICENSE`).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
