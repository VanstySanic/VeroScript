# CSharp — Mobiles SDK

Diese Seite richtet sich an Maintainer, die das mobile C#-SDK erstellen und veröffentlichen. Verwenden Sie dasselbe `VeroScriptCSharp.csproj` und dieselbe Paketidentität `VeroScript.CSharp` für Desktop und Mobilgeräte. Die Standardziele sind .NET 8/9; `VeroScriptIncludeMobile=true` fügt beide .NET-10-Ziele für Android und iOS hinzu. Android erfordert API 26 mit `arm64-v8a`/`x86_64`; iOS erfordert 15.0 mit `arm64` für Geräte sowie `arm64`/`x86_64` für den Simulator. Das Paketieren mit mobiler Unterstützung erfordert alle vier verwalteten Ziele, passende Workloads und ein vollständiges verifiziertes natives Stammverzeichnis.

`prepare-native.py` verarbeitet ein Android-AAR und das statische `VeroScriptIOS.xcframework`-SDK aus derselben Quellrevision. Diese Eingaben enthalten Core/C++/Interop. Die C#-Anwendung benötigt weder ein CPython-SDK noch den mobilen Python-Producer. Sie verwendet weder den Java-JNI-Wrapper noch ein natives JIT-Modul. Bereiten Sie ein neues Verzeichnis vor, validieren Sie es und paketieren Sie anschließend.

## Vorbereitung des nativen SDKs

```sh
gradle --project-dir Extensions/Platform/Mobile/VeroScriptAndroid --no-daemon assembleRelease
python3 Resources/Tools/Packaging/package-veroscript-mobile.py ios \
  --cmake /path/to/cmake --out-root dist/mobile/ios
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py prepare \
  --android-aar Extensions/Platform/Mobile/VeroScriptAndroid/build/outputs/aar/VeroScriptAndroid-release.aar \
  --ios-sdk dist/mobile/ios --output dist/csharp-mobile/native
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py verify \
  dist/csharp-mobile/native
dotnet pack Extensions/Language/CSharp/VeroScriptCSharp/VeroScriptCSharp.csproj \
  -c Release -p:VeroScriptIncludeMobile=true \
  -p:VeroScriptMobileNativeRoot=/absolute/path/to/native \
  -o /absolute/path/to/mobile-nuget
```

Verwenden Sie den tatsächlichen Namen der AAR-Ausgabedatei, falls Gradle einen anderen Dateinamen wählt. Android erfordert seine konfigurierte SDK-/NDK-/Gradle-Toolchain; iOS erfordert macOS und das vollständige Xcode. Mobile verwaltete Ziele erfordern die .NET-10-Workloads für Android und iOS. `VeroScriptMobilePython` wählt den Vorbereitungs-Interpreter aus, falls dieser nicht `python3` heißt. Die Vorbereitung lädt keine SDKs herunter und signiert keine Anwendungen.

## Integrationsverträge

Die Vorbereitung prüft die Original-Header, die Standardbibliothek, lokalisierte Kataloge, Weiterverbreitungshinweise und das SHA-256-Inventar. Sie prüft Android-Identität/API sowie die 16-KB-ELF-LOAD-Ausrichtung und behält `libVeroScriptInterop.so` sowie das passende `libc++_shared.so` für beide ABIs bei. Sie auditiert statische iOS-Archivobjekte auf Geräte-/Simulator-Architektur und Mindest-OS-Version. Das iOS-SDK erfordert Foundation und `libc++`. Bereits vorhandene Ausgabeverzeichnisse werden abgelehnt.

NuGet importiert `buildTransitive/VeroScript.CSharp.targets` automatisch. Konsumenten mit Quell-`ProjectReference` müssen diese Targets-Datei importieren und `VeroScriptMobileNativeRoot` angeben. Bewahren Sie native Android-Bibliotheken/Assets sowie unter iOS `__Internal`, `NativeReference`, `ForceLoad` und die generierte `ReferenceNativeSymbol`-Aufbewahrung. Prüfen Sie nach der Referenzauflösung die tatsächliche iOS-Bindungsassembly einschließlich transitiver Referenzen; lehnen Sie Desktop- oder Android-Bindungsassemblies ab. Die Standardbibliothek und Kataloge sind App-Ressourcen; der Bytecode-Cache verwendet ein beschreibbares app-eigenes Verzeichnis.

NuGet bewahrt das relative Layout des vorbereiteten Stammverzeichnisses unter `native/`, einschließlich `android/<abi>`, `ios`, `assets` und `licenses`; duplizieren Sie diese Pfadkomponenten beim Paketieren nicht. Die MSBuild-Targets erkennen eine Anwendung anhand von `OutputType=Exe` oder unter Android anhand von `AndroidApplication=true` nach der SDK-Ableitung. Halten Sie die Auswahl nativer Bibliotheken und MAUI-Assets für Android-Anwendungen aktiv, deren abgeleiteter Ausgabetyp `Library` ist, während gewöhnliche Klassenbibliotheks-Konsumenten ausgeschlossen bleiben.

Die Ressourceninstallation prüft Pfade und Prüfsummen, erfordert die exakte Groß-/Kleinschreibung von `stdlib/core.vs`, gibt Streams frei und repariert veraltete Dateien bei einem erneuten Versuch. Eine Installation kann nach einem Fehlschlag verifizierte Dateien zurücklassen; wiederholen Sie den Vorgang vor der Ausführung. Sitzungen müssen nach Abschluss der asynchronen Ressourceninstallation auf einem einzigen Worker-Thread erstellt, konfiguriert, verwendet und freigegeben werden. Wählen Sie explizit die VM aus. Das Paket enthält keinen nativen JIT.

[Anwendungsintegration](../../User/de-DE/mobile.md)

## Release-Prüfung

Portable C#-Tests prüfen dynamische und statische `IOS`-Importprofile gegen das native Exportmanifest. Sie testen Ressourcenkorruption, Pfad-Traversal, Abbruch, Stream-Freigabe, Reparatur veralteter Dateien sowie die tatsächliche Installation von Standardbibliothek und Katalogen. Python-Fixtures testen die SDK-Vorbereitung, die MSBuild-Asset-Auswahl, inkompatible RIDs/OS-Stufen, unvollständige Zielmatrizen und die Ablehnung aufgelöster iOS-Assemblies. Dabei handelt es sich um Host-Tests.

Vor einem stabilen mobilen Release müssen Sie das MAUI-Beispiel im Release-Modus auf Android-Emulator/-Gerät und iOS-Simulator/-Gerät erstellen und ausführen. Prüfen Sie dabei Android-Systeme mit 16-KB-Seitengröße, Abhängigkeits- und APK-ZIP-Ausrichtung, iOS-Signierung/-Verlinkung, AOT/Trimming, Abbruch, Callbacks, Ressourcenimporte und Kaltstart. Dokumentieren Sie Toolchain-Versionen, Paketprüfung und tatsächliche Ergebnisse. Die mobile Unterstützung bleibt experimentell, bis diese Zielplattform-Gates abgeschlossen sind.

## Veröffentlichungsdokumente

Mobile Pakete enthalten funktionale Dateien, Laufzeitressourcen und rechtliche Hinweise. Sie lassen README, Handbücher und Beispiele weg; beziehen Sie die integrierte Benutzerdokumentation aus der separaten Resources-Distribution. Native Ressourcenpfade und Anforderungen an die Geräteabnahme bleiben unverändert.

## Gemeinsamer Desktop- und Mobile-NuGet-Feed

Der obige Befehl bereitet das mobilfähige Paket `VeroScript.CSharp` vor. Wenn Sie die CSharp-Pakete in einer Desktop- oder Mobile-Sammlung veröffentlichen, erstellen Sie einen kanonischen Feed mit allen sechs registrierten C#-Paket-IDs sowie den zugehörigen `.nupkg`- und `.snupkg`-Dateien. Wählen Sie den Feed über `VEROSCRIPT_CSHARP_PACKAGE_DIRECTORY` aus. Um dieses Paket mit `package-veroscript-mobile-release.py` wiederzuverwenden, übergeben Sie dieselbe mobilfähige `VeroScript.CSharp`-Datei über `--csharp-package`. Verwenden Sie dieselben Bytes über alle Ziele hinweg wieder. Die vollständigen Producer-Eingaben und ein Beispiel werden im [mobilen Veröffentlichungsverfahren](../../../../../../../Resources/Tools/Packaging/README.md#mobile-sdk-tooling) gepflegt.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/mobile.md) · [de-DE](mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
