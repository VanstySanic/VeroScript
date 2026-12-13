# Android — Experimentelle mobile Einbettung

Die experimentelle AAR unterstützt `arm64-v8a` und `x86_64`, API 26+, mit VM und NDK `c++_shared`. Fügen Sie die bereitgestellte AAR der App hinzu und behalten Sie kompatible native Abhängigkeiten bei. Sie enthält `assets/veroscript/stdlib`, C-ABI-Prefab-Header sowie Lizenz-Assets; legen Sie Anwendungsskripte unter `src/main/assets/scripts` ab. `scripts/helper.vs` wird auf `/veroscript/scripts/helper.vs` abgebildet. Erstellen, ausführen und schließen Sie die Engine auf einem Worker-Thread; behalten Sie die Engine-Referenz für `requestCancel()`. `executeAsset` liest den Einstiegspunkt, alternativ verwenden Sie `execute(source, absoluteLabel)`. Jede Ausführung startet mit frischem Zustand; nebenläufige Ausführung schlägt fehl. `close()` wartet und kann wiederholt aufgerufen werden; rufen Sie es nicht synchron aus einem eigenen Callback der Engine auf. UTF-8-Byte-Arrays bewahren NUL- und Ergänzungszeichen; prüfen Sie `outputTruncated`.

<a id="script-asset-labels"></a>

Die SDK-Standardbibliothek besitzt virtuelle Bezeichner unter `/veroscript/stdlib/`. Wählen Sie ein eigenes Stammverzeichnis für Anwendungs-Assets, etwa `scripts`. Ein Asset unter `assets/veroscript/scripts/helper.vs` wird auf `/veroscript/scripts/helper.vs` abgebildet. Wenn unterschiedliche Asset-Pfade auf denselben Bezeichner abgebildet werden oder ein Anwendungs-Asset versucht, einen reservierten Bezeichner zu verwenden, wirft der Engine-Konstruktor eine `IOException` mit dem kollidierenden Bezeichner und den Asset-Pfadinformationen. Überschneidet sich das Anwendungs-Stammverzeichnis mit dem SDK-Asset-Baum, werden die SDK-Assets nur einmal eingelesen.

Importieren Sie den SDK-Typ [VeroScriptEngine](https://github.com/VanstySanic/VeroScript/blob/main/Extensions/Platform/Mobile/VeroScriptAndroid/src/main/java/com/vanstysanic/veroscript/android/VeroScriptEngine.java). Das folgende Methodenfragment läuft auf einem Worker-Thread und setzt voraus, dass ein Android-`context` verfügbar ist.

```java
try (VeroScriptEngine engine = new VeroScriptEngine(context.getAssets(), "scripts"))
{
	VeroScriptEngine.Result result = engine.executeAsset("scripts/main.vs");
	// Inspect result.success, output, diagnostics and outputTruncated.
}
```

[Experimentelle mobile Einbettung](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md)

## Explizite mobile Lokalisierung

[Explizite mobile Lokalisierung](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md)

## Verwaltete Byte-Speicherlimits

Android stellt diese Budgets als abschließende Parameter `maxBufferBytes` / `maxRetainedBytes` seines vollständigen `VeroScriptEngine`-Konstruktors bereit. Java `long` trägt das `uint64`-Bitmuster; verwenden Sie positive Byte-Werte für reguläre Budgets. Die Standardwerte sind 16 MiB / 32 MiB; Null bedeutet unbegrenzt.

## Gesteuerte native Ausführung und statisches AOT

Siehe [Experimentelle mobile Einbettung — Gesteuerte native Ausführung und statisches AOT](../../../../../VeroScriptMobile/Resources/Docs/User/de-DE/index.md#mobile-jit-selection).

<a id="android-native-selection"></a>

Android akzeptiert `ExecutionBackend`, `jitBackendPath`, einen von der Anwendung erzeugten `AotPrograms`-Katalog und `aotProgramId`; verwenden Sie `executePackage` für generierte Anwendungen. Der native Bootstrap nutzt `VeroScriptAndroid.h`. Kataloge behalten ihre Programme; generierter Einstiegscode muss statisch gelinkt bleiben, und IDs enthalten niemals Funktionsadressen.

## Optionale P2P-, DataChannel- und Mobile-GUI-SDKs

- **P2P & DataChannel (`MOBILE-01`)**: Das optionale Android-P2P/DataChannel-Mobile-SDK liefert 2-ABI-Slices (`arm64-v8a` / `x86_64`) mit 16-KiB-Ausrichtung, die mit dem Basis-Android-SDK und der Bytecode-VM kompatibel sind.
- **Mobile GUI / RmlUi / SDL3 App (`MOBILE-03`)**: Android-GUI-Anwendungen kombinieren die mobilen RmlUi/SDL3-Native-Slices mit den Java-Host-Quellen `SDLActivity` (`org.libsdl.app`) in einer 16-KiB-seitenausgerichteten APK. Cross-Build-Validierung, Emulator-Ausführung und Ausführung auf physischen Geräten werden getrennt nachverfolgt (`MOBILE-02`).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
