# Backend VM sostituibili

<a id="vm-provider-assembly"></a>

Il Core possiede programmi, valori, frame logici, operazioni del linguaggio, governance e dispatch. L'interprete bytecode completo appartiene a `VeroScriptBytecodeVm` in `Modules/Execution/VeroScriptBytecodeVm`. Il suo ID backend è `vs-bytecode`; il nome del pacchetto è `vs-bytecode-vm`. Il Core puro non seleziona implicitamente né una VM né un JIT. Il Runtime assembla esplicitamente la libreria dinamica ufficiale in `Vm/`; i prodotti statici Interop, Web e mobile iniettano esplicitamente la propria VM.

## Assemblaggio statico

```cmake
find_package(VeroScript 0.7.1 CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptBytecodeVm.h"
#include "VeroScriptVm.h"

auto factory = VeroScript::BytecodeVm::CreateFactory(VeroScript::GetVmHostServices());
VeroScript::VeroScriptVm vm(output);
std::string error;
if (!vm.SetVmBackendFactory(factory, error))
{
	throw std::runtime_error(error);
}
```

## Assemblaggio dinamico

```cpp
if (!vm.SetVmBackendPath("./Vm", error))
{
	throw std::runtime_error(error);
}
```

```text
veroscript --vm-backend vs-bytecode app.vs
veroscript --vm-backend ./custom-vm app.vs
veroscript --vm-backend ./Vm/VeroScriptVmBytecode.dll app.vs
```

La selezione appartiene a un dominio di esecuzione e si congela quando l'esecuzione dello script viene avviata. `Session.Clear()` non la scongela. Ogni contesto attivo dispone di un'istanza separata; la rientranza sincrona utilizza la stessa istanza attiva. Il backend ufficiale può riutilizzare un'istanza completamente inattiva nello stesso dominio e thread. Una configurazione fallita preserva la scelta precedente; un errore prima dell'ingresso rimane correggibile.

Anche i processori di compilazione degli script richiedono una scelta di esecuzione esplicita: `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` o `.VmBackendPath`. Il parsing, la compilazione ordinaria e l'analisi che non eseguono processori non necessitano di alcuna VM. I worker e i contesti di teardown isolati ereditano la selezione e le regole di governance esistenti.

## Build standalone e SDK

Il contratto di esecuzione è header-only e non collega alcun binario Core. I backend chiamano le operazioni del linguaggio tramite servizi forniti dal loro proprietario Core effettivo. Gli host collegano Core più una VM statica, oppure collegano Core e caricano una VM dinamica. Un SDK combinato può contenere entrambi; il solo linking non esegue alcuna registrazione.

```text
cmake --install <build> --component VeroScriptExecutionContract --prefix <sdk>
cmake --install <build> --component VeroScriptBytecodeVmSdk --prefix <sdk>
cmake -S Modules/Execution/VeroScriptBytecodeVm -B <vm-build> -DCMAKE_PREFIX_PATH=<sdk>
```

## Vincoli di esecuzione e pubblicazione

`EExecutionBackend::Vm/Mixed/Jit` rimane una policy separata. Nessun JIT viene selezionato per impostazione predefinita. Una VM o capacità mancante segnala un errore senza preparare gli argomenti due volte né nascondere il fallback. Limiti, cancellazione, permessi e pulizia limitata condivisa mantengono la semantica del Core. Una pulizia incompleta o uno stato backend non valido richiede il reset della Sessione. La versione del prodotto è `0.7.1`; i binari devono inoltre corrispondere per fingerprint degli header pubblici, compilatore, STL, CRT, piattaforma e layout. Windows usa impostazioni `/MD` corrispondenti; iOS/Web usano l'assemblaggio statico. I test desktop non sostituiscono la validazione della toolchain/dispositivo mobile.

La distribuzione indipendente fornisce un archivio portatile ZIP/tar e un `.vspkg` installabile con il manifest alla radice dell'archivio. Installa quest'ultimo con `veroscript install ./vs-bytecode-vm-0.7.1-<target>.vspkg --path=<project>`. L'installazione registra il servizio `vm` e l'ID `vs-bytecode`; non modifica un dominio di esecuzione esistente. Un'estrazione portatile può essere selezionata direttamente per file o directory.

## Compilazione senza VM

```cmake
find_package(VeroScript 0.7.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript)
```

```cpp
#include "VeroScriptCompile.h"

auto compiled = VeroScript::VeroScriptCompile::CompileSource(
	"int answer(){return 42;}", "answer.vs");
// compiled.bSuccess / compiled.Error / compiled.Module
```

La GUI e altri host SDK C++ passano la VM selezionata tramite `FEngineConfig`; gli script di markup usano `Gui::FMarkupScriptOptions::Engine`. Gli adattatori preservano tale scelta; l'SDK C++ grezzo non seleziona implicitamente alcun backend. I test dei moduli nel repository standalone possono fornire esplicitamente `-DVEROSCRIPT_TEST_VM_LIBRARY=<file backend dinamico corrispondente>`.
