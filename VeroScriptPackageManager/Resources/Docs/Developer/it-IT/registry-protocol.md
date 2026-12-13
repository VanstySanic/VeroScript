# Protocollo del registro

Validare il manifest `veroscript-package.json` alla radice dello ZIP rispetto al formato pacchetto `0.2.1`. L'API del registro usa la propria versione di protocollo `0.1.1`.

Il protocollo client è 0.1.1. Usare una base API configurata, HTTPS, JSON UTF-8 e `sourceId` corrispondente. Questo documento descrive l'interfaccia che un registro deve implementare; non è un server ospitato.

La base API CLI ufficiale è `https://veroscript.org/api`, con `sourceId` logico `veroscript.official`. Accodare le rotte seguenti a questa base. Le sorgenti del progetto/lockfile e le opzioni esplicite di API o mirror mantengono le rispettive regole di selezione; gli host integrati configurano la propria sorgente.

| Metodo | Rotta | Contratto |
| --- | --- | --- |
| GET | `/search?q=...` | `sourceId + search JSON` |
| GET | `/packages/{name}` | `veroscript-registry-package` |
| GET | `/packages/{name}/versions/{version}` | `veroscript-registry-version` |
| GET | `/artifacts/{id}/download` | `ZIP` |
| POST | `/uploads` | `veroscript-upload` |
| PUT | `{upload.url}` | `ZIP` |
| POST | `/packages/{name}/versions` | `mode=append + sourceId/name/version/dependencies/conflicts/artifacts/idempotencyKey` |

Gli oggetti versione usano veroscript-registry-version con dipendenze/conflitti comuni e artefatti contenenti id, size, sha256, manifestSha256, target e requires; blocked è opzionale. Gli oggetti pacchetto usano veroscript-registry-package con formatVersion/sourceId/name/versions e stato opzionale withdrawn/blocked della versione. Le risposte di upload usano veroscript-upload e uploadId/method=PUT/url, con headers/expiresAt opzionali. Gli ID degli artefatti sono lettere/cifre ASCII non vuote più `.`, `_`, `-`, escludendo `.` e `..`. Gli artefatti del registro sono archivi ZIP e non hanno il campo `kind`.

Una versione è composta o da un singolo artefatto portatile oppure da artefatti di target mutuamente esclusivi, mai da una sovrapposizione ambigua portatile/nativo. Ogni artefatto concorda su nome canonico, versione, dipendenze e conflitti. sha256 calcola l'hash dei byte esatti dello ZIP; manifestSha256 calcola l'hash dei byte originali del file veroscript-package.json alla radice, inclusi gli spazi bianchi. .vspkg e .zip usano questo stesso protocollo.

## Aggiungere piattaforme a una versione esistente

Usare lo stesso comando `publish` per la pubblicazione iniziale e per le aggiunte successive di piattaforme. Fornire solo i nuovi file `.vspkg`/`.zip`; artefatti esistenti identici vengono accettati senza un altro upload. Nome del pacchetto, versione, dipendenze comuni e conflitti devono corrispondere. Gli artefatti esistenti conservano ID, byte, SHA-256, digest del manifest, dimensione, target e requisiti. Un target portatile si sovrappone a ogni target. Vincoli di uguaglianza su sistema operativo, architettura, ambiente, coreBuild o una chiave ABI condivisa possono dimostrare la disgiunzione; versioni minime diverse o capacità richieste da sole non bastano.

Le seguenti modifiche sono richieste nel backend del registro:

1. Mantenere `POST /packages/{name}/versions`; richiedere `mode: "append"`. Creare una versione assente o unire atomicamente i riferimenti di upload forniti nella versione esistente. È una richiesta additiva, non un elenco sostitutivo. Lo [schema della richiesta di pubblicazione](../../../Schemas/veroscript-publication.schema.json) definisce il corpo.
2. Applicare la proprietà del pacchetto, l'identità dei byte caricati/del manifest e l'immutabilità di dipendenze/conflitti comuni. Preservare gli ID degli artefatti esistenti e i campi immutabili; riutilizzare un artefatto esistente esatto invece di allocare un altro ID. Confrontare i target in ingresso con tutti gli artefatti esistenti e in ingresso, inclusi quelli bloccati. Rifiutare modifiche, eliminazioni e sovrapposizioni con una risposta di conflitto; rifiutare gli append su versioni bloccate/ritirate. Un conflitto rifiuta l'intero batch.
3. Eseguire questi controlli e l'inserimento in un'unica transazione in presenza di concorrenza. Append concorrenti disgiunti possono riuscire entrambi. Il preflight del client non può sostituire i controlli transazionali lato server.
4. Persistere la chiave di idempotenza e la richiesta canonica. La stessa coppia chiave/richiesta restituisce l'esito originale; una richiesta modificata viene rifiutata. L'allocazione dell'upload segue la stessa regola. Preservare i riferimenti di upload completati per i nuovi tentativi; non richiedere mai al client di persistere URL firmati o header di autorizzazione. L'allocazione dell'upload può rinnovare URL firmati di trasporto scaduti mantenendo lo stesso uploadId; ripetere PUT con byte identici deve essere sicuro.
5. Restituire la versione pubblicata completa, inclusi gli ID stabili per gli artefatti vecchi e nuovi. Una risposta contenente solo gli artefatti aggiunti non è sufficiente. Il client verifica tutte le identità osservate in precedenza e tutti gli artefatti richiesti, e consente solo aggiunte concorrenti valide non sovrapposte.
6. La GET autorevole della versione restituisce 404 solo per una versione assente e restituisce la versione completa corrente dopo il commit. Preflight e ripristino usano questa origine direttamente con `Cache-Control: no-cache`, aggirando mirror e cache dei metadati di installazione. Se una risposta di commit va persa, una GET completa corrispondente conferma il successo; altrimenti i riferimenti di upload e l'esatta coppia richiesta/chiave di commit rimangono disponibili per un nuovo tentativo.
7. Aggiornare gli ETag e i metadati CDN/mirror dopo un append preservando identità e byte di download degli artefatti esistenti. L'append di un target preserva i lockfile specifici del target esistenti nel formato lock corrente. Ritiro e blocco sono operazioni di stato mutabile separate, non il permesso di sostituire un artefatto.

Implementare questa semantica di append prima di accettare pubblicazioni dal client aggiornato.

Gli errori contengono code/message/requestId e dettagli strutturati opzionali. GET supporta ETag/If-None-Match e nuovi tentativi limitati. Le POST di upload/commit non devono usare nuovi tentativi ciechi in stile GET. Limitare le credenziali a host/percorsi esatti e isolare i record di ripristino per sorgente logica, API e insieme di artefatti. Il server implementa autorizzazione, scadenza, validazione, indicizzazione, archiviazione, ritiro/blocco, sincronizzazione dei mirror e auditing.

[Schemi](../../../Schemas) · [Manutenzione](index.md)

Il trasporto HTTP incluso rivalida l'header Authorization fornito dal resolver rispetto a ciascun URL di richiesta normalizzato, inclusi i reindirizzamenti. Le implementazioni personalizzate di `IHttpTransport` devono rispettare `FHttpRequest.Credential` su ogni tratta della richiesta: un risultato vuoto rimuove Authorization e le restrizioni di reindirizzamento su origine/percorso continuano ad applicarsi. L'autorizzazione esplicita di upload fornita dal registro rimane separata dalla risoluzione delle credenziali del registro. Le query su un percorso esatto di credenziale rimangono nell'ambito.

L'autorizzazione del resolver viene inoltre trattenuta quando la decodifica percentuale del percorso rivela segmenti autonomi `.` o `..`, inclusi i separatori codificati. I normali nomi di file codificati e i percorsi UTF-8 rimangono validi.

Il registro ufficiale deve riservare i nomi di pacchetto che iniziano con `vs-` ai publisher ufficiali autorizzati, incluse la creazione del pacchetto e le pubblicazioni successive. Il nome canonico del pacchetto di AsmJit è `vs-asmjit`; il suo ID di backend di servizio è `asmjit`. Applicare la riserva nella proprietà lato server e nell'autorizzazione alla pubblicazione. I client mantengono la validazione generica dei nomi di pacchetto; un nome con questo prefisso proveniente da una sorgente locale/privata non è prova di origine ufficiale.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md) · [en-US](../en-US/registry-protocol.md) · [de-DE](../de-DE/registry-protocol.md) · [es-ES](../es-ES/registry-protocol.md) · [fr-FR](../fr-FR/registry-protocol.md) · [it-IT](registry-protocol.md) · [ja-JP](../ja-JP/registry-protocol.md) · [ko-KR](../ko-KR/registry-protocol.md) · [pt-BR](../pt-BR/registry-protocol.md) · [ru-RU](../ru-RU/registry-protocol.md) · [zh-CN](../zh-CN/registry-protocol.md) · [zh-TW](../zh-TW/registry-protocol.md)