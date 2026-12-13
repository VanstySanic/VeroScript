# Documentazione tecnica di VeroScript Interop

`VeroScriptInterop` è l'ABI di processo C11 stabile utilizzata dagli host non C++. Questo documento è destinato ai manutentori dei binding. L'header ABI, l'implementazione, i test e i binding generati per i consumer sono autorevoli; questo documento non deve inventare un'astrazione di linguaggio gestito assente dal contratto C.

## Superficie ABI

L'header pubblico definisce contesti opachi per sessione, valore, chiamabile, contesto di chiamata, buffer, pacchetto, intercettazione, tipo host generico e serializzazione. Definisce inoltre viste di stringhe e byte, valori di stato ed enum, opzioni di sessione, overlay di sorgenti, configurazione di runtime, policy/statistiche JIT, firme native, descrizioni di tipi host, eventi di mutazione e callback visitatori.
La funzionalità di cache JIT di sessione espone un interruttore di policy, limiti di risorse conservate e statistiche cumulative del contesto di cache. Passare sempre le strutture complete correnti.

Le funzioni esportate coprono query di runtime/versione/funzionalità, buffer, cataloghi di localizzazione, creazione e distruzione di sessioni, configurazione, caricamento di sorgenti/file, esecuzione, valori, chiamate, pacchetti, binding host, intercettori, mutazioni, reflection e serializzazione. I nomi esportati, i layout, la convenzione di chiamata, i valori degli enum e il significato degli stati sono parte dell'ABI, non semplice documentazione descrittiva.

## Proprietà e viste

Gli handle opachi hanno regole esplicite di creazione, prestito, conservazione e distruzione. Una vista non è proprietaria. Una vista di stringa o byte restituita non deve sopravvivere all'oggetto che la possiede e un buffer deve essere copiato prima che il proprietario venga rilasciato. I contesti di callback sono validi solo per la chiamata di callback documentata. I binding devono rendere espliciti questi vincoli invece di affidarsi a un garbage collector o a un conteggio dei riferimenti non garantito dall'ABI C.

## Callback e thread

I risultati dei callback vengono restituiti tramite il contratto di stato dei callback ABI. Eccezioni nei callback, conversioni fallite e dati utente non validi devono essere segnalati senza causare perdite di risorse native. I callback host possono essere invocati dai thread worker degli script; lo stato di proprietà dell'host richiede quindi la propria sincronizzazione. Le restrizioni sul thread creatore e le regole di rientro dei callback devono rimanere allineate con il core e con ciascun adattatore di linguaggio.

## Controllo delle versioni

`vs_interop_get_abi_version()` riporta il contratto ABI. La versione semantica del runtime, i bit di funzionalità, i metadati dei pacchetti e la versione ABI sono valori distinti. Non inserire un marcatore numerico di pre-release nella documentazione utente delle versioni né trattare un numero ABI come versione del prodotto. Campi e funzioni additivi richiedono una decisione di compatibilità; modifiche a layout o enum richiedono una revisione ABI e l'aggiornamento dei consumer.

Per un SDK Interop desktop compilato dal sorgente corrente, l'audit di rilascio controlla entrambi gli export di versione CMake in `lib/cmake/VeroScriptInterop/`. `VeroScriptInterop_VERSION` in `VeroScriptInteropConfig.cmake` e `PACKAGE_VERSION` in `VeroScriptInteropConfigVersion.cmake` devono corrispondere alla versione del prodotto Interop selezionata per il rilascio.

## Localizzazione

Le funzioni di localizzazione selezionano ed enumerano le directory canoniche dei cataloghi BCP 47. La scoperta delle lingue non deve presumere un numero fisso di lingue. Le chiavi di catalogo, i nomi delle funzioni esportate, i codici di stato, i valori ABI, gli ID diagnostici e le stringhe di versione non vengono mai tradotti.

## Dettagli su sessioni, valori e callback

Le API di sessione distinguono operazioni sul thread proprietario, operazioni su sessione inattiva e operazioni consentite durante un'esecuzione. Caricamento, pulizia, reflection, gestione dei pacchetti, configurazione e modifiche ai binding vengono rifiutati quando le relative precondizioni non sono soddisfatte. `vs_interop_session_copy_last_error()` è il fallback per errori a livello di operazione; la diagnostica strutturata si legge tramite le API per conteggio diagnostico, argomenti diagnostici e diagnostica formattata.

La superficie dei valori include valori scalari, stringhe, enum, oggetti host, array, mappe, mappe ordinate, set, code, stack, deque e canali. I callback di enumerazione ricevono viste prese in prestito. La capacità del canale viene configurata prima del primo utilizzo; la chiusura risveglia le operazioni bloccate e gli errori di invio/ricezione restituiscono uno stato più un buffer di errore UTF-8 opzionale di proprietà del modulo. I trasferimenti annidati di funzionalità e le conversioni di tipo non valide sono errori del motore anziché coercizioni riuscite.

Gli helper del contesto di callback forniscono il percorso supportato per restituire un errore da funzioni host native, factory di tipi generici, intercettori di istanza e callback esterni di serializzazione/deserializzazione. Un callback non deve distruggere o ripulire in modo rientrante la sessione proprietaria, a meno che l'implementazione non segnali esplicitamente l'operazione come errore del motore. I dati utente dei callback, i payload degli oggetti host e le radici gestite devono sopravvivere a ogni possibile ingresso del callback.

## Pagine di dettaglio

- [ABI Interop e ciclo di vita](abi-and-lifetime.md)
- [Valori, callback e pacchetti Interop](values-and-callbacks.md)

## Fonte di verità

Usare `Public/VeroScriptInterop.h`, l'implementazione privata e i test, la configurazione del pacchetto CMake e gli adattatori C# e Python che consumano l'ABI. Aggiornare questo documento a ogni modifica di proprietà, layout, callback, threading, stato, locale, funzionalità o controllo delle versioni.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)