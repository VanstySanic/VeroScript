# Diagnostiche ed errori

I problemi in VeroScript rientrano generalmente nelle diagnostiche di compilazione e negli errori a runtime. Le diagnostiche di compilazione devono essere risolte prima dell'esecuzione; gli errori a runtime si verificano solo quando viene eseguito il percorso interessato.

## Diagnostiche di compilazione

La compilazione verifica la struttura lessicale e sintattica, la ricerca dei nomi, le conversioni, gli overload, i vincoli generici, l'implementazione delle interfacce, la visibilità dei moduli e le regole di dichiarazione. Usa `--check` per compilare senza eseguire lo script:

```powershell
veroscript --check script.vs
```

La modalità di verifica non chiama `main`, risultando adatta per controlli in salvataggio nell'editor, validazione CI e verifica pre-pacchettizzazione. Le diagnostiche includono file, riga e colonna, mostrano nomi sorgente puliti (preservando firme di overload, scope, argomenti generici e livelli di riferimento/`const` senza marcatori interni di linkage) e individuano separatori di accesso `.` / `::` non validi. Una singola causa radice può produrre diverse diagnostiche correlate, quindi risolvi sempre prima l'errore iniziale.

## Errori a runtime

Gli errori a runtime possono derivare da:

- un indice fuori intervallo su array, stringa o contenitore;
- un'istruzione `assert` la cui condizione è `false`;
- un tentativo di chiamare un delegato non associato o eseguire un'altra operazione a runtime non valida;
- un'operazione fallita su file, directory o directory di lavoro;
- un'operazione non valida su un canale chiuso;
- limiti di profondità di ricorsione, operazioni sui tipi o binding host.

Un errore a runtime termina l'esecuzione corrente o viene segnalato tramite il risultato di esecuzione e lo stream di errore dell'host. Un host integrato dovrebbe ispezionare `FRunResult` e preservare il testo dell'errore e le posizioni diagnostiche quando necessario.

L'esecuzione VM, mista e JIT utilizza le stesse diagnostiche del linguaggio. Quando un kernel JIT segnala un errore aritmetico o di conversione, il runtime lo rimappa alla migliore posizione sorgente disponibile e conserva eventuali diagnostiche helper più specifiche. Gli host dovrebbero utilizzare la diagnostica strutturata e la relativa posizione anziché confrontare il testo localizzato visualizzato.

## Eccezioni degli script

`throw` solleva un valore script che può propagarsi attraverso le chiamate ed essere gestito da `try`/`catch`. Un gestore tipizzato o `catch (...)` può gestire le eccezioni degli script, ma non può intercettare guasti del motore/runtime, inclusa una `assert` fallita. Un blocco `finally` viene comunque eseguito durante la propagazione di entrambi i tipi di errore. Consulta [Flusso di controllo](../language-basics/control-flow.md#exceptions) per la sintassi completa e le regole di corrispondenza.

## Lingua e output

Lo strumento a riga di comando può selezionare la lingua delle diagnostiche:

```powershell
veroscript --lang en --check script.vs
```

Anche `VERO_LANG` può selezionare la lingua predefinita. Lo standard output dello script e lo stream di errore delle diagnostiche sono stream separati e devono rimanere separati in un'integrazione host.

## Ordine di indagine

Le pagine di riferimento devono chiarire innanzitutto dichiarazioni, scope, tipi e visibilità dei moduli. Per un errore effettivo, usa `--check` per eliminare i problemi di compilazione, riproduci gli errori a runtime con un input minimale e quindi ispeziona i permessi dell'host, i percorsi di importazione e i percorsi di ricerca della libreria standard.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-reference/diagnostics.md) · [de-DE](../../de-DE/language-reference/diagnostics.md) · [es-ES](../../es-ES/language-reference/diagnostics.md) · [fr-FR](../../fr-FR/language-reference/diagnostics.md) · [it-IT](diagnostics.md) · [ja-JP](../../ja-JP/language-reference/diagnostics.md) · [ko-KR](../../ko-KR/language-reference/diagnostics.md) · [pt-BR](../../pt-BR/language-reference/diagnostics.md) · [ru-RU](../../ru-RU/language-reference/diagnostics.md) · [zh-CN](../../zh-CN/language-reference/diagnostics.md) · [zh-TW](../../zh-TW/language-reference/diagnostics.md)
