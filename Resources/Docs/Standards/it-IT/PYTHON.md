# Standard di codice Python (provvisorio)

Ambito: [Sviluppo e contribuzione al progetto VeroScript](README.md).

Python segue i principi di struttura, commenti e spiegazione minima necessaria di [GENERAL.md](GENERAL.md). Poiché Python non dispone di parentesi graffe né di modificatori di accesso, la gerarchia corrispondente è espressa tramite l'ordine delle dichiarazioni nei moduli e nelle classi.

## Formattazione

- Usare una vera tabulazione (Tab) per ogni livello logico, con larghezza di visualizzazione predefinita di quattro colonne, seguendo le regole di indentazione di [GENERAL.md](GENERAL.md).
- [Il parser di Python espande i Tab su confini di otto colonne](https://docs.python.org/3/reference/lexical_analysis.html#indentation), indipendentemente dalla larghezza di visualizzazione dell'editor. Usare uniformemente i Tab per l'indentazione di livello dei blocchi; durante la migrazione preservare i confini originali dei blocchi senza sostituire meccanicamente in base alla larghezza visiva.
- Il corpo di ogni `class`, `def`, condizione, ciclo, `try` e context manager deve essere correttamente indentato; non usare istruzioni composte su una sola riga per comprimere la logica.
- Il corpo di rami come `if`, `for`, `while`, `try` deve usare un blocco indentato separato; Python non utilizza l'eccezione C++ della guardia `return` su riga singola.
- Quando si usa `match` per esprimere diramazioni in stile `switch`, includere sempre `case _` come ramo predefinito per gestire esplicitamente gli input sconosciuti o non supportati.
- Mantenere import condizionali o rami di versione nella stessa area logica del codice che controllano, senza spezzare un blocco semantico unitario.

## Layout di moduli e tipi

Ordine raccomandato nei moduli:

1. Docstring del modulo e import `__future__`;
2. Import di libreria standard, terze parti e progetto;
3. Costanti, alias di tipo e protocolli;
4. `Enum`;
5. `dataclass` o altri tipi di dati;
6. Altri tipi ausiliari;
7. Classi;
8. Funzioni di modulo e punto di ingresso CLI.

Ordine raccomandato nelle classi:

1. Costanti di classe e tipi a livello di classe;
2. Metodi richiesti da ereditarietà/protocolli;
3. `Enum`, tipi di dati, altri tipi e classi interni;
4. `__init__`, costruttori alternativi, metodi pubblici e proprietà;
5. Metodi helper protetti e privati;
6. Variabili di classe; lo stato di istanza va inizializzato centralmente in `__init__`, senza aggiungere attributi sparsi tra i metodi.

- Raggruppare le implementazioni di più classi base/protocolli nell'ordine della lista di ereditarietà; usare commenti accoppiati `#~ Begin <Name> Interface` / `#~ End <Name> Interface` quando utile, oppure brevi commenti più idiomatici in Python.
- Adottare le convenzioni di denominazione Python: `snake_case` per moduli/funzioni/variabili, `PascalCase` per classi, `UPPER_SNAKE_CASE` per costanti e trattino basso iniziale per l'implementazione interna.

## Commenti

- Usare le docstring per i contratti non ovvi di moduli, classi pubbliche e funzioni pubbliche.
- Usare `#` per brevi spiegazioni locali sul perché, senza ripetere ciò che nomi di variabili o funzioni già esprimono.
- Usare le annotazioni di tipo per descrivere input pubblici, output e strutture dati complesse; il livello di rigore potrà essere specificato separatamente in seguito.

## Da integrare

In seguito potranno essere aggiunte regole su eccezioni, I/O su file, percorsi, confini di sicurezza, framework di test, formattatore e controllo statico dei tipi.
