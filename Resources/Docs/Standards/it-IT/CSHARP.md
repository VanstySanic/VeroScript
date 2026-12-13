# Standard di codice C# (provvisorio)

Ambito: [Sviluppo e contribuzione al progetto VeroScript](README.md).

C# segue i principi generali di [GENERAL.md](GENERAL.md) e adotta l'impostazione strutturale «prima relazioni, poi tipi, quindi metodi, infine dati» di [CPP.md](CPP.md); per le parti che non trovano corrispondenza diretta nella sintassi C#, fa fede questo documento.

## Formattazione

- `else`, `else if`, `catch`, `finally` e il `while` finale di `do…while` iniziano su una nuova riga secondo le regole di [GENERAL.md](GENERAL.md); anche la parentesi graffa di apertura del blocco sta su una nuova riga allineata alla clausola.
- Usare una vera tabulazione (Tab) per ogni livello logico, con larghezza di visualizzazione predefinita di quattro colonne, seguendo le regole di indentazione di [GENERAL.md](GENERAL.md).
- Tipi, metodi, proprietà, rami di controllo e `switch` con corpo a blocco usano lo stesso stile di parentesi graffe Allman di C++.
- Membri, funzioni di accesso a proprietà e mappature locali costituiti da una sola espressione diretta e leggibile possono usare corpi espressione `=>`; i corpi espressione non devono nascondere logica multipasso, gestione di risorse, logging o flusso di controllo complesso. In presenza di logica multipasso usare un blocco Allman.
- Tutti i costrutti `if`, `else`, cicli, `using`, `lock`, `try`, `catch` e `finally` con un corpo eseguibile usano parentesi graffe.
- L'unica eccezione è una clausola di guardia su riga singola il cui corpo è una sola istruzione `return` o `return <espressione>` diretta; tale eccezione non va combinata con catene `else`, logging, pulizia o altre istruzioni. `break`, `continue`, `throw` e tutti gli altri rami usano sempre le parentesi graffe.
- Ogni istruzione `switch` deve avere `default`. Le espressioni `switch` devono gestire in modo completo l'input: quando il compilatore non può dimostrare l'esaustività dei pattern precedenti, è obbligatorio un braccio di fallback `_`; se i pattern precedenti sono già esaustivi (e aggiungere `_` sarebbe irraggiungibile), non forzarne l'aggiunta per formalità. La gestione dei valori sconosciuti deve essere esplicita, senza affidarsi a errori runtime poco chiari.
- Il corpo di ogni etichetta `case` e `default` usa uno scope indipendente tra parentesi graffe, senza dipendere dal fallthrough implicito. Se la condivisione della logica è intenzionale, spiegarla con un commento adiacente. L'unica eccezione è un'etichetta il cui unico percorso di esecuzione sia un `return` o `return <espressione>` diretto che termina il metodo corrente, senza logging, pulizia, dichiarazioni locali, condizioni o altre istruzioni.
- Le direttive del preprocessore come `#if` restano allo stesso livello logico del codice racchiuso, senza introdurre un livello di indentazione aggiuntivo.

## Layout dei tipi

Si raccomanda di organizzare i tipi nell'ordine seguente:

1. Gli attributi restano immediatamente adiacenti al loro target; la lista di classe base e interfacce resta adiacente alla dichiarazione del tipo;
2. I membri con modificatori di accesso seguono l'ordine generale `public` → `protected internal` → `protected` → `internal` → `private protected` → `private`, mantenendo preferibilmente una sola sezione contigua per livello di accessibilità;
3. In ciascuna sezione, collocare prima `override` e implementazioni di interfacce; le implementazioni esplicite di interfaccia non hanno modificatore di accesso e vanno poste all'inizio del rispettivo blocco nell'ordine di ereditarietà delle interfacce;
4. Poi i tipi annidati nell'ordine `enum` → `struct`/`record struct` → altri tipi → `class`/`record`;
5. Quindi i membri del tipo: costruttori, metodi, proprietà, eventi;
6. Infine i campi. I campi non devono essere intercalati tra metodi, proprietà o tipi annidati.

- Raggruppare le implementazioni esplicite per interfaccia; con più membri o quando l'identificazione non è immediata, usare i commenti accoppiati `//~ Begin <Name> Interface` e `//~ End <Name> Interface`.
- Non mescolare i blocchi di implementazione di interfacce, classe base e tipo corrente.
- Nei file di implementazione più lunghi, mantenere tracciabile l'ordine rispetto alle dichiarazioni; tipi helper locali o metodi helper statici privati possono stare nella posizione più leggibile.
- `file` si applica solo ai tipi di livello superiore locali al file e non è una sezione di accesso dei membri; non partecipa all'ordinamento dei membri sopra descritto. Classi generiche e struct generiche si ordinano rispettivamente sotto `class` e `struct`, non genericamente sotto «altri tipi».

## Commenti e denominazione

- Commentare tipi, metodi, proprietà e campi solo quando il chiamante deve conoscere semantica, proprietà delle risorse, threading, eccezioni o vincoli di protocollo.
- Usare commenti di documentazione XML per contratti non ovvi delle API pubbliche; usare `//` per brevi note interne.
- Mantenere le convenzioni .NET esistenti: PascalCase per tipi/membri, camelCase per parametri e variabili locali, `_camelCase` per campi privati.
- I campi di ABI nativa, JSON e protocollo mantengono il nome del contratto esterno senza compromettere la compatibilità per coerenza interna.

## Da integrare

In seguito potranno essere aggiunte regole specifiche su nullable, async/cancellazione, rilascio delle risorse, ViewModel Avalonia, test e analyzer.
