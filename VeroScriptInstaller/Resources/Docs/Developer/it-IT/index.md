# Documentazione tecnica di VeroScript Installer

`VeroScriptInstaller` contiene l'implementazione multipiattaforma di installazione, riparazione,
disinstallazione, bundle e layout dei pacchetti. Questo documento è destinato ai
manutentori e agli autori di strumenti di rilascio. Per i comandi rivolti all'utente finale, vedere la
[guida all'installazione e alla distribuzione](../../User/it-IT/index.md).

## Proprietà del modulo

Il modulo è suddiviso in quattro livelli:

- `Core/` gestisce archivi di bundle, manifest, metadati dei pacchetti, convalida, sicurezza
  dei percorsi, informazioni di piattaforma, tentativi ripetuti e il motore di installazione.
- `App/` gestisce l'applicazione grafica Avalonia, l'avanzamento/segnalazione e la
  localizzazione dell'interfaccia utente.
- `Tool/` gestisce il punto di ingresso a riga di comando per bundle/build.
- `Tests/` verifica i contratti del core, dell'interfaccia utente, dei bundle e del packaging.

Il core deve rimanere utilizzabile senza l'applicazione grafica. Il testo della UI,
la presentazione dell'avanzamento e il cablaggio dei processi non devono essere necessari
per convalidare un manifest o eseguire un'operazione sicura sul file system.

## Invarianti di bundle e manifest

Gli archivi di bundle, le definizioni di prodotto, i manifest dei pacchetti e i manifest dell'installer
devono essere convalidati prima dell'estrazione o della sostituzione. I percorsi vengono convalidati rispetto
alla radice prevista; traversal, escape assoluti, contenuto estraneo inatteso e voci di pacchetto
ambigue devono fallire in modo sicuro (fail closed). Le operazioni ripetibili sul file system non devono
trasformare un'operazione parziale in un successo segnalato.

Le operazioni di installazione, riparazione e disinstallazione devono essere idempotenti laddove il contratto
pubblico lo promette. Sostituzione atomica, pulizia, comportamento di rollback e segnalazione degli errori
devono essere documentati a partire dall'implementazione del core e dai test.

## Integrazione con la piattaforma

L'integrazione dei percorsi su Windows e Unix sono implementazioni separate dietro l'interfaccia
del core. Gli aggiornamenti di `PATH`, la configurazione della shell, i permessi e il rilevamento
della piattaforma devono preservare le regole specifiche della piattaforma; non normalizzarli in
un'unica operazione non sicura sulle stringhe.

## Dettagli sul record di installazione e sul rollback

L'installazione viene predisposta per singolo componente e scrive un record di installazione che
traccia le radici dei componenti, i file di proprietà, l'identità del prodotto, l'impronta del manifest
e qualsiasi modifica a `PATH` del runtime. La riparazione richiede esattamente l'identità del pacchetto
dell'installer, la versione del prodotto, la piattaforma, l'architettura e l'impronta del manifest
descritte dal record. La disinstallazione rimuove solo i file registrati e le voci `PATH` di proprietà;
i file non di proprietà dell'installazione vengono preservati.

Le radici di destinazione non devono sovrapporsi al payload protetto dell'installer né tra loro,
e le destinazioni gestite e le relative directory antenate vengono verificate per la presenza di collegamenti.
La rilocazione convalida il record esistente, i record fratelli, la sicurezza della destinazione
e la proprietà prima di preparare lo spostamento. Gli errori precedenti al commit attivano il rollback;
gli errori di pulizia successivi al commit conservano i journal per un successivo tentativo di pulizia
senza segnalare come fallita l'installazione completata. `LoadRecordAsync` legge il record di installazione
e lo stato della transazione senza modificarli. Selezionare Ripristina installazione nella procedura guidata
oppure eseguire il comando Tool dell'installer `recover --record <path>` per ripristinare esplicitamente
una transazione in sospeso.

Gli installer formali attuali contengono componenti funzionali; documentazione ed esempi sono distribuiti tramite Resources. I manifest e i record legacy possono ancora contenere componenti ausiliari per la riparazione/disinstallazione, ma la procedura guidata grafica li esclude dalle nuove selezioni e rifiuta le selezioni che dipendono da componenti non disponibili. Registrare i componenti effettivamente installati anziché dedurli dall'albero sorgente corrente.

## Localizzazione e risorse di rilascio

I cataloghi sorgente della UI appartengono a questo modulo sotto `App/Resources/Localization/<culture>/`. L'installer incorpora questi cataloghi JSON nel proprio assembly applicativo. I nomi delle culture devono essere tag BCP 47 canonici qualificati. La selezione e il fallback all'inglese sono guidati dai cataloghi. Chiavi di risorsa, campi di protocollo, nomi di enum, opzioni di comando, percorsi, valori di versione e ID diagnostici sono identificatori tecnici e devono mantenere la propria grafia.

## Pagine dettagliate

- [Ciclo di vita e sicurezza dell'installer](lifecycle-and-safety.md)
- [Contratto di build e bundle dell'installer](build-and-bundle.md)
- [Procedura di convalida del rilascio](release-validation.md)

## Fonte di verità

Utilizzare `Core/`, `App/`, `Tool/`, i file di progetto, i test su bundle/manifest e gli
smoke test di packaging. Aggiornare questo documento ogni volta che cambiano layout degli archivi,
schema dei manifest, policy di sicurezza dei percorsi, comportamento di rollback, integrazione con la piattaforma,
ciclo di vita dell'installazione o localizzazione dell'installer.

- [Automazione dell'installer](automation.md)

- [Layout di rilascio e regole di pubblicazione](release-layout.md)

[Proprietà e ripristino delle associazioni di file](file-associations.md)

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
