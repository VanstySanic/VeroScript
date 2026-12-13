# VeroScriptGraphics — Ressourcen und 2D-Zeichnen

<a id="graphics-service-contract"></a>

Graphics stellt Geräte, Texturen, Sampler, indizierte Geometrie und `Renderer2D` über `VS::Graphics` bereit. Öffentliche native Verträge enthalten keine SDL- oder Core-Typen. Sowohl das Modul als auch sein nativer Dienstvertrag verwenden Version 0.7.1. Bauen Sie Hosts und Provider gemeinsam neu.

Skriptabfragen für Ressourcen, Fähigkeiten und Größen sowie Ergebnisse abgeschlossener Anfragen (`GetDevice` und `GetPixels`) sind `const`-Methoden und funktionieren mit schreibgeschützten Wert-Captures. Zeichnen, Aktualisierungen, das Abfragen/Abbrechen von Anfragen und das Schließen von Ressourcen erfordern einen beschreibbaren Empfänger. `GetError` fragt seine Anfrage ebenfalls ab; verwenden Sie für diese aktiven Operationen `mutable` oder eine beschreibbare Referenz-Capture.

Geometrie wird einmalig hochgeladen und wiederverwendet. Jeder Skript-Vertex enthält acht `double`-Werte: `X,Y,U,V,R,G,B,A`; Indizes sind geprüfte `int64`-Werte. `UpdateTexture` akzeptiert gepackte `array<uint8>`-RGBA-Daten. `CreateSampler` wählt `Filter` und `U`/`V` `AddressMode`. `DrawList2D` speichert beim Aufruf von `AddGeometry` Snapshots von `SetTexture`, `SetTint`, `SetTransform` und `SetBlendMode`; `PushClip` schneidet Rechtecke und `PopClip` stellt den vorherigen Clip wieder her.

Koordinaten verwenden Viewport-lokale Zeichenpixel mit nach unten zeigender Y-Achse; Clips verwenden absolute Zielpixel. `SetTransform` erwartet sechzehn spaltenweise (column-major) `double`-Werte. GUI-Layouts werden mithilfe von `Platform DisplayScale` auf Pixel abgebildet. Vertex-Farben sind lineares RGBA, standardmäßig nicht vormultipliziert (Straight); `Tint` ist stets Straight. `StraightAlpha` tastet Straight-Texturen ab; `PremultipliedAlpha` tastet vormultiplizierte Texturen ab. Halbtransparente Ebenen, die über transparentes Schwarz gezeichnet werden, speichern vormultiplizierte Pixel. Die sRGB-Konvertierung folgt den Textur-/Zielformaten.

`RenderTexture` und `RenderSurface` erwarten `target,list,clear,R,G,B,A`; Viewport-Varianten hängen `x,y,width,height` an. `Clear` betrifft das gesamte Ziel. Initialisieren Sie Texturen, bevor vorherige Inhalte geladen werden; Fenster-Surfaces erfordern ein Löschen (`clear`). Eine nicht verfügbare Swapchain gelingt ohne Präsentation. Schließen Sie Geometrie, Sampler, Texturen, Surfaces und Renderer vor dem Gerät auf dessen Owner-Thread. `Clear` gibt Referenzen der Zeichenliste frei. Geschlossene, gerätefremde und Rückkopplungsressourcen werden abgelehnt. Standardwerte: 256 MiB für Texturen/ausgerichtete Transfers, 64 MiB für Geometrie, 65.536 Befehle/Clip-Ebenen. Synchrones Zurücklesen nutzt die C++-API; Skripte verwenden `Device.ReadTextureAsync`, fragen anschließend die Anfrage ab und lesen deren Pixel erst nach Erfolg.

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

SDL-Fenster-Surfaces erfordern `SDR_LINEAR`-Komposition für konsistentes lineares Blending; eine nicht unterstützte Komposition lässt die Surface-Erstellung fehlschlagen.

## Installiertes natives SDK verwenden

```cmake
find_package(VeroScriptGraphics 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Graphics)
```

<a id="vertex-color-mode"></a>

`SetVertexColorMode` wählt unabhängig von `Blend` zwischen `VertexColorMode::Straight` (Standard) und `Premultiplied`. Bereits vormultipliziertes Vertex-RGB bleibt bei der Interpolation vormultipliziert; `Tint` bleibt Straight, und die `PremultipliedAlpha`-Ausgabe skaliert RGB genau einmal mit dem Tint-Alpha. `AddGeometry` speichert diese Auswahl im Snapshot, und `Clear` stellt `Straight` wieder her. Alle Vertex-Farben müssen weiterhin linear sein; diese Einstellung decodiert kein sRGB.

## Komposition und manuelle Gerätewiederherstellung

`Composition2D` zeichnet `AddDraw`-Snapshots, `BeginLayer`/`EndLayer`, `PushMask`/`PopMask`, `AddBlur`, `AddColorMatrix`, `AddShadow` und `AddBackdropBlur` auf. `Device.CreateCompositor2D()` verwendet temporäre Ziele wieder; `CreateCompositor2DWithLimits(bytes,depth)` konfiguriert deren Budget. Die Standardwerte betragen 256 MiB und 32 Ebenen; der Builder erlaubt 64 Ebenen und 65.536 Befehle/Zeichenvorgänge. Gruppendeckkraft wird einmal auf die fertige Ebene angewendet; verschachtelte Alpha-Masken werden geschnitten, einschließlich invertierter Masken. Weichzeichner nutzt zwei separierbare 13-Tap-Durchläufe mit einem Radius von 0..64 Pixeln; Schatten bewahren den ursprünglichen Inhalt, und Backdrop-Blur ersetzt nur den maskierten Bereich. Farbmatrizen enthalten zwanzig zeilenweise (row-major) Werte. Zwischen- und Endpixel der Komposition sind vormultipliziertes lineares RGBA; der Compositor multipliziert seine Straight-`ClearColor` vor, und der Lade-Modus erfordert vormultiplizierte Inhalte. Opake Zeichenvorgänge müssen kompatible vormultiplizierte Pixel schreiben. Texturformate übernehmen die sRGB-Konvertierung. Ungültige Scopes oder Budgets schlagen fehl, bevor das Endziel verändert wird. `Trim` gibt gepoolte Ziele frei; schließen Sie den Compositor vor dem Gerät. `DrawList2D.SetAlphaMask`, `SetBlur`, `SetColorMatrix` und `ResetEffect` stellen Einzeldurchlauf-Effekte bereit; `Additive` addiert vormultiplizierte Quellkanäle. Surface-Methoden des Compositors nehmen zusätzlich die aktuelle Zeichenbreite und -höhe vor der Komposition entgegen; Viewport-Varianten hängen `x,y,width,height` an. Eine fehlgeschlagene Präsentation gibt `false` zurück. `GetPooledBytes` gibt `int64` zurück. `Device.GetGeneration` und `SupportsDeviceRecovery` kennzeichnen die Unterstützung manueller Geräteersetzung. `Service.RecoverDevice(previous,driver)` erstellt zuerst einen Ersatz und macht die vorherige Generation erst nach Erfolg ungültig. Ein Fehlschlag bei der Erstellung lässt diese Generation unverändert. Erstellen Sie nach Erfolg alle Assets neu bzw. laden Sie sie erneut hoch, schließen Sie alte Surfaces, bevor ihre Fenster zurückgefordert werden, und schließen Sie anschließend alte Ressourcen sowie das alte Gerät. `Close` auf Ressourcen bleibt nach `Invalidate` gültig. Der gewählte Treiber kann Geräteverlust über `Device.Poll` melden; Wiederherstellung und Ressourcen-Neuaufbau bleiben explizite Host-Aktionen. `Renderer3D`, beliebige benutzerdefinierte Shader und Host-Befehlsaufzeichnung werden von dieser API nicht bereitgestellt.

Temporäre Compositor-Texturen verwenden standardmäßig RGBA8-sRGB-Speicherung; Sampling und Attachment-Blending bleiben linear. Dadurch wird vermieden, dass dunkle sRGB-Farben durch ein lineares 8-Bit-Zwischenformat verloren gehen. C++ kann explizit RGBA8 UNORM mit dessen linearer Quantisierung wählen; beide Skript-Konstruktoren verwenden den sRGB-Standard. `ColorMatrix` und `AlphaMask` beachten `Clamp`/`Repeat`/`Mirror`-Sampling für negative UVs und UVs größer als eins. `Blur` und `Shadow` nutzen transparentes Sampling außerhalb des Quellrechtecks; ihr Radius wird in Quellpixeln gemessen.

## Auswahl der Grafik-API und asynchrone Arbeit

Siehe [VeroScriptSdl3 — Grundlagen — Auswahl der Grafik-API und asynchrone Arbeit](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/de-DE/index.md#sdl-graphics-drivers).

<a id="asynchronous-requests"></a>

`CreateDeviceAsync`/`RecoverDeviceAsync` geben `DeviceRequest` zurück; `Device.ReadTextureAsync` gibt `ReadbackRequest` zurück. Fragen Sie auf dem Owner-Thread ab: `Pending` / `Succeeded` / `Failed` / `Cancelled`. `GetDevice`/`GetPixels` erfordern Erfolg; `GetError` liefert Skriptdiagnosen. Standardpfade können synchron abgeschlossen werden. Browser-WebGPU lehnt synchrone Erstellung, synchrones Zurücklesen und `WaitIdle` mit `graphics.async_required` ab. Geben Sie zwischen Abfragen die Kontrolle an die Browser-Ereignisschleife ab.

<a id="resource-retirement"></a>

Die Wiederherstellung macht die vorherige Generation erst nach Erfolg ungültig; bauen Sie Ressourcen neu auf. Ein Abbruch verwirft Ergebnisse, jedoch kann native Arbeit noch abgeschlossen werden. Schließen und lösen Sie Ressourcen, Geräte und Anfragen und sammeln Sie anschließend auf dem Owner-Thread ein, bis `Service.HasPendingRetirements()` `false` liefert; geben Sie im Browser Frames ab. Halten Sie einen Platform-Owner-Dienst bis zum Abschluss der Bereinigung aktiv.

<a id="graphics-capabilities"></a>

Fähigkeiten gehören zum gewählten Gerät/Treiber. C++ verwendet `IDevice::GetCapabilities()`; Skripte fragen `SupportsGuiBasic`, `SupportsTransforms`, `SupportsClipMasks`, `SupportsFilters` und `SupportsDeviceRecovery` ab. Prüfen Sie die Wiederherstellungsunterstützung vor dem Anfordern eines Ersatzes und behandeln Sie Fehler; ein Provider-Name allein genügt nicht. Die SDL3-Einschränkungen werden unter [UIKit-Gerätewiederherstellung](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/de-DE/index.md#uikit-device-recovery) gepflegt.

Die acht `double`-Werte jedes Skript-Vertex müssen in endliche `float`-Werte passen; `int64`-Indizes werden vor der Konvertierung in natives `uint32` geprüft. `UpdateTexture` verbraucht genau `width × height × 4` gepackte RGBA-Bytes für den angeforderten Bereich und behält deren Kodierung bei. `ResetTexture` stellt einfarbiges Zeichnen wieder her. Änderungen an Zeichenlisten und das Rendern erfolgen auf dem Owner-Thread und dürfen nicht nebenläufig ausgeführt werden. Native Allokationsausnahmen können durch C++ propagieren; Skript-Adapter übersetzen Callback-Fehler in Diagnosen. Das Zurücklesen liefert gespeicherte RGBA-Bytes und lässt die übergebene Ausgabe bei Fehlern unverändert; blockierendes natives Zurücklesen und `WaitIdle` gehören nicht in reguläre Frame-Schleifen.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
