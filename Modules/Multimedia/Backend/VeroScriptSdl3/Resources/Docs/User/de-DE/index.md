# VeroScriptSdl3 — Grundlagen

Skript-Hosts müssen explizit ein VM-Backend auswählen; das Registrieren von Platform-, Graphics- oder Audio-Bindings wählt noch keines aus. Starten Sie den Quellcode-Beispiel-Host mit `VeroScriptVisualExample --vm-backend <VM-library-or-directory> program.vs`. `--check program.vs` validiert normale Skripte ohne VM. Wenn eine VM angegeben wird, übergibt das Beispiel dieselbe Factory an Kompilierung und Ausführung, sodass Skript-Compile-Prozessoren das gewählte Backend nutzen. Native Dienst-SDKs bleiben unabhängig von VM-Implementierungen.

Das SDL3-Backend verwendet SDL 3.4.18 und die Provider-ID `sdl3`. Es stellt `platform/sdl3` bereit sowie `graphics/sdl3` und `audio/sdl3`, sofern diese Fähigkeiten im installierten Paket enthalten sind. Platform, Graphics und Audio teilen sich die SDL-Laufzeit.

Die Registrierung initialisiert SDL nicht. Erstellen und betreiben Sie Dienste auf dem Haupt-/Owner-Thread der Anwendung. Offscreen-Rendering erfordert dennoch einen nutzbaren Video-/Grafiktreiber. Gehaltene Ressourcen halten den Provider aktiv; verarbeiten Sie ausstehende Owner-Thread-Freigaben vor dem Herunterfahren vollständig. Die Verfügbarkeit hängt von den installierten Fähigkeiten, dem Betriebssystem und dem Gerät ab.

## Installiertes natives SDK verwenden

```cmake
find_package(VeroScriptSdl3 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Sdl3)
```

`VeroScript::Platform`, `VeroScript::Graphics`, `VeroScript::Sdl3`; `VeroScript::PlatformBindings` / `VeroScript::GraphicsBindings` → `VeroScript::Core`.

Siehe [VeroScriptGraphics — Ressourcen und 2D-Zeichnen](../../../../../../VeroScriptGraphics/Resources/Docs/User/de-DE/index.md#graphics-service-contract).

Siehe [VeroScriptGraphics — Ressourcen und 2D-Zeichnen — Installiertes natives SDK verwenden](../../../../../../VeroScriptGraphics/Resources/Docs/User/de-DE/index.md#vertex-color-mode).

## Eingabegeräte

[Platform: Mehrere Eingabegeräte](../../../../../../VeroScriptPlatform/Resources/Docs/User/de-DE/index.md)

Siehe [VeroScriptPlatform — Grundlagen — Mehrere Eingabegeräte](../../../../../../VeroScriptPlatform/Resources/Docs/User/de-DE/index.md#input-device-snapshots).

Trennungen, Fokus-/Lebenszyklusänderungen und das Zerstören von Fenstern setzen betroffene Tasten/Kontakte zurück und senden synthetische Freigabe-/Abbruchereignisse vor dem auslösenden Ereignis. `ClearInputState(windowId)` setzt ein einzelnes Fenster zurück oder bei null alle Fenster, verwirft eingereihte normalisierte Eingaben für diesen Bereich und sendet `InputStateReset`. Ein vom Host eingereichter Reset bewahrt die nachfolgende Ereignisreihenfolge. Ein synthetischer globaler Reset signalisiert zudem einen Benachrichtigungsverlust: Setzen Sie lokale Captures/gedrückte Zustände zurück und führen Sie eine erneute Aufzählung durch. Externe Dienste besitzen einen unabhängigen, vom Host gespeisten Zustand. SDL gleicht die Touch-Topologie beim Pumping/Aufzählen alle 250 ms ab; Tastatur- und Mausänderungen folgen geordneten SDL-Ereignissen. Dedizierte Stiftgeräte liegen außerhalb dieser Implementierung. Bauen Sie native Hosts und Provider gemeinsam neu.

Siehe [VeroScriptPlatform — Grundlagen — Mehrere Eingabegeräte](../../../../../../VeroScriptPlatform/Resources/Docs/User/de-DE/index.md#input-device-snapshots).

Das gepinnte SDL dedupliziert Tastaturübergänge mithilfe des globalen Scan-Code-Zustands. Mehrere physische Tastaturen, die dieselbe Taste gedrückt halten, können eine scheinbare Wiederholung und ein fehlendes Loslassen erzeugen. Quell-IDs oder der Raw-Keyboard-Modus garantieren keinen vollständigen physischen Zustand pro Tastatur. Platform-Snapshots verfolgen den gelieferten Ereignisstrom exakt; verwenden Sie einen externen Host mit vollständigen Geräteübergängen, wenn diese physische Garantie erforderlich ist.

## Host-Fenster, Cursor und Capture

`Window.SetCursor(Cursor,bool visible)`, `SetMouseCapture(bool)`, `HasMouseCapture()` und `IsBorrowed()` stehen über den gemeinsamen Adapter zur Verfügung. `Service.SupportsSystemCursor`/`SupportsMouseCapture`/`SupportsBorrowedWindows` geben die API-Unterstützung an; ein nativer Treiber kann eine Operation dennoch ablehnen. SDL-Capture erfordert, dass das betreffende Fenster sowohl den Maus- als auch den Tastaturfokus besitzt. Fokusverlust, Verbergen, Minimieren, Wechsel in den Hintergrund, Beenden und Eingabe-Resets geben Capture frei. Die Cursor-Konfiguration gilt, solange das Fenster den Mausfokus oder Capture besitzt; beim Verlassen wird der standardmäßige sichtbare Cursor wiederhergestellt, sofern kein Ziehvorgang Capture hält. Hosts müssen den globalen SDL-Cursor-/Capture-Besitz koordinieren. In C++ akzeptiert `IService.AttachWindow` `FBorrowedWindowOptions` mit `HandleKind="sdl3.window"`, der vertrauenswürdigen `SDL_Window`-Adresse und einem nicht-leeren gemeinsamen `Owner`. Adressen werden Skripten nicht offengelegt. `Close` meldet den Wrapper ab, ohne das native Fenster zu zerstören; eine native Zerstörung macht den Wrapper ungültig und löscht beobachtete Eingaben. Schließen Sie Grafik-Surfaces, bevor der Host sein Fenster zerstört. `Owner` bleibt erhalten, bis die Freigabe des Wrappers abgeschlossen ist; er kann jedoch nicht verhindern, dass ein Host das native Fenster vorzeitig explizit zerstört.

System-Cursor erfordern einen nativen Standard-Cursor. Das gebündelte SDL meldet explizites Capture nur für `windows`, `cocoa` und `x11`. Andere Treiber behalten logisches GUI-Capture bei, ohne nicht unterstütztes SDL-Capture anzufordern.

<a id="host-window-retirement"></a>

Das SDL-Backend gibt seinen GPU-Fensteranspruch während des nativen Zerstörungsereignisses frei, einschließlich ausstehender Surface-Freigaben von fremden Threads; ein späteres `Close` bleibt idempotent. Diese Beobachtung setzt voraus, dass `SDL_EVENT_WINDOW_DESTROYED` aktiviert und ungefiltert bleibt. Hosts, die dieses Ereignis unterdrücken, müssen Surfaces und Wrapper schließen, bevor sie das native Fenster zerstören.

## Auswahl der Grafik-API und asynchrone Arbeit

<a id="sdl-graphics-drivers"></a>

Wählen Sie einen im installierten Provider verfügbaren Treiber: `direct3d11` oder `direct3d11-warp` unter Windows, `opengl` (3.3 Core), `opengles` (ES 3.0) oder optional `webgpu`. `SDL_GPU` stellt Direct3D 12, Vulkan oder Metal bereit, sofern unterstützt. Fragen Sie den gewählten Dienst ab und behandeln Sie einen nicht verfügbaren Treiber als Fehler.

Erstellen Sie kompatible Fenster mit `FWindowOptions.GraphicsApi` oder `Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi)`. Der Hinweis muss zur gewählten API passen; ausgeliehene Fenster müssen bereits kompatibel sein.

Erstellen Sie für Android und den optionalen iOS-/iPadOS-/tvOS-Treiber `opengles` genau ein kompatibles Platform-Fenster mit `GraphicsApi="opengles"`, bevor Sie das Gerät erstellen. Android-EGL-Kontexte können dieses Fenster unabhängig halten, sodass die Wiederherstellung einen Ersatz vorbereiten kann, solange das alte Gerät noch aktiv ist; es kann jedoch immer nur ein Surface die Präsentation besitzen. UIKit hält einen Kontext für das Fenster. Geräte akzeptieren Surfaces nur für ihr gehaltenes Fenster. Schließen Sie Surfaces und Ressourcen vor Geräten/Fenstern; das Schließen des Fensters macht seine Geräte ungültig. Der Standardtreiber `SDL_GPU` verwendet einen separaten Hosting-Pfad.

Siehe [VeroScriptGraphics — Ressourcen und 2D-Zeichnen — Auswahl der Grafik-API und asynchrone Arbeit](../../../../../../VeroScriptGraphics/Resources/Docs/User/de-DE/index.md#asynchronous-requests).

Siehe [VeroScriptGraphics — Ressourcen und 2D-Zeichnen — Auswahl der Grafik-API und asynchrone Arbeit](../../../../../../VeroScriptGraphics/Resources/Docs/User/de-DE/index.md#resource-retirement).

WebGPU erfordert die passende native Laufzeit oder den Browser-Port sowie die zugehörigen ursprünglichen Lizenzhinweise. Browser-Arbeit erfordert asynchrone Erstellung und das Abgeben der Kontrolle zwischen Frames; native und Browser-Unterstützung müssen für das gewählte SDK und Ziel getrennt bewertet werden.

Die Standard-API-Auswahl wird von `CreateDevice` und `CreateDeviceAsync` gemeinsam genutzt. Ein rein nativer WebGPU-Build mit leerem Treiber nutzt den asynchronen Anfragepfad. Unter DX11 erkennt `Device.Poll` das Entfernen des Geräts und macht Geräteressourcen ungültig; die Wiederherstellung erfordert dennoch den Neuaufbau von Assets. Ein Abbruch bei WebGPU ist vor und nach dem Abschluss sowie bei Wiederholung sicher; ein fehlgeschlagenes `GetPixels` lässt seine Ausgabe unverändert.

## Controller und Feedback

Siehe [VeroScriptPlatform — Grundlagen — Controller und Feedback](../../../../../../VeroScriptPlatform/Resources/Docs/User/de-DE/index.md#controllers-and-feedback).

## Audio

Wenn Audio enthalten ist, stellt der SDL-Provider `audio/sdl3` (`veroscript.audio`, 0.7.1) bereit. `CreateAudio` initialisiert ausschließlich Audio und teilt sich die bestehende SDL-Laufzeit. `VS::Audio` liefert Wiedergabe-/Aufnahmestreams, Geräte-Snapshots und zusammengefasste Topologieänderungen, begrenzte PCM-Warteschlangen sowie Lautstärke-/Pausensteuerung. Die native Stream-Konvertierung verarbeitet Abtastraten und Kanäle; das öffentliche Audio-Modul decodiert unkomprimierte PCM-/Float-RIFF/WAVE-Daten ohne Gerät.

Streams starten pausiert und sind unabhängig voneinander. Ein Aufnahmeüberlauf löscht ungelesene Daten und behält sein Flag bei; der Audio-Thread führt keine Skript-Callbacks aus. Schließen Sie Streams und verarbeiten Sie Freigaben auf dem Owner-Thread. Ein ausgeliefertes Linux-SDK benötigt einen echten Treiber wie ALSA/PulseAudio. Mikrofonberechtigungen und Browser-Benutzergesten liegen in der Verantwortung des Hosts; die Geräteverfügbarkeit muss auf der tatsächlichen Zielplattform geprüft werden.

<a id="audio-event-pumping"></a>

Rufen Sie `PollEvent()` oder `GetDevices()` regelmäßig auf dem Owner-Thread auf. Der SDL3-Adapter verarbeitet Hauptthread-Callbacks und native Benachrichtigungen, ohne die SDL-Ereignisse des Hosts zu entfernen – auch bei reinen Audio-Anwendungen. Der Verbindungszustand nutzt die Live-Geräteaufzählung; ein von einem alten Stream gehaltenes Format beweist nicht, dass das zugehörige Gerät online ist.

<a id="uikit-device-recovery"></a>

Unter iOS/iPadOS/tvOS meldet das `opengles`-Gerät `bDeviceRecovery == false` (`SupportsDeviceRecovery()` in Skripten). Sein Fenster erlaubt nur einen gehaltenen EAGL-Kontext; bereiten Sie daher keinen Ersatz neben dem alten Gerät mit `RecoverDevice`/`RecoverDeviceAsync` vor. Schließen und lösen Sie die alten Surfaces, Ressourcen und das Gerät, verarbeiten Sie die Owner-Thread-Freigabe vollständig, erstellen Sie dann ein neues Gerät und laden Sie die Assets erneut hoch. Andere Treiber haben eigene Gerätefähigkeiten; die EGL-Ersetzungsregeln von Android begründen keine Wiederherstellungsunterstützung unter UIKit.

## Desktop-Fähigkeiten und Android-Host-Integration (0.6.1)

- **Zwischenablage, Fenster, Theme und Dateien (`PLAT-01..04`, `PLAT-06/07`)**: Implementiert typisierte Zwischenablage (UTF-8-Text, PNG-Bilder, Windows-`CF_HDROP`-Dateipfade), Maximieren/Wiederherstellen/Vollbild für Fenster und `DisplayScale`-Verfolgung bei gemischten DPI, Multi-Fenster-Ereignis-/Dialog-Routing, Erkennung von System-Theme sowie reduzierter Bewegung und hohem Kontrast, `OpenLocalFile`/`RevealLocalFile` und optionales `PrintFile` (einschließlich Cocoa-PDF `NSPrintOperation` unter macOS).
- **Win64-Tray, native Menüleiste, Benachrichtigungen und OLE-Drag-Out (`PLAT-08..11`)**: Bietet Win64-`SDL_tray`-System-Tray-Symbole, native Win32-Fenstermenüleisten, Desktop-Benachrichtigungen und ausgehendes Datei-Drag-Out über Win64-OLE-`DoDragDrop`.
- **Cocoa-Trackpad-Pinch und Android-SDL3-Host (`PLAT-12`, `MOBILE-03`)**: Übersetzt macOS-Cocoa-Trackpad-Pinch-Gesten in `PinchGesture`-Ereignisse. Android-GUI-Apps nutzen den Java-`SDLActivity`-Host von SDL3 direkt aus den eingebetteten/installierten SDL3-Java-Quellen.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
