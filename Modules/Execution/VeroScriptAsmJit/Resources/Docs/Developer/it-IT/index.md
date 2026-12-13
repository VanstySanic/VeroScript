# Manutenzione del backend

Consulta [Servizi JIT del Core e concorrenza](../../../../../../../VeroScript/Resources/Docs/Developer/it-IT/jit-and-concurrency.md#native-abi-version).

Il Core possiede il contratto di esecuzione, i contratti JIT pubblici, i servizi di runtime, la validazione, lo scheduling e il tracciamento delle generazioni. L'IR concreto, il lowering, l'emissione nativa, l'esecuzione Linear portabile e l'archiviazione degli eseguibili appartengono a `Modules/Execution/VeroScriptAsmJit`, non al Core. `Private/JitSupport` implementa la cache generica e il caricatore di moduli. Le impronte degli header pubblici e l'handshake di compilatore/STL/runtime/piattaforma, non la sola versione del prodotto, determinano la compatibilità binaria del backend. L'interprete bytecode appartiene al modulo indipendente `VeroScriptBytecodeVm`.

## Build e ABI

`VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` compila il Core senza il backend concreto. Impostalo su `ON`; `VEROSCRIPT_ENABLE_ASMJIT=ON` abilita l'emissione nativa e `OFF` mantiene l'esecuzione Linear portabile. Gli host da sorgente collegano `VeroScriptAsmJit` e iniettano `CreateAsmJitBackendFactory()`. `VeroScriptAsmJitBackend` compila un modulo condiviso separato senza una copia del Core. I target emettitori importati richiedono PIC compatibile ove necessario, e il loro proprietario distribuisce le dipendenze condivise. Il caricamento dinamico su Windows richiede `/MD` o `/MDd`.

```cmake
target_link_libraries(MyHost PRIVATE VeroScriptAsmJit)
```

## Contratti di runtime

Mantieni distinti gli stati di compilazione `Ready / Unsupported / Deferred / Failed` e gli stati di invocazione `NotEntered / Returned / ControlTransfer / Failed`. Solo `NotEntered` consente la riesecuzione su VM. Il Core valida proprietà, servizi e budget prima della pubblicazione. Gli eseguibili mantengono la proprietà del codice e del modulo; i contesti di invocazione, i frame e i valori sono presi in prestito solo mentre sono attivi. Riacquisisci le viste dopo chiamate annidate. I flag live di errore, controllo e callback devono essere riletti a ogni decisione del percorso rapido.

L'idoneità al riutilizzo del codice di sessione, l'esecuzione governata, i limiti di conservazione e il tracciamento delle risorse sono gestiti in [Sessione C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/Developer/it-IT/session.md#session-jit-cache).

## Verifiche di rilascio

L'handshake POD `veroscript_jit_query` verifica API, impronta degli header pubblici, compilatore/STL, modalità C++, runtime e piattaforma prima di creare una factory C++. Preserva la durata della libreria attraverso factory, worker e artefatti eseguibili. Testa il Core senza backend, contratti personalizzati iniettati, librerie incompatibili, selezione esplicita di file/directory, fallback senza riesecuzione, recupero delle risorse e invalidazione della cache di Session. Impacchetta usando `package-veroscript-jit.py`; le versioni indipendenti del backend non allentano la corrispondenza ABI. I dispositivi e i simulatori iOS vietano il caricamento dinamico e l'emissione nativa; i backend portabili iniettati staticamente richiedono una propria validazione.

La build Gradle dell'AAR Android legge `businesses.Jit` da [ReleaseVersions.json](../../../../../../../Resources/Tools/Packaging/ReleaseVersions.json). `-PveroscriptAsmJitVersion=<version>` seleziona una versione esplicita del prodotto AsmJit.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/it-IT/jit-and-concurrency.md)

## Quote di byte trattenuti

Un valore zero per `MaxNativeBytes` o `MaxRetainedPayloadBytes` non consente alcun byte trattenuto in quella categoria; questi limiti in byte differiscono dai budget di policy illimitati impostati a zero.

Gli archivi ufficiali del backend sono pubblicati sotto `Release/Modules/Execution/Jit/<target>/<version>/archives/`. I moduli non hanno nuovi installer autonomi. Il payload funzionale mantiene le dipendenze di runtime e le note legali ed esclude documentazione, esempi, test, benchmark e simboli. Mantieni la documentazione sorgente in Resources/Docs e pubblicala tramite la raccolta documentale integrata di Resources.

## Manutenzione delle dipendenze vendored

AsmJit è di proprietà di questo modulo. Mantieni i suoi sorgenti sotto `ThirdParty/asmjit`, conserva la [licenza](../../../../ThirdParty/asmjit/LICENSE.md) originale e registra la revisione upstream in [VERSION.txt](../../../../ThirdParty/asmjit/VERSION.txt). Non spostare i sorgenti vendored in Resources/Docs e non copiarli nel Core. `VEROSCRIPT_ENABLE_ASMJIT=OFF` seleziona l'implementazione portabile di un backend compilato; `VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` omette questo modulo backend.

Quando aggiorni la dipendenza, sostituisci la revisione vendored, conserva le relative note e le licenze del database di generazione del codice, aggiorna VERSION.txt e la riproduzione esatta della licenza nelle [note del modulo](../../../Licenses/NOTICES.md), quindi riconfigura ed esegui i test JIT e di impacchettamento. Preserva la compatibilità con compilatore/STL/runtime e valida sia le configurazioni con emissione nativa sia quelle portabili. Il componente di installazione del backend esporta LICENSE.md e VERSION.txt in `licenses/asmjit/`; verifica i relativi byte rispetto ai file sorgente originali. L'indice condiviso delle note è Resources/Licenses/README.md; le note delle dipendenze sono di proprietà del modulo che le utilizza.

## Blocchi scalari controllati e copertura parziale dei cicli

I cicli interi brevi controllati possono usare un CFG nativo con blocchi di operandi primitivi del Core. Ogni istruzione bytecode verifica e addebita comunque limiti, annullamento e timeout; i conteggi non vengono pre-addebitati in blocco. EnableScalarBlocks rifiuta prima dell'ingresso i controlli di esecuzione personalizzati dell'host e gli osservatori di mutazione. Le rappresentazioni scalari non supportate riprendono i servizi ordinari all'istruzione corrente senza controlli/conteggi duplicati né riesecuzione della funzione. I cicli complessi mantengono la selezione dei costi della VM.

L'operatore `+=` su stringhe con tipi compatibili partecipa alla normale validazione CFG. Un ciclo testuale non ottimizzato non nasconde un altro ciclo con implementazione nativa nella stessa funzione. La modalità Mixed controllata resta esplicitamente opt-in.

Piccole espressioni lineari con ricevitore intero possono preferire il piano di chiamata limitato del Core rispetto a un bridge di chiamata nativo. Si tratta di una scelta basata sui costi dopo la normale compilazione/validazione del backend; gli errori, gli osservatori di mutazione e la governance dell'esecuzione mantengono i consueti percorsi VM. Corpi più grandi, chiamate e cicli restano idonei ai propri piani di backend indipendenti.

`bPreferVmForNestedExecution` si applica solo a un chiamante interprete non governato; le chiamate autonome dell'host e i chiamanti nativi mantengono l'ingresso nativo.

Consulta [Servizi JIT del Core e concorrenza — Validazione](../../../../../../../VeroScript/Resources/Docs/Developer/it-IT/jit-and-concurrency.md#construction-dispatch).

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
