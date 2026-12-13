# Standard di codice VeroScript (provvisorio)

Ambito: [Sviluppo e contribuzione al progetto VeroScript](README.md).

Layout dei tipi e suddivisione in blocchi logici in VeroScript fanno riferimento a [CPP.md](CPP.md). Questo file definisce solo le convenzioni VeroScript già determinabili oggi; i dettagli specifici del linguaggio o del formattatore verranno integrati in seguito.

## Formattazione

- `else`, `else if`, `catch`, `finally` e il `while` finale di `do…while` iniziano su una nuova riga secondo le regole di [GENERAL.md](GENERAL.md); anche la parentesi graffa di apertura del blocco sta su una nuova riga allineata alla clausola.
- Usare una vera tabulazione (Tab) per ogni livello logico, con larghezza di visualizzazione predefinita di quattro colonne, seguendo le regole di indentazione di [GENERAL.md](GENERAL.md).
- Ogni livello di annidamento di namespace, tipo, metodo, condizione, ciclo e ambito locale aumenta l'indentazione di un livello.
- La parentesi graffa di apertura sta da sola su una riga; la parentesi graffa di chiusura è allineata alla dichiarazione o all'istruzione di controllo corrispondente.
- Condizioni e cicli con corpo eseguibile usano parentesi graffe. L'unica eccezione è una clausola di guardia su riga singola il cui corpo è una sola istruzione `return` diretta, senza catene `else`, logging, pulizia o altre istruzioni.
- Ogni `switch` deve avere `default`. Il contenuto ordinario di ogni `case` e `default` va racchiuso in uno scope indipendente tra parentesi graffe; il blocco può essere omesso solo se il ramo contiene unicamente un `return` diretto che termina il metodo corrente senza altre istruzioni.
- Un `fallthrough;` esplicito deve essere l'ultima istruzione diretta sotto l'etichetta, collocata dopo la parentesi graffa del blocco del ramo e mai annidata dentro blocchi, condizioni o cicli. Ciò rispetta il vincolo del linguaggio; il resto del corpo resta nello scope indipendente.
- Le dichiarazioni di tipo `class`, `struct`, `interface` ed `enum` terminano con punto e virgola.

## Layout dei tipi

Disporre il contenuto del tipo nel seguente ordine:

1. Relazioni tra tipi e alias;
2. Sezioni `public`, `protected`, `private`, in questo ordine;
3. Metodi ereditati all'interno di ciascuna sezione;
4. Tipi interni nell'ordine `enum` → `struct` → altri tipi → `class`;
5. Metodi propri del tipo;
6. Variabili membro.

- Organizzare i metodi ereditati o di interfaccia nell'ordine di ereditarietà delle classi base o delle interfacce; usare i marcatori accoppiati `//~ Begin <Name> Interface` / `//~ End <Name> Interface` quando utile.
- Più tipi di livello superiore nello stesso file, in assenza di vincoli di dipendenza da tipo completo, seguono anch'essi l'ordine `enum` → `struct` → altri → `class`.
- Questo standard non prescrive attualmente dichiarazioni anticipate in VeroScript, poiché il supporto nativo della sintassi del linguaggio non è ancora confermato. Non introdurre dichiarazioni anticipate in VeroScript solo perché previste dallo standard C++; verranno integrate separatamente una volta confermata la sintassi.

## Denominazione e commenti

- Tipi e interfacce usano PascalCase; funzioni, campi, parametri e variabili locali usano lowerCamelCase.
- I commenti seguono [GENERAL.md](GENERAL.md): spiegare caratteristiche del linguaggio, vincoli, proprietà delle risorse o scopo degli esempi senza ripetere il significato superficiale del codice.
- I nomi pubblici della libreria standard e dei binding host fanno parte della superficie di compatibilità; ogni rinomina va valutata separatamente.

## Lunghezza e indici

Lunghezze di raccolte, indici lineari, inizio e conteggio di slice e capacità usano `int64`. Chiavi di map e ID di task mantengono il tipo dichiarato; passare i conteggi a 64 bit non deve ampliare implicitamente i tipi di API non correlate. Prima di convertire verso `size_t` nativo o indici backend più stretti, verificare segno e intervallo. Quando serve `int`, usare una conversione restrittiva con controllo di intervallo e preservare i limiti di allocazione e i valori sentinella pubblici di assenza risultato. Quando questi contratti cambiano, aggiornare in sincrono dichiarazioni della libreria standard, documentazione e test di regressione.

## Da integrare

In seguito potranno essere aggiunte regole su ordine degli import, convenzioni del namespace standard, eccezioni, riferimenti, concorrenza, comportamento del formattatore e pubblicazione degli esempi.
