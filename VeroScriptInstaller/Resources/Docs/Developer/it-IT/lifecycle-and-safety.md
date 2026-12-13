# Ciclo di vita e sicurezza dell'installer

## Componenti e staging

`Core/` gestisce la convalida dei manifest, gli archivi di bundle, i metadati dei pacchetti, la sicurezza dei percorsi,
le informazioni di piattaforma, i tentativi ripetuti e il motore di installazione. `App/` gestisce l'host grafico
e l'avanzamento localizzato. `Tool/` gestisce i punti di ingresso per bundle/build. Il core è
utilizzabile senza l'applicazione grafica.

L'installazione prepara (staging) ogni componente selezionato, verifica i file copiati, scrive un
record di installazione ed esegue il commit della transizione. Il record traccia l'identità del prodotto,
le radici dei componenti, i file di proprietà, l'impronta del manifest e la modifica a `PATH` del runtime.

Prima che `PATH` o le directory attive dei componenti vengano modificati, il motore scrive un
journal transazionale atomico accanto a ogni radice di componente interessata e mantiene un
lock transazionale esclusivo per directory padre.

`LoadRecordAsync` legge il record di installazione e lo stato della transazione senza modificarli. Selezionare Ripristina installazione nella procedura guidata oppure eseguire il comando Tool dell'installer `recover --record <path>` per ripristinare esplicitamente una transazione in sospeso. Un lock esclusivo protegge ogni directory padre dei componenti interessati. Anche le modifiche a `PATH` su Windows condividono un lock per utente. Il ripristino ricontrolla il journal selezionato sotto i lock. Il rollback rimuove una destinazione attiva solo quando il relativo marcatore appartiene a quella transazione. Il rollback di `PATH` su Windows confronta il testo grezzo e il tipo di registro e richiede una scrittura registrata. Il ripristino preserva modifiche successive e valori la cui scrittura non può essere confermata. Il marcatore di commit durevole governa la pulizia e viene rimosso per ultimo.

L'installazione controlla sia le radici di destinazione selezionate sia, quando fornito,
la radice contenente `ExistingInstallRecordPath` prima di caricare il vecchio record.
Ciò gestisce anche il nuovo tentativo di una rilocazione interrotta con una nuova destinazione
diversa. Gli stati della transazione sono `prepared`, `committed` e `rolledback`;
i journal terminali sono marcatori di pulizia e non devono rieseguire precedenti modifiche a `PATH`.

## Confini di sicurezza

Le radici di destinazione non possono sovrapporsi al payload protetto né tra loro. Le destinazioni
gestite e le directory antenate vengono verificate per la presenza di collegamenti. I percorsi relativi vengono risolti
sotto la radice prevista; traversal, escape assoluti, voci estranee e
proprietà ambigua falliscono in modo sicuro (fail closed). Le operazioni ripetute sul file system non devono trasformare
un'operazione parziale in un successo.

## Riparazione, rilocazione e disinstallazione

L'installer confronta i file utente copiati con gli originali dopo aver spostato il vecchio albero e nuovamente prima del commit durevole. Una differenza interrompe l'operazione e il ripristino conserva gli originali più recenti. La pulizia successiva al commit rimuove solo i file coperti dal vecchio record di installazione. Conserva gli originali non gestiti nel backup fratello e ne segnala il percorso, poiché un programma esterno potrebbe ancora scrivere tramite un handle aperto. La precedente registrazione in App installate mantiene il proprio marcatore di proprietà fino al commit in modo che il rollback possa ripristinarne i campi gestiti.

La riparazione richiede la stessa versione del prodotto, piattaforma, architettura e impronta del manifest
registrate dall'installazione. La rilocazione convalida i record esistenti e fratelli,
la proprietà, la sicurezza della destinazione e i percorsi in staging prima dello spostamento.
La disinstallazione prepara prima tutti i file non di proprietà, quindi rimuove la voce `PATH` di proprietà ed
esegue il commit di ogni componente come un'unica transazione ripristinabile. Rimuove solo i file registrati
e le voci `PATH` di proprietà e preserva i file non di proprietà. Gli errori precedenti al
marcatore di commit durevole attivano il rollback; un rollback fallito conserva il proprio journal
e i backup per un successivo tentativo di ripristino. Dopo il commit durevole, eventuali errori di pulizia
di backup o journal non segnalano come fallita l'installazione riuscita.

Non eliminare manualmente journal transazionali, directory di staging o backup mentre
un'operazione è attiva o in attesa di ripristino. Riaprire la stessa operazione di prodotto
utilizzando il record/radice originale. Se il ripristino fallisce ancora, conservare tali file e
ispezionare l'errore di file system/`PATH` segnalato prima di riprovare.

## Sicurezza del profilo shell Unix (`INSTALL-01`)

Su Linux e macOS, gli aggiornamenti di `PATH` nel profilo shell applicano i seguenti contratti transazionali:

- **Lock sul percorso reale canonico**: I percorsi dei profili vengono canonicalizzati attraverso i collegamenti simbolici (ad esempio `/var` -> `/private/var` su macOS) prima di acquisire il lock per profilo e scrivere, evitando lock divisi o escape tramite collegamenti simbolici.
- **Log persistenti delle operazioni**: La diagnostica delle modifiche al profilo e del ripristino viene salvata nei log persistenti dell'installer anziché rimanere solo nell'output transitorio della console.
- **Preservazione delle modifiche esterne**: Gli aggiornamenti rileggono e integrano le modifiche esterne effettuate al di fuori del blocco gestito dall'installer invece di sovrascrivere le personalizzazioni dell'utente.
- **Ripristino in disinstallazione anche dopo cambi di `$SHELL`**: La disinstallazione individua e ripristina l'esatto percorso del profilo registrato al momento dell'installazione anziché affidarsi esclusivamente allo `$SHELL` corrente, rimuovendo solo il blocco `PATH` di proprietà dell'installer anche se l'utente ha cambiato shell.

## Copertura di regressione

La suite di test copre installazione, aggiornamento, rilocazione, rimozione di componenti opzionali,
riparazione e disinstallazione, incluse la preservazione dei file utente e la proprietà di `PATH`.
I casi di ripristino includono la riconciliazione di journal multi-genitore, i journal terminali
obsoleti, il caricamento del record prima dell'avvio dell'operazione GUI e la rilocazione
ritentata attraverso la vecchia radice del record. Seguire la
[procedura di convalida del rilascio](release-validation.md) per convalidare il candidato,
registrarne i risultati e distinguere i test del motore dai test GUI manuali.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/lifecycle-and-safety.md) · [de-DE](../de-DE/lifecycle-and-safety.md) · [es-ES](../es-ES/lifecycle-and-safety.md) · [fr-FR](../fr-FR/lifecycle-and-safety.md) · [it-IT](lifecycle-and-safety.md) · [ja-JP](../ja-JP/lifecycle-and-safety.md) · [ko-KR](../ko-KR/lifecycle-and-safety.md) · [pt-BR](../pt-BR/lifecycle-and-safety.md) · [ru-RU](../ru-RU/lifecycle-and-safety.md) · [zh-CN](../zh-CN/lifecycle-and-safety.md) · [zh-TW](../zh-TW/lifecycle-and-safety.md)
