# Standard di codice TypeScript e JavaScript (provvisorio)

Ambito: [Sviluppo e contribuzione al progetto VeroScript](README.md).

TypeScript/JavaScript seguono i principi di suddivisione in blocchi, commenti e spiegazione minima necessaria di [GENERAL.md](GENERAL.md). Le regole di interruzione di riga delle clausole indicate di seguito sono obbligatorie; per il resto del layout delle parentesi graffe si segue temporaneamente lo stile già presente nel modulo.

## Regole provvisorie attuali

- `else`, `else if`, `catch`, `finally` e il `while` finale di `do…while` iniziano su una nuova riga secondo le regole di [GENERAL.md](GENERAL.md); anche la parentesi graffa di apertura del blocco sta su una nuova riga allineata alla clausola.
- Usare una vera tabulazione (Tab) per ogni livello logico, con larghezza di visualizzazione predefinita di quattro colonne, seguendo le regole di indentazione di [GENERAL.md](GENERAL.md).
- Suddividere tipi, funzioni, condizioni, cicli e `switch` in blocchi semantici, evitando compressioni inutili su una sola riga.
- Ogni `switch` deve includere `default`. I controlli di esaustività di TypeScript possono essere inseriti in `default`, ma non si deve omettere `default` in virtù del controllo statico; il ramo deve gestire esplicitamente i valori sconosciuti.
- Il corpo di ogni etichetta `case` e `default` usa uno scope indipendente tra parentesi graffe senza dipendere dal fallthrough implicito. Se la condivisione della logica è intenzionale, spiegarla con un commento adiacente. L'unica eccezione è un'etichetta il cui unico percorso di esecuzione sia un `return` diretto che termina la funzione corrente, senza altre istruzioni.
- Tutti i rami di controllo devono usare parentesi graffe. L'unica eccezione è una clausola di guardia su riga singola il cui corpo è una sola istruzione `return` o `return <espressione>` diretta, senza catene `else`, logging, pulizia o altre istruzioni.
- Nell'ambito di modulo TypeScript, ordinare i tipi secondo `enum` → `interface` → `type`/altri alias di tipo → `class`; interfacce generiche e classi generiche appartengono alle rispettive categorie. In JavaScript, in assenza di dichiarazioni di tipo corrispondenti, mantenere un ordine altrettanto chiaro basato su esportazioni e dipendenze.
- Il contenuto delle classi segue l'ordine generale di C++: alias/costanti correlate, ereditarietà o implementazioni di interfacce, tipi interni, metodi, campi; collocare i campi alla fine della rispettiva area di visibilità semantica.
- Quando utile per implementazioni di più interfacce o blocchi adattatore, usare i commenti accoppiati `//~ Begin <Name> Interface` / `//~ End <Name> Interface`.
- Tipi esportati, interfacce e classi usano PascalCase; funzioni, campi, parametri e variabili locali usano camelCase; i campi di protocolli esterni mantengono il nome del contratto.
- Dati esposti pubblicamente, errori e semantica di rilascio delle risorse devono essere espressi tramite tipi o commenti essenziali.

## Da integrare

In seguito verranno definiti stile delle parentesi graffe, virgolette/punti e virgola/virgole finali, `readonly`, cancellazione asincrona, ciclo di vita delle risorse Wasm e requisiti di controllo dei tipi.
