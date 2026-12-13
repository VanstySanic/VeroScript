# Wartung von VeroScriptFontBackend

## Quellcode-Verantwortung und Verifikation

Dieses Modul verwaltet Provider für Font-Shaping, Rasterung und bidirektionale Textanalyse. Seine öffentliche Schnittstelle ist in [`Public/VeroScriptFontBackend.h`](../../../../Public/VeroScriptFontBackend.h) deklariert; die modulspezifischen Eingaben befinden sich in [`Resources/Tests`](../../../Tests).

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<a id="native-provider-maintenance"></a>

Das optionale `VeroScriptFontBackendModule` registriert Font- und Text-Layout-Dienste getrennt. Statische Hosts verwenden `veroscript_font_backend_query`; dynamische Erweiterungs-Hosts verwenden `veroscript_extension_query`. Validieren Sie jeden angeforderten Dienst vor dem Cast gegen den eigenen Vertrag von Font. Gehaltene Faces und Analyseobjekte müssen das Provider-Lease unabhängig vom ursprünglichen Registry-Handle aktiv halten. Belassen Sie FreeType-/HarfBuzz-/SheenBidi-Eingaben, rechtliche Hinweise und den nativen Provider-Build in diesem Modul; Font besitzt die öffentlichen Verträge, die Standardschriftart sowie unabhängige Mock-Vertragstests.

## Provider-Build und Lebenszyklus

`VEROSCRIPT_BUILD_FONT_BACKEND` wählt dieses Modul aus. `VEROSCRIPT_FONT_BACKEND_NATIVE_EXTENSION` erstellt den zum Core passenden Provider; `VEROSCRIPT_FONT_BACKEND_STATIC_PROVIDER` wählt dessen benannten statischen Einstiegspunkt aus. Font besitzt die generischen Schnittstellen und ermittelt niemals eigenständig ein konkretes Backend. Belassen Sie FreeType-/HarfBuzz-Faces und SheenBidi-Analysen, gepinnte Eingaben sowie rechtliche Ressourcen in diesem Modul. Font und Text-Layout bleiben unabhängige Dienstbeschreibungen, selbst wenn ihre Backend-IDs übereinstimmen.

Skript-Regressionstests linken explizit die passende `VeroScriptBytecodeVm` und verwenden deren öffentliche Factory. Halten Sie beim Prüfen von Modul-Leases Faces, Analyseobjekte und Layout-Snapshots nach dem Freigeben von Registry-Handles getrennt fest. Prüfen Sie, sofern die Ausführung zulässig ist, rein native Builds und zum Core passende Builds, Abhängigkeitsisolation sowie verschobene SDK-Konsumenten; dokumentieren Sie tatsächliche Fehlschläge und übersprungene Ziele.

[Öffentliche Font-/Layout-Verträge](../../../../../../VeroScriptFont/Resources/Docs/User/de-DE/index.md) · [Wartung des GUI-Konsumenten](../../../../../../VeroScriptGui/Resources/Docs/Developer/de-DE/index.md#gui-text-layout-maintenance)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
