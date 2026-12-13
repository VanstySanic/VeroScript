# VeroScriptSdl3

<a id="provider-boundary"></a>

Öffentliche Verträge für Platform, Graphics und Audio bleiben unabhängig von SDL und Core. Die konkrete SDL-Implementierung, Laufzeit, Treiberoptionen und Lizenzhinweise gehören zu VeroScriptSdl3. Validieren Sie bei Änderungen an Providern übereinstimmende Verträge, installierte bzw. verschobene SDKs, Modul-Leases und die Freigabe auf dem Owner-Thread. Quellcode-Prüfungen ersetzen keine echte Geräte- und Plattformverifikation.

## Build und Hosting

```sh
cmake -S . -B build/visual -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF -DVEROSCRIPT_BUILD_VISUAL=ON
cmake --build build/visual --config Release
cmake --install build/visual --config Release --component VeroScriptVisual --prefix out/visual-sdk
```

## Wartung und Verifikation

`VEROSCRIPT_SDL3_GRAPHICS` wählt die Registrierung des Grafikdienstes aus. Seine Treiber werden unabhängig über `VEROSCRIPT_SDL3_GPU`, `VEROSCRIPT_SDL3_D3D11`, `VEROSCRIPT_SDL3_OPENGL` und `VEROSCRIPT_SDL3_WEBGPU` gesteuert; WebGPU ist standardmäßig auf OFF gesetzt. Die Auswahl für Controller und Audio erfolgt über `VEROSCRIPT_SDL3_CONTROLLERS` und `VEROSCRIPT_SDL3_AUDIO`. Natives WebGPU verwendet das gepinnte wgpu-native v29.0.1.1 über `VEROSCRIPT_WEBGPU_ROOT`; Browser-WebGPU verwendet den gepinnten Emdawn-Port. Halten Sie tatsächliche Validierungsergebnisse getrennt von der Build-Unterstützung.

<a id="sdl-audio-build"></a>

Der Root-Audio-Build verwendet `VEROSCRIPT_BUILD_AUDIO=ON`; die SDL-Implementierung nutzt zusätzlich `VEROSCRIPT_BUILD_SDL3=ON` und `VEROSCRIPT_SDL3_AUDIO=ON`. Der eigenständige Foundation-Einstiegspunkt unterstützt ebenfalls Audio. Qualifizieren Sie echte Linux-Treiber getrennt von Dummy-Geräte-Fixtures.

SDL3 besitzt die nativen Handles und öffnet jeden Controller einmalig. `VEROSCRIPT_SDL3_CONTROLLERS=ON` (Standard) aktiviert Joystick-/Gamepad-Eingaben; OFF entfernt die native Controller-Unterstützung, während externer normalisierter Zustand verfügbar bleibt. Audio ist separat über `VEROSCRIPT_SDL3_AUDIO` auswählbar; Kamera, SDL_Renderer und das separate Haptik-Subsystem bleiben deaktiviert. Das Backend behält die Hintergrund-Eingabehinweise des Hosts bei; tatsächliche Verfügbarkeit und Vibration hängen von Betriebssystem, Gerät und Treiber ab. Gyroskope, Controller-Touchpads, Trackballs und erweiterte Force-Feedback-Effekte liegen außerhalb dieser Schnittstelle. Native Handles und aktives Feedback werden auf dem Owner-Thread freigegeben, auch nach einer abschließenden Freigabe auf einem fremden Thread. Verarbeiten Sie ausstehende Freigaben vollständig vor dem Entladen. Bauen Sie Hosts, Provider, Bindings und SDK-Konsumenten gemeinsam neu.

`VeroScriptSdl3ControllerTests` prüft virtuelle SDL-Gamepads und rohe Joysticks, die Aufzählung bereits angeschlossener Geräte, Hotplug, Mapping-Übergänge, unabhängigen Zustand, Normalisierung, Rumble-Callbacks, ungültige Parameter, Bereinigung und die Freigabe auf dem Owner-Thread. Speicher-Backend- und SDL-Skripttests prüfen dasselbe öffentliche Binding, ohne dass ein physischer Controller erforderlich ist. Diese Tests zertifizieren nicht jeden physischen Controller oder jeden Mobil-, Apple- oder Browser-Gerätetreiber.

`VeroScriptSdl3OpenGl.cpp` nutzt den Host-Fenster-Pfad für `SDL_PLATFORM_ANDROID`, `SDL_PLATFORM_IOS` und `SDL_PLATFORM_TVOS`; er erfordert OpenGL ES und genau ein kompatibles Platform-Fenster ohne verborgenes Hilfsfenster. Android zählt gehaltene EGL-Kontexte getrennt von Surface-Präsentationsansprüchen, sodass ein Ersetzen oder Abbrechen das alte Gerät bis zum Commit bewahrt. UIKit behält die Regel für exklusive Kontexte bei. Initialisieren Sie Android über die native SDLActivity/`SDL_main`-Event-Thread-Integration des Hosts; die Bereitschaft der Java-UI entspricht nicht der nativen SDL-Owner-Thread-Initialisierung. Andere Plattformen erfordern weiterhin die Initialisierung auf dem Hauptthread der Anwendung. Belassen Sie Fenster-, Geräte-, Pumping- und Freigabe-Operationen auf dem jeweils erforderlichen Owner-Thread. Qualifizieren Sie SDK- und Geräteverhalten getrennt.

[README](../../../../README.md) · [Benutzerhandbuch](../../User/de-DE/index.md)

Synthetische Ereignistests umgehen die vorgelagerte Deduplizierung von SDL.

`VEROSCRIPT_SDL3_GRAPHICS` wird aus den aktivierten Grafiktreibern abgeleitet; konfigurieren Sie diese Treiberoptionen, statt den abgeleiteten Wert zu überschreiben.

SDL_GPU-Renderer verwenden freigegebene Vertex-/Index-Pufferpaare innerhalb von 128 Paaren / 8 MiB wieder, zusätzlich begrenzt durch MaxGeometryBytes. Upload-Speicher wird wiederverwendet; sowohl Transfer-Mappings als auch Ziel-Uploads rotieren Speicher, der noch von eingereihter GPU-Arbeit referenziert wird. Das Schließen des Renderers gibt ungenutzten Speicher frei, während ausstehende Geometrie ihre bestehenden Besitz- und Owner-Thread-Freigaberegeln behält.

<a id="uikit-recovery-capability"></a>

Halten Sie `Graphics/VeroScriptSdl3GraphicsBackend.cpp::GetCapabilities` mit dem Besitz gehaltener Kontexte synchron: Unter SDL_PLATFORM_IOS/SDL_PLATFORM_TVOS löscht ausschließlich der `opengles`-Treiber `bDeviceRecovery`. Leiten Sie die Wiederherstellungsfähigkeit nicht aus der Provider-ID oder den übrigen sieben aktivierten Fähigkeiten ab. UIKit kann keinen Ersatz parallel zu seinem alten EAGL-Besitzer erstellen; die unabhängig gehaltenen Kontexte unter Android folgen einem anderen Vertrag. Laufzeit-Fähigkeitsmeldungen und die öffentliche Dokumentation zur Gerätewiederherstellung müssen stets gemeinsam geändert werden.

<a id="native-provider-maintenance"></a>

Der Provider-Quellcode verwaltet SDL-spezifische Dienstbeschreibungen und die benannte statische Abfrage `veroscript_sdl3_query`; Native-Extension-Builds stellen `veroscript_extension_query` bereit. Registrieren Sie nur die im Build enthaltenen Dienste und Grafiktreiber und prüfen Sie jeden öffentlichen Vertrag sowie die tatsächlichen Fähigkeiten unabhängig. Belassen Sie Shader-Eingaben, Treiberabhängigkeiten und Provider-Leases bei SDL3 statt in den backendunabhängigen Verträgen. Validieren Sie statische/dynamische Erkennung, Eingabe-Routing, Grafik, Audio und Owner-Thread-Freigabe gegen passende Konsumenten; synthetische oder Dummy-Treiber-Prüfungen zertifizieren keine physischen Geräte.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
