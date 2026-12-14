# Manutenzione della Bytecode VM

Il Core possiede le operazioni del linguaggio, i valori, i frame logici, la governance, la pulizia e i contratti di dispatch. Questo modulo possiede l'interprete completo in `Private/VeroScriptBytecodeVmExecution.cpp`, l'esecuzione dei membri e la diagnostica. La libreria statica e il modulo dinamico collegano il solo header `VeroScriptExecutionContract`, non un secondo binario del Core. `BytecodeVm::CreateFactory` riceve i servizi dal Core effettivamente proprietario.

`FVmInvocation` riceve frame del Core già preparati. Preserva la relativa generazione di dominio/contesto/programma, il token di chiamata e il confine del frame; non preparare gli argomenti e non entrare nel frame due volte. Imposta `bEntered` prima della prima operazione semantica. `NotEntered` è valido solo finché non è iniziata alcuna esecuzione. Le continuazioni, la strumentazione, la governance e il comportamento di pulizia/reset incompleto rimangono contratti del Core.

Ogni contesto attivo ha una propria istanza; la rientranza sincrona utilizza la sua istanza attiva. Il backend ufficiale supporta il rebinding in stato inattivo nello stesso dominio/thread. Scollega i programmi obsoleti prima della sostituzione e mantieni la factory/modulo finché esistono istanze. La factory allocatrice distrugge le proprie istanze; il descrittore di query fornisce la distruzione della factory nel modulo allocatore.

Il punto di ingresso dinamico è `veroscript_vm_query`. Valida `CoreVersion` del prodotto, dimensione del descrittore, `BuildVmModuleAbi()`, ID/versione e capacità prima di usare la factory. La codifica del prodotto è major:8/minor:8/patch:16; è distinta dalla codifica della versione C ABI. L'identità dell'implementazione generata traccia i sorgenti del modulo. La corrispondenza di header pubblici/compilatore/STL/CRT/piattaforma/layout è richiesta anche quando le stringhe di versione del prodotto coincidono.

`VS_VEROSCRIPT_VM_VERSION` è l'impostazione cache CMake numerica `major.minor.patch` per il prodotto VM indipendente; il valore predefinito è `0.8.1`. Fornisce la costante generata `VEROSCRIPT_VM_VERSION`, i descrittori di versione di factory/modulo e la versione installata del pacchetto CMake. I packager completi passano la versione del business `Vm` registrata e rifiutano una cache obsoleta o un artefatto non corrispondente. Mantieni questa versione di prodotto separata da `CoreVersion`, dall'ABI di servizio e dalle impronte di implementazione/header; cambiare la versione non rende utilizzabili binari incompatibili.

Il progetto CMake autonomo consuma un `VeroScriptExecutionContract` installato; l'integrazione alla radice fornisce anche il Core effettivo per i test. `VeroScriptVmBackendStaticTests` e il test opzionale `VeroScriptVmBackendDynamicTests` verificano entrambe le forme. `Resources/Tests/Contract.cpp` e `Package.py` coprono il consumo del contratto e del pacchetto. Le modifiche richiedono la verifica di capacità, fallback prima dell'ingresso, rientranza, governance, pulizia/reset, cicli di vita dei proprietari e consumer installati. iOS/Web compilano l'assemblaggio statico; i risultati desktop non attestano la validazione su dispositivo/piattaforma.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/it-IT/vm-backends.md)

<!-- docs-navigation -->

---

[Sviluppatore](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
