# Mobile — Entwicklerdokumentation

Halten Sie UI-Dispatch und Anwendungslebenszyklus im Plattformadapter beziehungsweise Host; Core bleibt plattformneutral. Rein eingebettete Builds schließen Desktop-CLI/Tooling sowie Sprachexporter aus. Statisches Interop gehört zum Quell-Abhängigkeitsgraphen oder zum zusammengeführten iOS-Archiv; das Desktop-Interop-Paket bleibt gemeinsam genutzt. Die Plattformidentität muss zwischen Android/Linux, iOS/macOS sowie Gerät/Simulator unterscheiden. Eine Plattformzulassung ist kein Nachweis für ein gebautes/ausgewähltes Backend oder eine Geräteabnahme. Testen Sie Ressourcenimporte, Cache-Invalidierung/-Beschädigung, Ein-/Ausgabegrenzen, Abbruch und Zerstörung.

```text
cmake -S . -B build/embedded -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF -DBUILD_TESTING=ON
cmake --build build/embedded --config Release --target VeroScriptMobileTests
```

`package-veroscript-mobile.py` erzeugt separate experimentelle Ausgaben und lehnt ein vorhandenes Zielverzeichnis ab; es veröffentlicht nicht in die Desktop-Release-Sammlung.

Toolchain-Versionen und plattformspezifische Abnahmekriterien werden unter [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/de-DE/index.md) und [iOS](../../../../../VeroScriptIOS/Resources/Docs/Developer/de-DE/index.md) gepflegt.

[Benutzerdokumentation](../../User/de-DE/index.md)


## Mobile Ressourcen und Lokalisierung

<a id="mobile-localization"></a>

Das Lokalisierungsprofil `mobile` stellt Core, C++ Session, Interop und `Extensions/Platform/Mobile/VeroScriptMobile/Resources/Localization` zusammen; Desktop-Tooling-/UI-Kataloge werden ausgeschlossen. Android Gradle übernimmt identische Kataloge in die AAR-Assets, und der Paketierer prüft exakte Bytes und Inventar. iOS kopiert sie nach `assets/localization`. Anwendungen entpacken und laden sie explizit, bevor sie eine Sprache auswählen; die Bereitstellung darf auf Mobilgeräten keine Umgebungs- oder Ressourcenerkennung einführen. Mobile Pakete enthalten funktionale Dateien, Laufzeitressourcen und rechtliche Hinweise. Sie enthalten keine README-Dateien, Handbücher oder Beispiele; die integrierte Benutzerdokumentation erhalten Sie über die separate Resources-Distribution. Native Ressourcenpfade und Anforderungen an die Geräteabnahme bleiben unverändert.

Mobiles `TranslateMessage` delegiert über die öffentliche C-ABI. Eigentümerschaft von Übersetzungspuffern und Fehlerverhalten sind unter [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/de-DE/abi-and-lifetime.md) spezifiziert; die Android-JNI-Kodierung wird unter [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/de-DE/index.md) gepflegt.

Implementierungsfingerabdrücke von Core und Ziel-AOT enthalten `Shared/Private/VeroScriptFloatParsing.h`, `VeroScriptFloatFormatting.h` und `VeroScriptJsonString.h`. Python-Quelldistributionen enthalten alle erforderlichen `Shared/Private`-Eingaben, einschließlich `VeroScriptDarwinPaths.h` für die Application-/Paket-Laufzeit. Der Android-Python-Quell-Digest deckt außerdem Application und dessen C-Quellen ab. Dies sind private Build-Eingaben, keine öffentlichen SDK-Header und kein Nachweis für eine Geräteabnahme.

<a id="mobile-execution-worker"></a>

`Private/VeroScriptMobile.cpp::WithCompilerStack` prüft unter Android/Apple den Stack des Aufrufers. Unterhalb von 8 MiB wird ein 8-MiB-pthread erzeugt und synchron gejoint; andernfalls verbleibt die Ausführung auf dem Aufrufer-Thread. Der Worker verantwortet Erstellung, Ausführung und Zerstörung der gesamten `FSession`, nicht nur das Parsen. Er fängt Ausnahmen ab und wirft sie nach dem Join erneut. Bewahren Sie die Bereinigung des aktiven Session-Zeigers unter dem Abbruch-Mutex vor der Zerstörung der Session sowie die äußere Bereinigung des Ausführungszustands bei jedem Ausgang. Direkte `FSession`-Aufrufe nutzen diesen Helfer nicht; dort stellt der Host den Stack bereit. Das Budget erhöht weder Sprachverschachtelungs- noch Aufruftiefen- oder Ausführungslimits. Testen Sie gültige Eingaben bei kleinem Stack, Parser-Limit-Diagnosen, Ausnahmefortpflanzung, Abbruch und Wiederverwendung. Die Android-Fixture enthält eine Wiederherstellung bei begrenzter Verschachtelung; Apple-Regressionstests legen den Aufrufer-Stack explizit auf 512 KiB fest.

<a id="mobile-message-coverage"></a>

Halten Sie den Mobile-Katalog vollständig für C++-Session-/Runner-Fehler, Android-AOT-/Java-Validierung und iOS-Factory-/Backend-Fehler. Native C++- und Java-Validierung nutzen die bestehenden Übersetzungseinstiegspunkte; JNI/NSError übersetzen Adapter-Ausnahmen an ihrer Grenze. Übersetzen Sie bei `std::system_error` den Projektkontext, ohne Fehlercode oder Kategorie zu ersetzen; der Betriebssystem-Suffix folgt der Sprache der Systembibliothek. Ressourcenfehler behalten den bestehenden Fallback bei. Katalogschlüssel und Platzhaltermengen müssen über alle registrierten Sprachen hinweg übereinstimmen.

Reine Core-/C++-/C-Quellcode-Hosts können Adapter mit `VEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF` deaktivieren. `VEROSCRIPT_INTEROP_STATIC=ON` ist eine Build-Option für Quellcode und statisches Mobile, keine Änderung an der gemeinsam genutzten Desktop-Interop-Distribution.

Ein offizielles Mobile-SDK zeichnet die exakten `bundledNativeVersions` aus den installierten CMake-Exporten auf. Die Komponentenzuordnung muss über alle Slices hinweg übereinstimmen. Die Version einer Komponente kann von der umgebenden SDK-Version oder der Core-Version abweichen.

Mobile-Core-SDK-Exporte mit dem nativen Erweiterungsvertrag liefern die nativen Versions- und Build-Identitäten für die CMake-Quellauswahl. C++ und Interop lösen `VeroScriptBytecodeVm` genau in der über `VS_VEROSCRIPT_VM_VERSION` gewählten VM-Produktversion auf. Importierte Mobile-Targets lehnen eine widersprüchliche Core-Quellidentität oder Komponentenversion innerhalb derselben CMake-Konfiguration ab. [Core-SDK-Auswahl](../../../../../../../../VeroScript/Resources/Docs/Developer/de-DE/build-and-assets.md#source-core-sdk-selection)

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
