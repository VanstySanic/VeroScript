# Build e asset di runtime del core

[Backend VM sostituibili](vm-backends.md)

## Target di build

Vedi [Backend VM sostituibili](vm-backends.md#vm-provider-assembly).

## Dipendenza dagli asset

Il target dipende da `VeroScriptRuntimeAssets`. Prepara i cataloghi con il profilo di distribuzione condiviso `Resources/Tools/CMake/VeroScriptLocalization.cmake`, rimuove i file JSON di catalogo obsoleti, copia i cataloghi modificati e copia i file della libreria standard nella directory di output del runtime. La dipendenza esplicita si applica anche ai singoli target di test affinché le loro risorse di catalogo riflettano i sorgenti correnti.

Il caricatore di locale accetta `VERO_LOCALIZATION_DIR` e quindi cerca nelle radici distribuite e nel checkout dei sorgenti; consulta [Localizzazione delle diagnostiche](localization-and-resources.md) per l'ordine esatto. Un albero valido richiede una baseline `en-US`, directory di cultura BCP 47 canoniche qualificate e ID messaggio univoci. File e chiavi tradotte possono essere sottoinsiemi dell'inglese ed eseguono il fallback su tale baseline. Moduli e radici della libreria standard possono unire cataloghi validi senza sovrascrivere gli ID esistenti. Le lingue disponibili vengono rilevate dai cataloghi caricati.

## Compatibilità

Il comportamento pubblico di bytecode, pacchetti, diagnostiche, binding host e locale è indipendente dal fatto che asmjit sia abilitato. Le implementazioni native specifiche dell'architettura devono essere descritte come capacità di esecuzione, non come una nuova versione del linguaggio o del bytecode.

## Infrastruttura di build ed estensione dei cataloghi sorgente

Il repository standalone possiede gli helper in `Resources/Tools/CMake`; usa questi percorsi direttamente dalla radice del repository, senza un prefisso `Script/`. `InitializeModuleFromEnvironment` è dichiarato nell'API locale pubblica e utilizza un percorso relativo al modulo sorgente rilevato, ad esempio `VeroScriptTooling` o `Extensions/Language/Cpp/VeroScriptCpp`. Unisce senza sovrascrivere gli ID esistenti solo quando il core ha selezionato cataloghi sorgente. Una sostituzione esplicita del catalogo azzera tale stato di scoperta sorgente. `VeroScriptLocaleSourceTests` verifica la scoperta di moduli rinominati e l'estensione del catalogo di modulo.

- [Risorse di localizzazione e distribuzione](localization-and-resources.md)

<a id="source-core-sdk-selection"></a>

## Selezione del Core SDK per build da sorgente degli adattatori

Json e la famiglia Network usano `vs_select_source_core` per i binding script. L'helper serve anche alle integrazioni Core in Image, Font, Stb, FontBackend, Gui e RmlUi. Senza un requisito esplicito, l'helper usa la versione nativa dichiarata in `VeroScriptVersion.h` come minimo. Controlla prima un target Core esistente. Se la build non ha alcun target Core, cerca un SDK installato utilizzando la versione nativa registrata da tale SDK.

Per le build da sorgente dei binding Json, Network, Http, WebSocket, P2P, Boost, Curl e DataChannel, un `VEROSCRIPT_<MODULE>_CORE_REQUIREMENT` non impostato o vuoto richiede la versione nativa Core esatta da `VeroScriptVersion.h` (`0.7.1` in questo sorgente). Per una build di sviluppo separata, usa il nome del modulo in maiuscolo, come `VEROSCRIPT_JSON_CORE_REQUIREMENT`, per impostare una versione esatta (`0.7.1`), un minimo (`>=0.7.1`) o un intervallo (`>=0.7.1 <0.8.0`). Il limite superiore è esclusivo. Azzera il valore in cache o impostalo su una stringa vuota per ripristinare il valore predefinito esatto. Il target Core selezionato deve fornire il proprio contratto nativo e le identità di implementazione.

Le esportazioni Bindings installate fissano la versione di prodotto del Core SDK selezionato. Le esportazioni delle famiglie Json e Network verificano anche l'identità di implementazione del Core. Lo scripting GUI usa inoltre il C++ Runtime SDK compilato con quel Core e registra la versione di prodotto propria del C++ SDK. Il riutilizzo a runtime di un pacchetto dinamico compatibile viene verificato separatamente rispetto al suo `requires.core`, all'ABI di destinazione e alle dipendenze. I moduli installabili ufficiali usano la versione esatta di rilascio del Core in `requires.core` e fissano la build Core corrispondente in `target.coreBuild`.

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/build-and-assets.md) · [de-DE](../de-DE/build-and-assets.md) · [es-ES](../es-ES/build-and-assets.md) · [fr-FR](../fr-FR/build-and-assets.md) · [it-IT](build-and-assets.md) · [ja-JP](../ja-JP/build-and-assets.md) · [ko-KR](../ko-KR/build-and-assets.md) · [pt-BR](../pt-BR/build-and-assets.md) · [ru-RU](../ru-RU/build-and-assets.md) · [zh-CN](../zh-CN/build-and-assets.md) · [zh-TW](../zh-TW/build-and-assets.md)
