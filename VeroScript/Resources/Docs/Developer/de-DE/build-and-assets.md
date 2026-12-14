# Kern-Build und Laufzeit-Assets

[Austauschbare VM-Backends](vm-backends.md)

## Build-Ziel

Siehe [Austauschbare VM-Backends](vm-backends.md#vm-provider-assembly).

## Asset-Abhängigkeit

Das Ziel hängt von `VeroScriptRuntimeAssets` ab. Es stellt Kataloge über das gemeinsame Bereitstellungsprofil `Resources/Tools/CMake/VeroScriptLocalization.cmake` bereit, entfernt veraltete Katalog-JSON-Dateien, kopiert geänderte Kataloge und kopiert Standardbibliotheksdateien in das Laufzeit-Ausgabeverzeichnis. Die explizite Abhängigkeit gilt auch für einzelne Testziele, damit ihre Katalogressourcen den aktuellen Quellen entsprechen.

Der Gebietsschema-Lader akzeptiert `VERO_LOCALIZATION_DIR` und durchsucht anschließend bereitgestellte und Quell-Checkout-Stammverzeichnisse; siehe [Lokalisierungsressourcen und Bereitstellung](localization-and-resources.md) für die genaue Reihenfolge. Ein gültiger Baum erfordert eine `en-US`-Basis, qualifizierte kanonische BCP-47-Kulturverzeichnisse und eindeutige MessageIds. Übersetzte Dateien und Schlüssel dürfen Teilmengen von Englisch sein und fallen auf diese Basis zurück. Module und Standardbibliotheks-Stammverzeichnisse können gültige Kataloge zusammenführen, ohne bestehende IDs zu überschreiben. Verfügbare Sprachen werden aus geladenen Katalogen ermittelt.

## Kompatibilität

Öffentliches Bytecode-, Paket-, Diagnose-, Host-Binding- und Gebietsschemaverhalten ist unabhängig davon, ob asmjit aktiviert ist. Architekturspezifische native Blätter müssen als Ausführungsfähigkeiten beschrieben werden, nicht als neue Sprach- oder Bytecode-Version.

## Build-Infrastruktur und Erweiterung von Quellkatalogen

Das eigenständige Repository besitzt die Hilfsdateien unter `Resources/Tools/CMake`; verwenden Sie diese Pfade direkt vom Repository-Stammverzeichnis aus, ohne `Script/`-Präfix. `InitializeModuleFromEnvironment` ist in der öffentlichen Gebietsschema-API deklariert und verwendet einen Pfad relativ zum entdeckten Quellmodul, zum Beispiel `VeroScriptTooling` oder `Extensions/Language/Cpp/VeroScriptCpp`. Es führt ohne Überschreiben bestehender IDs nur dann zusammen, wenn der Kern Quellkataloge ausgewählt hat. Ein expliziter Katalogaustausch löscht diesen Quellerkennungszustand. `VeroScriptLocaleSourceTests` verifiziert die Erkennung umbenannter Module und die Modulkatalog-Erweiterung.

- [Lokalisierungsressourcen und Bereitstellung](localization-and-resources.md)

<a id="source-core-sdk-selection"></a>

## Core-SDK-Auswahl für Adapter-Quell-Builds

Json und die Network-Familie verwenden `vs_select_source_core` für Skript-Bindings. Die Hilfsfunktion bedient außerdem Core-Integrationen in Image, Font, Stb, FontBackend, Gui und RmlUi. Ohne explizite Anforderung nutzt die Hilfsfunktion die in `VeroScriptVersion.h` deklarierte native Version als Minimum. Sie prüft zuerst ein vorhandenes Core-Ziel. Enthält der Build kein Core-Ziel, sucht sie nach einem installierten SDK anhand der von diesem SDK verzeichneten nativen Version.

Für Quell-Builds der Bindings Json, Network, Http, WebSocket, P2P, Boost, Curl und DataChannel verlangt ein nicht gesetztes oder leeres `VEROSCRIPT_<MODULE>_CORE_REQUIREMENT` die exakte native Core-Version aus `VeroScriptVersion.h` (`0.8.1` in diesem Quelltext). Verwenden Sie für einen separaten Entwicklungs-Build den großgeschriebenen Modulnamen, etwa `VEROSCRIPT_JSON_CORE_REQUIREMENT`, um eine exakte Version (`0.8.1`), ein Minimum (`>=0.8.1`) oder einen Bereich (`>=0.8.1 <0.9.0`) festzulegen. Die obere Grenze ist exklusiv. Löschen Sie den zwischengespeicherten Wert oder setzen Sie ihn auf eine leere Zeichenkette, um die exakte Vorgabe wiederherzustellen. Das ausgewählte Core-Ziel muss seine native Vertrags- und Implementierungsidentität bereitstellen.

Installierte Bindings-Exporte legen die Produktversion des ausgewählten Core-SDKs fest. Die Exporte von Json und der Network-Familie prüfen zusätzlich die Core-Implementierungsidentität. GUI-Skripting verwendet außerdem das mit diesem Core erstellte C++-Runtime-SDK und verzeichnet die eigene Produktversion des C++-SDKs. Die Laufzeit-Wiederverwendung eines kompatiblen dynamischen Pakets wird separat gegen `requires.core`, Ziel-ABI und Abhängigkeiten geprüft. Offizielle installierbare Module verwenden die exakte Release-Core-Version in `requires.core` und pinnen den entsprechenden Core-Build in `target.coreBuild`.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/build-and-assets.md) · [de-DE](build-and-assets.md) · [es-ES](../es-ES/build-and-assets.md) · [fr-FR](../fr-FR/build-and-assets.md) · [it-IT](../it-IT/build-and-assets.md) · [ja-JP](../ja-JP/build-and-assets.md) · [ko-KR](../ko-KR/build-and-assets.md) · [pt-BR](../pt-BR/build-and-assets.md) · [ru-RU](../ru-RU/build-and-assets.md) · [zh-CN](../zh-CN/build-and-assets.md) · [zh-TW](../zh-TW/build-and-assets.md)
