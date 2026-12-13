# SDK C++

L'SDK C++ è la superficie di integrazione nativa per VeroScript. Contiene l'API di embedding runtime e gli strumenti sorgente orientati al C++. L'ABI C utilizzata da Python, C#, Rust e altri adattatori è documentata separatamente nell'[SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md).

## Scegliere un modulo

| Modulo | A cosa serve |
| --- | --- |
| [Embedding](embedding.md) | Verificare, caricare, eseguire, chiamare, ricaricare e configurare VeroScript da un host C++. |
| [Binding host](bindings.md) | Descrivere e registrare funzioni native, tipi host, membri, operatori e tipi host generici. |
| [AOT](aot.md) | Generare sorgente C++17 da VeroScript per una build nativa. |
| [Frontend C++](frontend.md) | Analizzare il sottoinsieme C++17 supportato nell'AST pubblico condiviso. |
| [BindGen](bindgen.md) | Generare un Binding Catalog e riferimenti API leggibili da dichiarazioni C++. |
| [Transpiler](transpiler.md) | Convertire il sottoinsieme C++17 supportato in sorgente VeroScript e source map. |

Il frontend è condiviso da BindGen e Transpiler. Accetta intenzionalmente un sottoinsieme delimitato di dichiarazioni/sorgenti e fallisce in modo sicuro (fail-closed) con diagnostiche quando un costrutto non può preservare il proprio significato. BindGen descrive una superficie nativa esistente; Transpiler converte la semantica del sorgente; nessuno dei due strumenti è un compilatore C++ generico.

## Ordine di integrazione

Per un'applicazione host, seguire questo ordine:

<a id="explicit-vm-selection"></a>

Prima dell'esecuzione, selezionare una VM compatibile tramite `FEngineConfig::VmBackendFactory`/`VmBackendPath` o l'API di selezione della Session. Il solo collegamento all'SDK C++ non seleziona alcun interprete. Anche i processori di compilazione basati su script necessitano di una VM. Seguire la documentazione di [VeroScriptBytecodeVm](../../../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/it-IT/index.md) per i target SDK e la configurazione richiesti.

1. Scegliere `VeroScriptEngine` per operazioni singole oppure `VeroScriptSession` per moduli e stato runtime a lunga durata.
2. Registrare funzioni e tipi host prima di caricare un modulo.
3. Eseguire `CheckSource`/`CheckFile` prima di `RunSource`/`RunFile` quando l'host può segnalare gli errori di validazione separatamente.
4. Esportare e validare il catalogo di binding quando la superficie host viene consumata da un IDE, LSP, pacchetto o analizzatore statico.
5. Trattare i callback e l'esecuzione sui thread worker come punti di ingresso concorrenti dell'host; sincronizzare lo stato di proprietà dell'host.

## Confini di thread e output

Le variabili globali degli script e i campi statici delle classi sono isolati per ogni thread worker nativo. Utilizzare `channel<T>` quando lo script necessita di un meccanismo esplicito di condivisione sincronizzata. I callback nativi, gli intercettori di istanza, gli osservatori di mutazione e i simboli host AOT possono essere eseguiti in modo concorrente quando vengono raggiunti dai worker. Mantenere vivi lo stato catturato e `UserData` per l'intera durata dell'esecuzione e fornire la necessaria sincronizzazione lato host.

Il bundle AOT viene ricostruito intenzionalmente come un'unica unità di traduzione. Il sorgente di ingresso, i frammenti di runtime, i frammenti di programma e il manifest costituiscono una distribuzione sorgente, non librerie collegabili indipendentemente. Ciò preserva i template, il linkage interno e l'ordine di inizializzazione globale.

## Memoria gestita

API host: `VeroScriptSession::GetMemoryContext()` / `VeroScript::Memory`. Vedere il riferimento [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md) per proprietà, quote, scadenza delle viste e lease.

## Lingua delle diagnostiche degli strumenti sorgente

Il frontend C++ e gli strumenti C++ BindGen/Transpiler attualmente emettono la propria guida, gli errori sugli argomenti e le diagnostiche sulle dichiarazioni in inglese. Le CLI di BindGen/Transpiler non accettano `--lang`; la selezione di una lingua diagnostica di runtime non traduce questi messaggi degli strumenti. I codici diagnostici e le posizioni sorgente rimangono adatti alla gestione programmatica.

## Ambiente di modulo e backend

Quando un ambiente di modulo fornito dispone di resolver di esecuzione, Engine/Session può ereditare le sue scelte automatiche di backend. Le factory e i file/directory espliciti mantengono comunque la priorità; l'assemblaggio diretto di `VeroScriptVm` rimane esplicito. Vedere [Selezione dei backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
