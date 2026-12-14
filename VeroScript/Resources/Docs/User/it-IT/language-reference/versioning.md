# Versioning e compatibilità


Le informazioni di versione interessano file sorgente, cache bytecode, pacchetti applicazione, pacchetti libreria e binding host. Una distribuzione dovrebbe utilizzare versioni del linguaggio e del runtime reciprocamente compatibili per tutti questi componenti.

Ispeziona la versione installata con:

```powershell
veroscript --version
```

## Compatibilità dei formati di file

Il formato bytecode Core ha una propria versione. `veroscript --version` la segnala insieme alla versione nativa. L'ABI C Interop è `0.1.2` (`0x102`). WebAssembly utilizza la propria ABI indipendente `0.1.1`. I caricatori di bytecode richiedono una corrispondenza esatta della versione di formato e del magic. Ricompila dai sorgenti i file `.vsbc`, `.vsapp` e `.vslib` creati con build di sviluppo precedenti; non è prevista compatibilità con tali binari.

- `.vs` è sorgente e dovrebbe normalmente essere riverificato dal compilatore corrispondente;
- `.vsbc` è una cache bytecode e non deve essere trattata come formato di distribuzione tra versioni diverse;
- `.vsapp` è un pacchetto applicazione eseguibile e deve corrispondere al proprio runtime e alla propria versione di pacchetto;
- `.vslib` è un pacchetto libreria le cui dichiarazioni pubbliche, versione di pacchetto e runtime devono rimanere compatibili.

Dopo un aggiornamento di versione, esegui nuovamente `--check`, ricompila i pacchetti e rigenera o valida gli artefatti nativi quando usi AOT o binding host.

Le attuali API di lunghezza e indice lineare utilizzano `int64`. Ricompila i pacchetti binari e le cache bytecode prodotti prima di questa modifica, anche se `--version` riporta la stessa versione di prodotto. Usa la libreria standard corrispondente e rigenera gli output AOT durante l'aggiornamento.

## Confini del linguaggio

L'implementazione attuale non fornisce la semantica dei puntatori negli script; le clausole `requires (...)` in coda, le dichiarazioni `concept`, le abbreviazioni `template<Concept T>` (nell'ambito v1 documentato), `__VA_OPT__` per le macro variadiche, le catture per riferimento nelle lambda, i valori di ritorno per riferimento e la reflection a runtime sono funzionalità pubbliche. Le interfacce grafiche utente sono esterne al runtime principale. Considera autorevoli l'elenco delle funzionalità implementate e le note di versione anziché presumere che la sintassi C++ sia automaticamente disponibile.

## Compatibilità dei binding host

Usa la versione del pacchetto SDK installata in `find_package(VeroScript ...)`. I binding precompilati possono richiedere la versione e la build esatte dell'SDK con cui sono stati compilati. Per i pacchetti nativi installabili, `requires.core` verifica la versione nativa del Runtime. Il riutilizzo dipende anche dall'ABI, dal target e dalle dipendenze registrati. [Requisiti di target dei pacchetti nativi](../../../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/authoring.md#native-package-targets)

I binding host dipendono non solo dai nomi delle funzioni ma anche dai tipi dei parametri, dai tipi di ritorno, dai tipi degli elementi dei contenitori, dai tipi chiave/valore e dal ciclo di vita degli oggetti host. Quando questi confini cambiano, aggiorna insieme il catalogo dei binding, il codice host e i chiamanti negli script, quindi ripeti la verifica e la validazione a runtime.

## Confini dei formati di artefatti, immagini e cache

Distingui quattro livelli separati durante l'aggiornamento o la distribuzione di artefatti:

- **Contenitore ZIP `.vsapp` esterno**: validato tramite `veroscript-app.json` e `veroscript-app.files.json`, inclusa la corrispondenza esatta del Core di destinazione `requirements.coreVersion` e l'identità del lock delle dipendenze. Un punto di ingresso `source` viene compilato sotto quel Core di destinazione; un punto di ingresso `compiled-image` (`program/entry.bin`) valida inoltre l'immagine `VSPK` incorporata.
- **Immagine binaria di pacchetto `VSPK` incorporata**: magic `VSPK` permanentemente fisso (`1.1`) utilizzato dalle librerie `.vslib` e dalle immagini di ingresso `.vsapp` compilate. Gli artefatti `.vslib` e `.vsapp` compilati più vecchi e incompatibili vengono rifiutati prima del caricamento e devono essere ricompilati dal sorgente.
- **Cache di avvio gestita `.vsbc`**: magic `VSBC` permanentemente fisso con versione bytecode indipendente (`0.7.1`). Le cache di avvio `.vsbc` obsolete vengono invalidate automaticamente e ricostruite dal sorgente.
- **Cache incrementale locale su disco `VSIC v3`**: cache del compilatore opzionale per modulo (`mod_<sha256_24>.vsic`, `FormatVersion = 3`, indicizzata per `VEROSCRIPT_CORE_IMPLEMENTATION_ID` e digest SHA-256 del payload; distinta dalla versione di prova degli input di compilazione `CompileInputProofVersion = 3`). Gli shard legacy `VSIC v1`/`v2` e qualsiasi mancata corrispondenza, corruzione, avviso o directory non scrivibile eseguono silenziosamente il fallback sulla compilazione in memoria senza influire su `VSBC`, `VSPK` o sull'ABI C Interop `0x102`.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
