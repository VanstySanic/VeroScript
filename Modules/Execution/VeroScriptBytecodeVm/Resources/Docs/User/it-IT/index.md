# Bytecode VM

`VeroScriptBytecodeVm` è l'interprete bytecode con ID backend `vs-bytecode` e nome di distribuzione `vs-bytecode-vm`. La selezione di un interprete è separata dalla scelta della policy di esecuzione `Vm`, `Mixed` o `Jit`. Un host Core/C++ diretto non ha alcun interprete implicito.

## Utilizzo del Runtime installato

Mantieni il Runtime completo corrispondente, inclusa `Vm/`. La selezione automatica usa innanzitutto i candidati abilitati dall'ambiente installato selezionato; l'interprete incluso funge da fallback di prodotto quando non esiste alcun candidato VM automatico utilizzabile. La selezione esplicita o la disabilitazione hanno priorità e non vengono sostituite da tale fallback. I comandi seguenti selezionano l'ID incluso o una directory compatibile estratta. Installa un `.vspkg` nell'ambiente scelto prima di selezionarne l'ID backend. La sola installazione non sostituisce un dominio di esecuzione congelato; gli ID personalizzati richiedono il supporto del pacchetto e l'ambiente selezionato.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

## Embedding dell'SDK statico

In un target host CMake esistente chiamato `app`, individua entrambi i pacchetti SDK corrispondenti e collega entrambi i target. Configura quindi esplicitamente ogni VM diretta prima dell'esecuzione. Il solo collegamento della libreria non la seleziona. Gli host Session/Engine C++ configurano `FEngineConfig` o usano l'apposita API di selezione esplicita.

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

## Selezione e compatibilità

Un dominio congela il proprio interprete quando l'esecuzione viene avviata; `Clear()` e il ricaricamento di Session preservano tale scelta. Una configurazione non riuscita preserva la selezione precedente. Usa una nuova Session per cambiare un interprete congelato. Anche la compilazione che esegue processori di script necessita di una VM esplicita; il normale parsing/compilazione senza tali processori no. Fai corrispondere header SDK, Core, compilatore/runtime, architettura e identità del backend; la sola corrispondenza delle stringhe di versione non garantisce la compatibilità binaria. I prodotti statici Mobile/Web forniscono il proprio assemblaggio esplicito anziché caricare una libreria desktop.

[C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md) · [CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md)

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione del backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

`BytecodeVm::Configure(FEngineConfig&)` imposta i campi di fallback del prodotto. L'overload di Session usa `SetFallbackVmBackendFactory`, preservando scelte esplicite e candidati dell'ambiente. Al contrario, `Configure(vm)` su una `VeroScriptVm` diretta chiama direttamente `SetVmBackendFactory`; la VM di basso livello non risolve autonomamente i candidati installati. Questa distinzione si applica anche all'esempio SDK statico sopra riportato.

<!-- docs-navigation -->

---

[Utente](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
