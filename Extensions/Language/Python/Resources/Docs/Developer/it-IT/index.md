# Documentazione tecnica VeroScript Python

Questa directory documenta il gruppo del linguaggio Python per manutentori e
autori di binding. Descrive i contratti sorgente e binari; non è un tutorial
utente su Python. Sintassi Python, sintassi VeroScript, nomi API, nomi di
moduli, opzioni di comando, chiavi JSON e diagnostica rimangono esattamente come
scritti nei sorgenti.

## Responsabilità dei moduli

Il gruppo contiene cinque moduli:

- `VeroScriptPython` è l'adattatore CPython sull'ABI C Interop stabile. Gestisce
  sessioni, valori tipizzati, contenitori, pacchetti, callback, reflection,
  callable trattenuti, serializzazione e classi host basate su Python.
- `VeroScriptPythonAot` emette codice sorgente Python standalone o un pacchetto
  sorgente multi-file. L'output generato non carica la VM, la libreria condivisa
  Interop né l'estensione CPython.
- `VeroScriptPythonFrontend` analizza staticamente il sottoinsieme supportato
  delle dichiarazioni tipizzate di Python 3.11 senza importare o eseguire i
  moduli di input.
- `VeroScriptPythonBindGen` converte le dichiarazioni del frontend in metadati
  del Binding Catalog e riferimenti API per ciascun input.
- `VeroScriptPythonTranspiler` esegue il lowering del sottoinsieme Python
  tipizzato supportato verso VeroScript e valida il sorgente generato con il
  compilatore reale.

## Confine degli strumenti statici

Frontend, BindGen e Transpiler sono strumenti statici. Non devono importare,
eseguire o utilizzare effetti collaterali runtime di un modulo di input.
Funzionalità dinamiche non supportate, firme non tipizzate, semantica a
precisione arbitraria non preservabile, comportamento async, reflection ed
ereditarietà non supportata devono fallire esplicitamente anziché essere
approssimate.

La modalità progetto risolve l'intero grafo dei moduli fornito prima dell'output.
Layout relativo dei pacchetti, nomi di modulo, importazioni, source map,
riferimenti API e voci del manifest devono rimanere reciprocamente coerenti. Gli
output vengono preparati in staging e confermati con rollback best-effort; la
sostituzione non deve avvenire dopo un errore di parsing, lowering, risoluzione
delle importazioni o validazione finale del compilatore.

## Confine tra runtime e codice generato

L'adattatore CPython rilascia il GIL intorno al lavoro nativo dove
l'implementazione lo consente e lo riacquisisce per i callback Python. Le
restrizioni sul thread creatore, la proprietà dei callable trattenuti, la
rientranza dei callback e la sincronizzazione dello stato Python condiviso fanno
parte del contratto pubblico. Un callback worker non deve chiamare un'operazione
di sessione confinata al thread creatore.

Il runtime AOT standalone preserva la semantica VeroScript di interi,
contenitori, eccezioni, moduli e concorrenza solo per il sottoinsieme eseguibile
documentato. I worker generati utilizzano thread del sistema operativo, isolano
le variabili globali e i campi statici dello script e preservano l'identità dei
canali come meccanismo esplicito di condivisione sincronizzata.

## Dettagli su oggetti Python e artefatti

Gli oggetti runtime principali sono `Session`, `Value`, `Package`, gli handle
dei callable trattenuti, `HostParameter` e gli oggetti di registrazione di
classi/funzioni host. Una sessione deve essere chiusa esplicitamente sul proprio
thread creatore. I contenitori `Value` usano tipi di elemento espliciti in modo
che i contenitori vuoti e ristretti non dipendano dall'inferenza dei tipi
Python; l'iterazione e `keys()`/`values()`/`items()` restituiscono istantanee
proprietarie. I callback host e i callback di mutazione hanno regole separate
per eccezioni e threading, e lo stato posseduto dai callback deve fornire la
propria sincronizzazione.

Il bundle AOT contiene un manifest e file di runtime di compatibilità. La
sostituzione prepara prima i file in staging ed è consentita solo per una
directory regolare vuota o contenente un manifest Python AOT VeroScript
strutturalmente valido senza contenuti estranei; i file `__pycache__`
dell'interprete riconosciuti sono gli unici file extra generati tollerati. I
collegamenti finali e le junction di Windows vengono rifiutati; il percorso di
output può risultare brevemente assente durante il commit e in caso di errore
viene tentato il ripristino. Il programma generato sceglie l'interprete Python
dell'utente e non cerca né include un SDK Python.

## Packaging e versioning

Il wheel e la distribuzione sorgente devono trasportare estensione nativa,
libreria Interop, sorgenti Python, informazioni di tipo, libreria standard e
asset di localizzazione corrispondenti. `VeroScriptVersion.h` è la fonte
autorevole della versione semantica; i metadati del pacchetto e la versione
runtime importata devono concordare.

La modalità progetto del frontend emette un artefatto AST per input più un
manifest di progetto. La modalità progetto di BindGen emette un Binding Catalog
unificato, un riferimento API per input e `bindgen.manifest.json`. La modalità
progetto del transpiler preserva il layout relativo dei pacchetti, risolve le
importazioni relative al progetto fornite, emette source map e scrive
`transpile.manifest.json` solo dopo la validazione completa del grafo. Un errore
di importazione, un modulo duplicato, una dichiarazione ambigua o un controllo
finale fallito del compilatore deve lasciare intatto l'output precedente.

## Pagine di approfondimento

- [Runtime e strumenti statici Python](runtime-and-tools.md)
- [Python AOT e packaging](aot-and-packaging.md)
- [Toolchain e contratto dei pacchetti Python](toolchain-and-packaging.md)

## Fonte di verità

Utilizza i pacchetti sorgente Python, il codice dell'adattatore nativo, l'AST
del frontend, i test del generatore e del transpiler, i file CMake, i metadati
dei pacchetti e gli strumenti di validazione della distribuzione come fonte di
verità. Aggiorna questo documento ogni volta che cambiano sottoinsiemi
supportati, regole di threading, artefatti generati, layout dei pacchetti o
mappatura ABI.

[Python su Android e iOS](mobile.md)

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
