# Bytecode VM

`VeroScriptBytecodeVm` ist der Bytecode-Interpreter mit der Backend-ID `vs-bytecode` und dem Distributionsnamen `vs-bytecode-vm`. Die Auswahl eines Interpreters ist unabhängig von der Wahl der Ausführungsrichtlinie `Vm`, `Mixed` oder `Jit`. Ein direkter Core-/C++-Host verfügt über keinen impliziten Interpreter.

## Die installierte Runtime verwenden

Behalten Sie die vollständige passende Runtime einschließlich `Vm/` bei. Die automatische Auswahl nutzt zuerst aktivierte Kandidaten aus der gewählten installierten Umgebung; der mitgelieferte Interpreter dient als Produkt-Fallback, wenn kein nutzbarer automatischer VM-Kandidat existiert. Eine explizite Auswahl oder Deaktivierung hat Vorrang und wird nicht durch diesen Fallback ersetzt. Die folgenden Befehle wählen die mitgelieferte ID oder ein kompatibles entpacktes Verzeichnis aus. Installieren Sie eine `.vspkg`-Datei in der gewählten Umgebung, bevor Sie deren Backend-ID auswählen. Eine Installation allein ersetzt keine eingefrorene Ausführungsdomäne; benutzerdefinierte IDs erfordern Paketunterstützung und die gewählte Umgebung.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

## Das statische SDK einbetten

Suchen Sie in einem bestehenden CMake-Host-Target namens `app` beide passenden SDK-Pakete und verlinken Sie beide Targets. Konfigurieren Sie anschließend jede direkte VM vor der Ausführung explizit. Das bloße Verlinken der Bibliothek wählt sie nicht aus. C++-Session-/Engine-Hosts konfigurieren `FEngineConfig` oder nutzen die entsprechende explizite Auswahl-API.

```cmake
find_package(VeroScript 0.7.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include <sstream>

std::ostringstream output;
VeroScript::VeroScriptVm vm(output);
VeroScript::BytecodeVm::Configure(vm);
```

## Auswahl und Kompatibilität

Eine Domäne friert ihren Interpreter ein, sobald die Ausführung beginnt; Session-`Clear()` und Neuladen behalten diese Auswahl bei. Eine fehlgeschlagene Konfiguration behält die vorherige Auswahl bei. Verwenden Sie eine neue Session, um einen eingefrorenen Interpreter zu wechseln. Kompilierungen, die Skriptprozessoren ausführen, benötigen ebenfalls eine explizite VM; reguläres Parsen/Kompilieren ohne solche Prozessoren dagegen nicht. Stimmen Sie SDK-Header, Core, Compiler/Laufzeit, Architektur und Backend-Identität aufeinander ab; übereinstimmende Versionszeichenfolgen allein begründen keine binäre Kompatibilität. Statische Mobile-/Web-Produkte bringen ihre eigene explizite Assembly mit, anstatt eine Desktop-Bibliothek zu laden.

[C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md) · [CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md)

Einheitliche Regeln für die automatische, explizite und deaktivierte Auswahl sind unter [Dienst-Backend-Auswahl](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

`BytecodeVm::Configure(FEngineConfig&)` setzt die Produkt-Fallback-Felder. Die Session-Überladung verwendet `SetFallbackVmBackendFactory` und bewahrt explizite Auswahlen sowie Umgebungskandidaten. Im Gegensatz dazu ruft `Configure(vm)` auf einer direkten `VeroScriptVm` unmittelbar `SetVmBackendFactory` auf; die Low-Level-VM löst installierte Kandidaten nicht selbst auf. Diese Unterscheidung gilt auch für das obige Beispiel mit dem statischen SDK.

<!-- docs-navigation -->

---

[Benutzer](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
