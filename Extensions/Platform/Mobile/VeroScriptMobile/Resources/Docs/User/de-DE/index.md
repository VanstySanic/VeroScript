# Experimentelle mobile Einbettung

Die Android- und iOS-Adapter bleiben experimentell. Verwenden Sie SDK-Artefakte, die zu Ihrem Ziel passen, und validieren Sie Ihre Anwendung in ihrer tatsächlichen Bereitstellungsumgebung. `FSessionOptions` stellt ein absolutes Verzeichnis für die Standardbibliothek sowie einen Schnappschuss der Quellressourcen bereit. Reale oder virtuelle Pfade sind zulässig, sofern jede virtuelle Quelle über `Sources` bereitgestellt wird; verwenden Sie dieselben absoluten Bezeichner für den Einstiegspunkt und relative Importe. Ein optionales Cache-Verzeichnis muss real, schreibbar und absolut sein; ein leerer Wert deaktiviert es. Erstellen Sie den Runner nach dem Aktualisieren von Ressourcen neu.

```cpp
VeroScript::Mobile::FSessionOptions options;
options.StdlibDirectory = "/app/resources/stdlib";
VeroScript::Mobile::FRunner runner(std::move(options));
auto result = runner.Execute("int main(){ print(42); return 0; }", "/app/scripts/main.vs");
```

`FRunner` erlaubt jeweils eine Ausführung gleichzeitig und erzeugt für jeden Aufruf eine frische Session, sodass globale Variablen nicht fortbestehen. `Execute`-Aufrufe sind synchron. Auf Android- und Apple-Plattformen kann die Ausführung einen internen Worker verwenden; Host-Callbacks dürfen nicht vom aufrufenden Thread oder UI-Thread ausgehen. Konstruktion und Ausführung können Ressourcen lesen oder kompilieren: Planen Sie sie außerhalb des UI-Threads ein. Ein anderer Thread kann einen Abbruch anfordern, solange das Objekt lebt. Warten Sie vor der Zerstörung auf den Abschluss laufender Ausführungs- und Abbruchaufrufe. Erstellung, reguläre Aufrufe und Zerstörung von `FSession` gehören zu ihrem Ersteller-Thread, für den der Host mindestens 8 MiB nativen Compiler-Stack bereitstellen muss; ihr Abbruch bleibt eingerastet. Callbacks müssen eigene Berechtigungen und Abbrüche selbst durchsetzen. Ein Abbruch unterbricht weder die Kompilierung noch beendet er gewaltsam einen blockierten nativen Callback.

Bei aktiviertem Caching fließen der Einstiegspunkt und importierte Quellinhalte in die Invalidierung ein. Ein Treffer verwendet Bytecode wieder, kann aber dennoch Ressourcen laden und parsen, um deren aktuelle Identität zu prüfen; gehen Sie nicht von null Kompilierungsstartaufwand aus. Unbrauchbare oder beschädigte Caches fallen auf den regulären Kompilierungspfad zurück.

Standardwerte: VM, 1.000.000 Anweisungen, 100 ms und Aufruftiefe 256. Nur Konsolenausgabe ist erlaubt; Eingabe, Dateien, Umgebungszugriff, Verzeichniswechsel und Tasks sind deaktiviert. Ausgabe und Diagnosen teilen sich 1 MiB; Fehler behalten höchstens 64 KiB. Quellressourcen und jeder Einstiegspunkt haben ein Budget von 16 MiB mit höchstens 4096 Ressourcen und Pfaden von bis zu 4096 Bytes. Dies sind Ein-/Ausgabelimits, kein VM-Heap-Kontingent und keine vollständige Sandbox. Mobile Hosts laden entpackte Kataloge explizit mit `vs_interop_locale_load_catalog_directory` und wählen eine Sprache aus; es gibt keine Ressourcenerkennung über Umgebungsvariablen, Arbeitsverzeichnis oder Verzeichnis der ausführbaren Datei. Ohne Kataloge bleiben Diagnosen auf Englisch. iOS-Geräte und -Simulatoren verbieten dynamische JIT-Bibliotheken und native Code-Emission.

Wählen Sie beim Verlinken des mobilen CMake-SDK das Paket für Ihre Plattform und verwenden Sie dessen passenden Slice sowie die enthaltenen Komponenten. `mobile-native-sdk.json` verzeichnet deren Versionen in `bundledNativeVersions`. Ein C++- oder Interop-SDK kann eine Bytecode-VM-Version erfordern, die sich von der Core-Version unterscheidet. Verwenden Sie die vom Paket verzeichnete VM-Version.

## Explizite mobile Lokalisierung

Mobile SDKs liefern lokalisierte Kataloge mit, laden sie jedoch nicht implizit. Entpacken beziehungsweise kopieren Sie den gesamten Katalogbaum in ein reales, der App gehörendes Verzeichnis und laden Sie ihn vor dem Erstellen von Engines oder Ausführen von Skripten; übergeben Sie keinen APK-Asset- oder virtuellen Quellpfad. Android-AAR-Ressourcen liegen unter `veroscript/localization`; iOS-SDK-Ressourcen liegen unter `assets/localization`. Android stellt `VeroScriptEngine.loadCatalogDirectory(path)` und `setLanguage(tag)` bereit; beide geben einen booleschen Erfolgswert zurück. iOS/C++ nutzen `vs_interop_locale_load_catalog_directory` und `vs_interop_locale_set_language`. Geben Sie Fehlerpuffer mit `vs_interop_buffer_destroy` frei. Prüfen Sie jeden Rückgabewert. Die Auswahl gilt prozessweit, nicht pro Engine, und ein Fehler behält die vorherige Auswahl bei. Ohne Kataloge bleiben unbekannte Meldungen auf Englisch. Kompilierungsdiagnosen und Validierungsfehler der Adapter nutzen dieselbe Auswahl; die Programmausgabe bleibt unverändert. Speicherzuweisungsfehler können ihren englischen Fallback beibehalten. Betriebssystem-Fehlerdetails können der Sprache der Systembibliothek folgen, selbst wenn der Adapterkontext übersetzt ist.

## Verwaltete Byte-Speicherlimits

Der Standard beträgt 16 MiB pro Puffer und 32 MiB für einbehaltene Bytes. Die mobilen Core-Optionen stellen `MaxBufferBytes` und `MaxRetainedBytes` bereit; Null bedeutet unbegrenzt. Diese Kontingente decken eigene Kapazität und externen Byte-Speicher einschließlich Wachstumsspitzen ab, nicht den gesamten VM-Heap. Native Adressen sind durch die standardmäßige Konsolen-only-Richtlinie deaktiviert.

## Gesteuerte native Ausführung und statisches AOT

<a id="mobile-jit-selection"></a>

VM bleibt der mobile Standard. Android kann explizit eine optionale `vs-asmjit`-AAR mit einer JIT-Datei oder einem JIT-Verzeichnis auswählen. Behalten Sie genau eine passende `libc++_shared.so` bei; eine App, die einen Dateisystem-JIT-Pfad verwendet, muss native Bibliotheken extrahieren (App `jniLibs.useLegacyPackaging = true`). iOS-Geräte und -Simulatoren verbieten dynamisches JIT.

<a id="mobile-core-aot"></a>

`CompileSourceToCoreAot` / `GenerateCoreAotSourceBundle` in `VeroScriptCppCoreAot.h` erzeugen Ziel-C++, exakte `.vsapp`- / `.vsbc`-Bytes und Abdeckungs-JSON. Kompilieren Sie die Ausgabe mit dem Ziel-SDK, wählen Sie `Mixed` und führen Sie genau dieses Paket aus. Nicht unterstützte Funktionen sowie Modul- und Feldinitialisierung nutzen die VM; der strikte native Modus lehnt nicht abgedeckte Arbeit ab. Dieses Profil bewahrt Core-Semantik und unterscheidet sich vom eigenständigen Quellexport.

Plattform-API: [Android](../../../../../VeroScriptAndroid/Resources/Docs/User/de-DE/index.md#android-native-selection) · [iOS](../../../../../VeroScriptIOS/Resources/Docs/User/de-DE/index.md#ios-native-selection).

Siehe [Optionales JIT-Backend — Gesteuerte native Ausführung und statisches AOT](../../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/de-DE/index.md#controlled-native-execution).

Das vollständige Mobile-SDK-Paket stellt `aot/include` zum Kompilieren generierten C++-Codes bereit: öffentliche Core-Dienstheader und die passende Ziel-Build-Identität. Fügen Sie es neben den Interop-Headern hinzu. Dies ist ein Header-Bündel; behalten Sie genau eine verlinkte Interop-Laufzeit bei. Eine reine AAR-Installation benötigt dieses passende Bündel separat.

Die VM-Auswahl ist unabhängig von `ExecutionBackend` und JIT. Ein leeres `FSessionOptions.VmBackendPath` behält die explizit zusammengesetzte statische VM bei; ein nicht leerer Wert muss eine absolute native Bibliotheksdatei oder ein absolutes Verzeichnis benennen, und ein Fehler fällt niemals zurück. Der vollständige Android-Konstruktor akzeptiert `vmBackendPath`; iOS stellt `VSMConfiguration.vmBackendPath` bereit und behält standardmäßig die statische Assembly bei.

## Mehrsprachige mobile Einbettung

Zusätzlich zu nativen C++-, Android- und iOS-Hosts steht mobile Einbettung für weitere Host-Sprachen zur Verfügung:

- **C# / MAUI**: [C# / MAUI unter Android und iOS](../../../../../../../Language/CSharp/Resources/Docs/User/de-DE/mobile.md) (`VeroScript.CSharp` unter `net10.0-android` und `net10.0-ios`).
- **Python**: [Python unter Android und iOS](../../../../../../../Language/Python/Resources/Docs/User/de-DE/mobile.md) (CPython-3.13/3.14/3.15-Mobile-Embedding-SDK).
- **JavaScript / TypeScript, Lua, Rust und Visual Basic**: [Sprachadapter](../../../../../../../../Resources/Docs/User/de-DE/toolchain/source-adapters.md) ([JavaScript](../../../../../../../../Resources/Docs/User/de-DE/toolchain/source-adapters.md#javascript) / [TypeScript](../../../../../../../../Resources/Docs/User/de-DE/toolchain/source-adapters.md#typescript) über `veroscript-react-native`, [Lua](../../../../../../../../Resources/Docs/User/de-DE/toolchain/source-adapters.md#lua) statisches CMake, [Rust](../../../../../../../../Resources/Docs/User/de-DE/toolchain/source-adapters.md#rust) `veroscript-sys` und [Visual Basic](../../../../../../../../Resources/Docs/User/de-DE/toolchain/source-adapters.md#visual-basic) `net10.0-android` / `net10.0-ios`).
- **Java**: Das Desktop-Java-SDK ist keine mobile Distribution. Verwenden Sie für Android [VeroScriptAndroid](../../../../../VeroScriptAndroid/Resources/Docs/User/de-DE/index.md); iOS besitzt keine JVM-Laufzeit.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
