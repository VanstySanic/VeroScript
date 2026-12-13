# GUI Media

## Uso del servizio

`VeroScript::Gui::MediaExt` fornisce `FMediaPlayerWidget` (`MediaPlayer`), un lettore multimediale GUI che combina una superficie video (`FExternalTextureSurface` + `FPaintContext::DrawTexture` con risveglio `RequestFrame()`), pulsante riproduci/pausa, barra di ricerca/avanzamento, visualizzazione del tempo e diagnostica di provider mancante.

Creare istanze con `FMediaPlayerWidget::Create(Host, Options, Error)`, associare un dispositivo grafico tramite `BindGraphicsDevice`, eseguire `Synchronize` sul thread proprietario e controllare la riproduzione con `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized` e `SetAspectRatioMode` (`Contain`, `Cover`, `Stretch`). Le istanze `Media::ISession` di proprietà dell’applicazione collegate tramite `AttachExternalSession` continuano la riproduzione quando il widget si scollega o viene smontato. Negli script UI VeroScript (`VeroScriptGuiMedia.vs`), importare `VS::Gui::Media::MediaPlayer` e `VS::Gui::Media::AspectRatioMode`.

## SDK e integrazione

```cmake
find_package(VeroScriptGuiMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

Nome del pacchetto: `vs-gui-media`. Abilitare con `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON` (predefinito `OFF`). Collega `VeroScript::Gui`, `VeroScript::Media` e `VeroScript::Graphics`, e rimane indipendente a livello di linking da provider concreti come `VeroScriptMediaGStreamer`. Compila inoltre l’estensione GUI dinamica `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`) che esporta `veroscript_gui_extension_query` per `FGuiExtensionRegistry`.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/it-IT/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/it-IT/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Supportato sulle piattaforme desktop dove sono abilitati `VeroScriptGui` e `VeroScriptMedia` (Windows, macOS, Linux). La riproduzione richiede un provider `Media::IService` registrato (come `VeroScriptMediaGStreamer`) oppure un servizio/sessione iniettato; in caso contrario il widget visualizza un segnaposto diagnostico. Distribuito con licenza MIT (`LICENSE`).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
