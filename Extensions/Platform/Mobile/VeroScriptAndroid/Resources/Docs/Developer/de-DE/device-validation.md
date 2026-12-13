# Zielvalidierung der Android-AAR

## Voraussetzungen und Build

Diese eigenständige Test-Fixture nutzt die erstellte Basis-AAR über Java/JNI sowie C11/C++17-Prefab; sie kompiliert keinen zweiten Core. Ihre standardmäßige Release-APK aktiviert R8 und verwendet einen Debug-Signaturschlüssel ausschließlich für die Fixture. Verwenden Sie Python 3.11+ sowie die im [Android-Build-Leitfaden](index.md) festgelegten Versionen von JDK, Gradle, SDK, NDK und CMake. Erstellen Sie zuerst passende SDK-Artefakte in einem neuen Ausgabeverzeichnis. `--with-asmjit` bereitet zusätzlich die optionale JIT-AAR vor.

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --with-asmjit --out-root dist/mobile/android-acceptance --gradle <Gradle-8.11.1-executable>
```

## Auf einem expliziten Ziel ausführen

Starten Sie einen Emulator oder schließen Sie ein Gerät mit aktiviertem Debugging an und wählen Sie dessen exakte Seriennummer aus `adb devices`. Geben Sie die passende Basis-AAR an; das Beispiel fordert explizit die Installations-ABI `x86_64` an.

```text
python Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device/run.py --aar <absolute-base.aar> --sdk <Android-Sdk> --gradle <Gradle-8.11.1-executable> --java-home <JDK-17> --serial <adb-serial> --abi x86_64 --out <report-directory>
```

Fügen Sie `--jit-aar <absolute-jit.aar>` für das optionale Backend und die Zähler der gesteuerten nativen Ausführung hinzu. Verwenden Sie `--abi arm64-v8a` für den ARM64-Slice. `--page-size 4096` oder `--page-size 16384` prüft die native Bionic-`sysconf`-Seitengröße; `--debug` wählt die nicht minimierte Variante aus. Decken Sie API 26 und neuere Versionen sowie beide Seitengrößen ab. Verwenden Sie für jede Konfiguration ein eigenes Ausgabeverzeichnis. Aktivieren Sie bei der JNI-Qualifizierung separat CheckJNI auf einem Test-Emulator.

## Ergebnisse und Abnahmeumfang

Der Runner deinstalliert beziehungsweise ersetzt ausschließlich die in [seiner Build-Konfiguration](../../../../Resources/Tests/Device/build.gradle.kts) deklarierte Testanwendung samt ihrer Daten und lässt das gewählte Gerät bzw. den Emulator weiterlaufen. Er behält die APK, Befehlsprotokolle, `commands.json` und `device-smoke.json` auf. Er prüft die finale 16-KB-ZIP-Ausrichtung der APK, die zurückgegebenen Testergebnisse sowie `INSTRUMENTATION_CODE: -1`; ein adb-Prozess-Exit-Code allein reicht nicht aus. Jeder Versuch setzt `acceptancePassed` zunächst auf `false`. Der Wert wird erst `true`, nachdem alle Prüfungen – einschließlich angeforderter ABI und Seitengröße – bestanden wurden.

Die Testfälle decken Asset-Importe/Unicode-Namen, UTF-8/NUL-Ausgabe, float32-Rundung, Speicher-/Ausführungs-/Ausgabebudgets, Cache-Wiederverwendung, Ablehnung von Berechtigungen, Wiederherstellung, explizite Backend-Auswahl, Abbruch, Ablehnung nebenläufiger Ausführung, Schließen, Lokalisierung sowie die Lebensdauer von JNI-AOT-Katalogen ab. Der Katalog-Testfall führt keinen generierten AOT-Anwendungscode aus. Eine ARM64-Bibliothek unter nativer Emulator-Übersetzung qualifiziert keine physische ARM64-Hardware; bewahren Sie die tatsächliche Geräte-/Emulator-Identität und Artefakt-Hashes gemeinsam mit dem Bericht auf. Diese Fixture ersetzt weder Python-, C#- und Grafik-Tests noch die abschließende Anwendungsabnahme.

Der nachfolgende reine Python-Regressionstest für die Berichtsverarbeitung simuliert native Befehle. Er validiert die Runner-Logik, keine Android-Laufzeit. Das Vorhandensein einer Fixture, eine reine Host-Prüfung oder ein Build allein stellen keine Zielabnahme dar.

```text
python -m unittest discover -s Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device -p test_run.py
```

<!-- docs-navigation -->

---

[Android](index.md) · [VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/device-validation.md) · [de-DE](device-validation.md) · [es-ES](../es-ES/device-validation.md) · [fr-FR](../fr-FR/device-validation.md) · [it-IT](../it-IT/device-validation.md) · [ja-JP](../ja-JP/device-validation.md) · [ko-KR](../ko-KR/device-validation.md) · [pt-BR](../pt-BR/device-validation.md) · [ru-RU](../ru-RU/device-validation.md) · [zh-CN](../zh-CN/device-validation.md) · [zh-TW](../zh-TW/device-validation.md)
