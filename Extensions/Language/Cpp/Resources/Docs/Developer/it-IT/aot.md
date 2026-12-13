# Generatore AOT C++

`VeroScriptCppAot` emette codice C++ a partire da un programma VeroScript verificato in compilazione. L'API pubblica supporta stringhe sorgente, file, programmi, una singola stringa sorgente generata e risultati `FCppAotSourceBundle` contenenti file relativi e un manifest JSON.

## Invariante del bundle

Il bundle generato utilizza intenzionalmente un'unica unità di traduzione C++ più frammenti `.inl` generati. Suddividere l'output testuale in moduli collegati indipendentemente modificherebbe l'istanziazione dei template, il linkage interno e l'ordine di inizializzazione globale. Il layout del bundle è quindi un contratto di output, non una scelta opzionale di formattazione.

## Idoneità e supporto runtime

Il generatore valida il modulo di ingresso e accetta solo le forme supportate di `main`: `void main()`, `int main()` o le corrispondenti varianti con `string[] args`. Emette supporto di compatibilità solo per le funzionalità utilizzate dal programma, inclusi valori, contenitori, canali e task worker. Le variabili globali e i campi statici dei worker AOT sono isolati per thread nativo; i canali rappresentano la capacità esplicita di condivisione sincronizzata.

Sono supportati gli entry point di task identificati da stringa, le operazioni cooperative `std::concurrent::cancel_task()` / `std::concurrent::cancel_requested()` e le operazioni su filesystem `std::filesystem::is_file()`, `std::filesystem::is_directory()` e `std::filesystem::remove_dir()`. Gli entry point di task callable e la reflection eseguibile `field_info<T>` / `method_info<T>` vengono rifiutati con una diagnostica AOT.

Il generatore deve rifiutare un programma quando il lowering altererebbe la semantica di VeroScript per numeri, proprietà, eccezioni, distruzione, moduli o concorrenza. Non deve restituire codice sorgente parziale dopo un errore di compilazione, controllo di idoneità, passaggio di lowering o scrittura dell'output.

L'`array<bool>` generato utilizza uno slot booleano indirizzabile per elemento in modo che l'indicizzazione e gli argomenti per riferimento possano fornire un vero `bool&`. Lo storage degli elementi non è bit-packed e utilizza più memoria di `std::vector<bool>` a parità di capacità.

## Manutenzione

L'header pubblico del generatore, l'implementazione del generatore, i test sui sorgenti generati, i test sui bundle e il percorso di validazione dei file generati sono autorevoli. Ogni nuovo helper di runtime deve essere aggiunto solo quando un test dimostra il corrispondente comportamento di VeroScript e l'helper rimane autonomo all'interno del bundle generato.

Vedere [C++ AOT — Template pair definiti dall'utente](../../User/it-IT/aot.md#cleanup-container-operations).

Mantenere la conversione decimale autonoma allineata con `Shared/Private/VeroScriptFloatParsing.h`. `VeroScriptFloatParsingSource.h` del generatore, `MakeRuntimeSupport` e `VsFloatParsingDetail` generato costituiscono il percorso di output autonomo. Quando si sposta l'input condiviso, aggiornare insieme il percorso di lettura CMake e la dipendenza di configurazione; i consumer generati non devono richiedere un header privato dell'albero sorgente. Validare l'arrotondamento alla larghezza del target autonomo e il comportamento di locale/intervallo separatamente dall'esecuzione Core AOT.

<a id="standalone-file-paths"></a>

La funzione generata `VsPathFromUtf8` rimane autonoma. Su Windows entrambi i rami `char8_t` e C++17 `u8path` costruiscono un percorso, convertono i separatori in forma nativa e aggiungono un prefisso esteso solo ai percorsi assoluti di almeno 248 unità UTF-16 native. I percorsi UNC completi usano la forma estesa UNC; un prefisso esteso già presente viene mantenuto e i percorsi relativi non vengono resi assoluti. Mantenere il rifiuto dei caratteri NUL incorporati prima della conversione. Aggiornare insieme la generazione dell'I/O su file e la copertura di regressione per percorsi Unicode, percorsi assoluti/UNC lunghi, percorsi relativi ed entrambi i rami dello standard di linguaggio; non richiedere un header sorgente privato nei consumer emessi.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
