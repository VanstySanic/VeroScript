# Python AOT e packaging

## Emitter standalone

`VeroScriptPythonAot` emette un modulo Python leggibile che contiene il proprio
piccolo runtime di compatibilità e non carica la VM VeroScript, la libreria
Interop né l'estensione CPython. Il wrapper di controllo può individuare una CLI
fornita dall'utente a partire da un percorso eseguibile, dalla radice dell'SDK,
da una directory `bin`, da variabili d'ambiente o da `PATH`.

Le chiamate SDK con `FCodegenOptions` trasportano le definizioni delle
annotazioni da `Bindings` nella fase di elaborazione, incluse le policy sui nomi
`CaseSensitive`. I metadati di sole annotazioni non aggiungono alcuna dipendenza
runtime; funzioni e tipi host a runtime non sono supportati.

## Contratto dei bundle

La modalità bundle scrive `__main__.py`, `__init__.py`, `_veroscript_runtime.py`,
`_veroscript_program.py` e `python-aot.manifest.json`. L'intero grafo delle
importazioni viene verificato come un unico programma. I file vengono preparati
in staging prima della sostituzione, consentita solo per una directory regolare
vuota o contenente un manifest VeroScript strutturalmente valido senza contenuti
estranei; i file `__pycache__` dell'interprete riconosciuti sono tollerati come
contenuto generato.

I collegamenti simbolici finali e le junction di Windows vengono rifiutati.
Durante il commit la vecchia directory viene spostata da parte, quindi il
percorso di output può risultare brevemente assente. Un commit fallito tenta di
ripristinarla.

## Contratto di distribuzione

Il wheel e la distribuzione sorgente trasportano l'estensione nativa con
versione corrispondente, la libreria Interop, i sorgenti Python, le informazioni
di tipo, la libreria standard e i cataloghi di localizzazione.
`VeroScriptVersion.h`, i metadati del pacchetto e la versione runtime importata
devono concordare. La validazione del rilascio verifica la matrice CPython e di
piattaforme supportata, la superficie dei tipi del pacchetto installato e la
ricompilazione dalla distribuzione sorgente.

Il runtime standalone Python mappa i casi di dominio/overflow matematico ai risultati in virgola mobile del Core anziché lasciar trapelare `ValueError`/`OverflowError` di Python: i logaritmi di zero producono infinito negativo, l'overflow di potenza preserva il caso del segno per esponente intero dispari e floor/ceil/trunc preservano lo zero con segno. Il testo NaN generato da Python e C# segue la piattaforma di destinazione, inclusa la grafia Darwin. Mantieni questi dettagli dell'emitter nelle regressioni di backend; i controlli pubblici sui risultati finiti appartengono a [Math](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/math.md#floating-results).

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/aot-and-packaging.md) · [de-DE](../de-DE/aot-and-packaging.md) · [es-ES](../es-ES/aot-and-packaging.md) · [fr-FR](../fr-FR/aot-and-packaging.md) · [it-IT](aot-and-packaging.md) · [ja-JP](../ja-JP/aot-and-packaging.md) · [ko-KR](../ko-KR/aot-and-packaging.md) · [pt-BR](../pt-BR/aot-and-packaging.md) · [ru-RU](../ru-RU/aot-and-packaging.md) · [zh-CN](../zh-CN/aot-and-packaging.md) · [zh-TW](../zh-TW/aot-and-packaging.md)
