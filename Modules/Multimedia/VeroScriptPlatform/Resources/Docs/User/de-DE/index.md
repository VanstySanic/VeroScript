# VeroScriptPlatform — Grundlagen

Platform stellt Verträge für Fenster, logische/Pixel-Metriken, Tastatur, Maus, Touch, UTF-8-Text/IME und Zwischenablage bereit. Native Schnittstellen haben keine Abhängigkeit zu Core oder SDL; optionale Skript-Adapter stellen `VS::Platform` bereit.

Skriptabfragen für Fähigkeiten, Fenstermetriken und Eingabe-Snapshots sind `const`-Methoden und funktionieren mit schreibgeschützten Wert-Captures. Das Konsumieren von Ereignissen, Eingabe-Resets und Fensteränderungen erfordern einen beschreibbaren Empfänger; verwenden Sie für solche Callbacks `mutable` oder eine beschreibbare Referenz-Capture.

Erstellen Sie Dienste auf dem Hauptthread der Anwendung. Pumpen Sie die gemeinsame native Warteschlange einmalig oder nutzen Sie den externen Modus und reichen Sie normalisierte Ereignisse ein. Schließen Sie Grafik-Surfaces vor Fenstern. Verarbeiten Sie ausstehende Freigaben fremder Threads vor dem Herunterfahren vollständig auf dem Owner-Thread.

## Installiertes natives SDK verwenden

```cmake
find_package(VeroScriptPlatform 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Platform)
```

Fensterkoordinaten folgen der nativen Plattform. `ScaleX/ScaleY` rechnen Fensterkoordinaten in Zeichenpixel um; `DisplayScale` ist der bevorzugte UI-Skalierungsfaktor in Pixeln. Beide Werte können voneinander abweichen. Dichteunabhängige Eingaben verwenden `guiX = windowX * ScaleX / DisplayScale`; das Zeichnen verwendet `pixelX = guiX * DisplayScale`. Skripte fragen `window.GetDisplayScale()` ab. Aktualisieren Sie Metriken, wenn sich die Pixelgröße oder der Display-Skalierungsfaktor ändert.

## Mehrere Eingabegeräte

<a id="input-device-snapshots"></a>

`service.GetInputDevices()` liefert einen Snapshot mit `int64 Count` und `Get(index)`. Jedes Gerät stellt `Kind`, `DeviceId`, `Name`, `Aggregate` und `Connected` bereit. `service.GetInputState(kind,id)` liefert einen unveränderlichen Snapshot: `Device`, `KeyCount`, `PointerCount`, `Modifiers`, `GetKey(index)`, `GetPointer(index)`, `IsKeyDown(Key)` und `IsScanCodeDown(int)`. Tastenfelder sind `Key/ScanCode/WindowId`; Zeigerfelder sind `PointerId/WindowId/X/Y/Pressure/Buttons`. Indizes werden geprüft. Fragen Sie Fähigkeiten über `SupportsInputDevices/SupportsInputState/SupportsDeviceEvents()` ab.

Verwenden Sie `(InputDeviceKind,DeviceId)` als Identität; Zeiger-IDs gelten pro Gerät. `Kind` ist `Unknown/Keyboard/Mouse/Touch/Joystick/Gamepad`. IDs mit dem Wert null stehen explizit für aggregierte Eingaben; die physische Aufzählung garantiert keine nativen Ereignisidentitäten pro Maus. Der Zustand stammt aus Ereignissen, die von diesem Dienst konsumiert wurden; pumpen Sie vor Abfragen. Die Modifikator-Bits eines Snapshots beschreiben seine eigenen gehaltenen Modifikatortasten ohne den System-Sperrzustand. Geräteänderungen verwenden `InputDeviceAdded/Removed`; Ereignisse stellen `DeviceKind`, `DeviceName`, `AggregateDevice` und `Synthetic` bereit.

Trennungen, Fokus-/Lebenszyklusänderungen und das Zerstören von Fenstern setzen betroffene Tasten/Kontakte zurück und senden synthetische Freigabe-/Abbruchereignisse vor dem auslösenden Ereignis. `ClearInputState(windowId)` setzt ein einzelnes Fenster zurück oder bei null alle Fenster, verwirft eingereihte normalisierte Eingaben für diesen Bereich und sendet `InputStateReset`. Ein vom Host eingereichter Reset bewahrt die nachfolgende Ereignisreihenfolge. Ein synthetischer globaler Reset signalisiert zudem einen Benachrichtigungsverlust: Setzen Sie lokale Captures/gedrückte Zustände zurück und führen Sie eine erneute Aufzählung durch. Externe Dienste besitzen einen unabhängigen, vom Host gespeisten Zustand. Das gewählte Backend definiert die native Erkennung und die unterstützten Gerätekategorien; konsultieren Sie dessen Handbuch für Einschränkungen bei physischen Ereignissen. Bauen Sie native Hosts und Provider gemeinsam neu.

Wenn ein Gerät mit einer ID ungleich null getrennt wird, werden gehaltene aggregierte Eingaben derselben Art konservativ ebenfalls freigegeben, da deren physischer Ursprung nicht identifiziert werden kann. Andere aggregierte Tastendrücke erfordern nachfolgende Eingaben, um erneut beobachtet zu werden. Wenn sich das Freigabe-Routing oder das Tastaturlayout ändert, löscht eine synthetische Freigabe/ein Abbruch auch den ursprünglichen Besitzer des Tastendrucks.

`COMPONENTS Platform` → `VeroScript::Platform`; `COMPONENTS PlatformBindings` → `VeroScript::PlatformBindings` + `VeroScript::Core`.

## Host-Fenster, Cursor und Capture

`Window.SetCursor(Cursor,bool visible)`, `SetMouseCapture(bool)`, `HasMouseCapture()` und `IsBorrowed()` stehen über den gemeinsamen Adapter zur Verfügung. `Service.SupportsSystemCursor`/`SupportsMouseCapture`/`SupportsBorrowedWindows` geben die API-Unterstützung an; ein nativer Treiber kann eine Operation dennoch ablehnen. SDL-Capture erfordert, dass das betreffende Fenster sowohl den Maus- als auch den Tastaturfokus besitzt. Fokusverlust, Verbergen, Minimieren, Wechsel in den Hintergrund, Beenden und Eingabe-Resets geben Capture frei. Die Cursor-Konfiguration gilt, solange das Fenster den Mausfokus besitzt; beim Verlassen wird der standardmäßige sichtbare Cursor wiederhergestellt. Hosts müssen den globalen SDL-Cursor-/Capture-Besitz koordinieren. In C++ akzeptiert `IService.AttachWindow` `FBorrowedWindowOptions` mit `HandleKind="sdl3.window"`, der vertrauenswürdigen `SDL_Window`-Adresse und einem nicht-leeren gemeinsamen `Owner`. Adressen werden Skripten nicht offengelegt. `Close` meldet den Wrapper ab, ohne das native Fenster zu zerstören; eine native Zerstörung macht den Wrapper ungültig und löscht beobachtete Eingaben. Schließen Sie Grafik-Surfaces, bevor der Host sein Fenster zerstört. `Owner` bleibt erhalten, bis die Freigabe des Wrappers abgeschlossen ist; er kann jedoch nicht verhindern, dass ein Host das native Fenster vorzeitig explizit zerstört.

Siehe [VeroScriptSdl3 — Grundlagen — Host-Fenster, Cursor und Capture](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/de-DE/index.md#host-window-retirement).

## Auswahl der Grafik-API und asynchrone Arbeit

Erstellen Sie kompatible Fenster mit `FWindowOptions.GraphicsApi` oder `Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi)`. Der Hinweis muss zur gewählten API passen; ausgeliehene Fenster müssen bereits kompatibel sein.

Siehe [VeroScriptGraphics — Ressourcen und 2D-Zeichnen — Auswahl der Grafik-API und asynchrone Arbeit](../../../../../VeroScriptGraphics/Resources/Docs/User/de-DE/index.md#resource-retirement).

## Controller und Feedback

<a id="controllers-and-feedback"></a>

`InputDeviceKind::Gamepad` stellt die standardisierten `GamepadAxis`- und `GamepadButton`-Slots bereit; `Joystick` stellt rohe nullbasierte Achsen, Tasten und Hats bereit. Ein physisches Gerät besitzt genau einen Stream, der durch sein Mapping bestimmt wird. Geräte-IDs sind Verbindungsidentitäten ungleich null, niemals aggregierte oder dauerhafte Hardware-IDs. Controller sind global (`WindowId=0`); verwenden Sie `(Kind,DeviceId)` und pumpen Sie vor dem Lesen von Snapshots. Mapping-Änderungen geben das alte Layout frei und kündigen den Ersatz an; führen Sie nach Topologiebenachrichtigungen daher eine erneute Aufzählung durch.

Geräte und Verbindungsereignisse stellen `AxisCount`, `ButtonCount`, `HatCount` und `SupportsRumble` (in C++ `bRumble`) bereit. Standard-Gamepads verfügen über 6 Achsen-Slots und 26 Tasten-Slots, einschließlich Steuerelementen, die bei einem bestimmten Modell nicht vorhanden sind; fehlende Steuerelemente bleiben neutral. Native Snapshots enthalten dichte `Axes`-, `ControllerButtons`- und `Hats`-Arrays; Skripte verwenden `GetAxis(int64)` / `GetGamepadAxis(GamepadAxis)`, `IsButtonDown(int64)` / `IsGamepadButtonDown(GamepadButton)`, `GetHat(int64)->Hat` sowie die drei Zählwerte. Indizes werden geprüft. Die Ereignisse `ControllerAxis`, `ControllerButtonDown/Up` und `ControllerHat` tragen `Control` und `Value`. Achsen werden auf `[-1,1]` normalisiert, gemappte Trigger auf `[0,1]`; es wird keine Totzone erzwungen. Hat-Werte verwenden die öffentliche Aufzählung `Hat`. Der Tastenzustand ergibt sich aus dem Down-/Up-Ereignistyp.

`SupportsControllers()` und `SupportsRumble()` melden die Dienstunterstützung. Prüfen Sie `SupportsRumble` jedes Geräts, bevor Sie `Rumble(kind,id,lowFrequency,highFrequency,int64 milliseconds)` aufrufen. Amplituden müssen endliche Werte in `0..1` sein und die Dauer in `0..65535 ms`. Ein neuer Aufruf ersetzt das Feedback dieses Geräts; Dauer null oder zwei Null-Amplituden stoppen es. Nicht unterstützte oder getrennte Geräte sowie Aufrufe vom falschen Thread schlagen explizit fehl. Die backendunabhängige Standardmethode meldet fehlende Unterstützung.

Ein vollständiger Reset (`ClearInputState(0)`), Wechsel in den Hintergrund/Beenden, Trennung, Benachrichtigungsüberlauf und die Dienstfreigabe neutralisieren die betroffenen Steuerelemente und stoppen von diesem Dienst gestartetes Feedback. Fokusverlust, Verbergen oder Minimieren verwalteter Fenster neutralisiert globale Controller ebenfalls konservativ; ein fensterspezifischer expliziter Reset setzt globale Controller nicht zurück. Fehlende Tastenfreigaben sowie Achsen- oder Hat-Neutralisierungen werden vor dem auslösenden Ereignis synthetisiert. Natives SDL kann Freigaben bei Trennung bereits selbst liefern; diese müssen nicht synthetisch sein. Snapshots bleiben unveränderlich. Externe Streams akzeptieren normalisierte Controller-Metadaten und -Eingaben, ohne native Geräte zu öffnen; dieser SDL-Provider im externen Modus sendet kein natives Feedback. Host-Provider können denselben Rumble-Vertrag implementieren.

Prüfen Sie `SupportsControllers()` sowie die Feedback-Fähigkeiten jedes Geräts. Die physische Verfügbarkeit hängt von Betriebssystem, Gerät und Treiber ab. Die Richtlinie für Hintergrund-Eingaben liegt beim Host. Gyroskope, Controller-Touchpads, Trackballs und erweiterte Force-Feedback-Effekte liegen außerhalb dieser Schnittstelle. Native Ressourcen und Feedback werden auf dem Owner-Thread freigegeben; verarbeiten Sie ausstehende Freigaben vollständig vor dem Entladen.

<a id="window-and-events"></a>

Native Hosts binden `VeroScriptPlatformApi.h` ein: `IService` verwaltet Fenster- und Ereignisoperationen, `IWindow` stellt den Fensterzustand bereit, und `FInputDevice` / `FInputState` repräsentieren Eingabe-Snapshots. IDs sind opake Identitäten, keine nativen Adressen. Eine Schließanforderung ist ein Ereignis; der Host entscheidet, wann geschlossen wird. `PollEvent` trennt den Operationserfolg von der Ereignisverfügbarkeit und setzt ein leeres Ergebnis auf `None` zurück. `WaitEvent` akzeptiert `0..50` Millisekunden; Hosts mit externer Ereignispumpe übernehmen das Warten und liefern Ereignisse über `SubmitEvent`. Text-/IME-Strings sind eigenes UTF-8, während IME-Auswahloffsets Unicode-Zeichen zählen. `ScanCode` ist eine USB-HID-Usage der Keyboard-Page oder null, falls nicht zugeordnet. Maustastencodes sind `1=links`, `2=Mitte`, `3=rechts`, `4=Zurück`, `5=Vorwärts`; die Tastenmaske verwendet Bit `N-1`. Texteingabebereiche nutzen native Fensterkoordinaten; ihr Cursor-Offset verläuft horizontal ab `X`.

## Desktop-Plattformdienste (0.6.1)

- **Typisierte Zwischenablage (`PLAT-01`)**: `EClipboardFormat` (`Text`, `PngImage`, `FilePaths`) unterstützt UTF-8-Text, PNG-Bilder und Dateipfadlisten (`CF_HDROP` unter Windows) sowie Abfragen zur Formatverfügbarkeit.
- **Fensterzustand, gemischte DPI und Multi-Fenster (`PLAT-02`, `PLAT-03`)**: `EWindowState` (`Normal`, `Minimized`, `Maximized`, `Fullscreen`), Übergänge für Maximieren/Wiederherstellen/Vollbild, `DisplayScale`-Verfolgung bei gemischten DPI sowie Multi-Fenster-Ereignis- und Dialog-Routing.
- **System-Theme und Barrierefreiheitspräferenzen (`PLAT-04`, `PLAT-05`)**: `ESystemTheme` (`Unknown`, `Light`, `Dark`) und `FAccessibilityPreferences` (`bHighContrast`, `bReducedMotion`) mit Live-Änderungsmeldungen; Desktop-Barrierefreiheits-Snapshots binden an Win64 UI Automation (`FWin32UiaBridge`) an.
- **Lokale Dateien, Drucken, Tray, native Menüs, Benachrichtigungen, Drag-Out und Gesten (`PLAT-06..12`)**: `OpenLocalFile` / `RevealLocalFile`, optionales `PrintFile` (`FPrintOptions`, `FPrintResult`, `EPrintStatus`), System-Tray (`FTrayOptions`, `FTrayMenuItem`, `FTrayActivation`), native Fenstermenüleiste (`FMenuItem`, `FMenuActivation`), Desktop-Benachrichtigungen (`FNotificationOptions`, `FNotificationActivation`), ausgehendes natives Datei-Drag-Out (`EFileDragEffect`, `FFileDragOutResult`) und Trackpad-Pinch-Gesten (`PinchGesture`). Die Verfügbarkeit hängt von den Fähigkeiten des jeweiligen Betriebssystems und Providers ab.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
