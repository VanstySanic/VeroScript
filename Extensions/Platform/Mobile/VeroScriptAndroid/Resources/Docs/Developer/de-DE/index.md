# Android — Entwicklerdokumentation

Android verantwortet den Java/JNI- sowie AAR/Prefab-Adapter. Halten Sie UI-Dispatch und Anwendungslebenszyklus im Adapter beziehungsweise Host. JNI verwendet Standard-UTF-8-Byte-Arrays sowie explizites Laden von Katalogen und explizite Sprachauswahl; übersetzte Ausnahmen dürfen kein modifiziertes JNI-UTF-8 verwenden. Der Desktop-JNI-Smoketest nutzt eine echte JVM und einen Test-AssetManager und stellt keine Android-Geräteabnahme dar.

Gemeinsame Verantwortlichkeiten für eingebettete Builds, Lebensdauer, Paketausgaben und Lokalisierung werden unter [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/de-DE/index.md) gepflegt.

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --out-root dist/mobile/android
```

Android-Builds erfordern JDK 17, Gradle 8.11.1, AGP 8.9.2, SDK 35, NDK 28.2.13676358 und CMake 3.31.6. Prüfen Sie beide ABI-Dateien für JNI/Interop/libc++, die Android-/API-Identität sowie die 16-KB-ELF-LOAD-Ausrichtung. Geräte-/Emulator-, R8- und abschließende APK-ZIP-Ausrichtungsprüfungen bleiben erforderlich.

[Benutzerdokumentation](../../User/de-DE/index.md)

## Mobile Ressourcen und Lokalisierung

Das gemeinsame mobile Kataloginventar, die Bereitstellungspfade und der explizite Ladevorgang werden unter [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/de-DE/index.md#mobile-localization) gepflegt.

Eigentümerschaft von Übersetzungspuffern, Fehlerbehandlung und Export-Wartung sind unter [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/de-DE/abi-and-lifetime.md#localization-abi) spezifiziert.

[Zielvalidierung der Android-AAR](device-validation.md)

Die Basis-Android-AAR baut Application-Unterstützung explizit mit (`VEROSCRIPT_BUILD_APPLICATION=ON`), auch in rein eingebetteten Builds. Behalten Sie `assets/veroscript/licenses/MINIZ-LICENSE.txt`, `JSON-LICENSE.txt` und `SHA256-LICENSE.txt` neben LICENSE und den NDK-Hinweisen bei. Der Mobile-Verifier setzt sie voraus; das Aktivieren von Anwendungscontainern aktiviert weder den Paketinstallations-Client noch Desktop-Werkzeuge.

<a id="jni-host-fixture"></a>

Konfigurieren Sie für die optionale Desktop-JNI-Fixture `VEROSCRIPT_TEST_ANDROID_JNI_HOST=ON`, `BUILD_TESTING=ON` und ein echtes JDK über `JAVA_HOME`. Bauen Sie `VeroScriptAndroidHostSmoke` und führen Sie den CTest-Eintrag `VeroScriptAndroidJniHostSmoke` aus. Dieser nutzt den echten JNI-Adapter und einen Test-AssetManager, um UTF-8/NUL, Importe, Ausnahmen, Abbruch und Freigabe unter `-Xcheck:jni` zu prüfen; er liefert kein Android-ABI/API-, APK- oder Geräteergebnis. Die Zielabnahme wird im [Geräte-Leitfaden](device-validation.md) gepflegt.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
