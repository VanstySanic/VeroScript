# Standard di sviluppo e contribuzione del progetto VeroScript

Questi standard sono pubblicamente leggibili e **si applicano esclusivamente allo sviluppo e ai contributi al progetto VeroScript**. Non costituiscono una specifica del linguaggio, un requisito d'uso dell'SDK né una condizione aggiuntiva della licenza MIT. Usare, integrare o modificare VeroScript in un altro progetto non richiede l'adozione di questo stile di codifica né l'indicazione del titolare dei diritti di questo progetto come detentore del copyright del proprio codice. Gli avvisi di copyright e licenza esistenti restano conservati secondo la [licenza MIT](../../../../LICENSE) e le licenze di terze parti applicabili.

Standards rimane nel repository sorgente ed è pubblicato come materiale per sviluppatori nella documentazione completa `All`. La documentazione utente `User`, la documentazione utente in Resources, nonché i pacchetti di rilascio Runtime, SDK, estensioni e i programmi di installazione non includono Standards.

Questo gruppo di documenti raccoglie gli **standard di codice e rilascio mantenuti manualmente** per questo progetto. Le regole di codice si applicano al codice sorgente proprietario e mantenuto manualmente nel repository, inclusi il core di VeroScript, gli strumenti, le estensioni di linguaggio e gli altri moduli nativi e applicativi; [PACKAGING.md](PACKAGING.md) si applica alle raccolte di rilascio ufficiali e alla loro accettazione.

L'unica fonte di manutenzione degli standard è `Resources/Docs/Standards/`. `zh-CN` è il testo autorevole per la definizione delle regole; le altre lingue sono traduzioni equivalenti e non devono aggiungere né modificare regole.
Gli standard seguono le decisioni esplicite del manutentore del progetto, anziché essere dedotti dal codice esistente, da convenzioni di terze parti o dal comportamento predefinito degli strumenti.
Le versioni precedenti degli standard restano nel controllo di versione per confronto; il codice nuovo o sostanzialmente modificato adotta solo gli standard attualmente confermati.

Gli standard sono in fase di sviluppo continuo: le regole già confermate vanno seguite direttamente; gli aspetti non ancora specificati non devono essere trasformati arbitrariamente in requisiti vincolanti. Quando si aggiungono nuove regole, vanno inserite nel file più vicino al linguaggio o all'argomento di pertinenza.

## Livelli dei requisiti

- **Obbligatorio**: il codice nuovo e quello sostanzialmente modificato devono conformarsi.
- **Raccomandato**: adottato per impostazione predefinita; eventuali scostamenti dovuti a limiti del linguaggio, compatibilità o leggibilità devono mantenere coerenza locale e spiegarne il motivo.
- **Secondo necessità**: da usare solo quando migliora la chiarezza strutturale, la manutenibilità o la comprensione da parte del chiamante; non deve produrre codice ripetitivo e meccanico.
- **Provvisorio**: valore predefinito attualmente raccomandato, che il manutentore può integrare o sostituire in qualsiasi momento.

## Indice

| File | Contenuto | Stato |
| --- | --- | --- |
| [GENERAL.md](GENERAL.md) | Struttura, commenti, interruzioni di riga e principi di modifica condivisi tra tutti i linguaggi | Stabilito |
| [CPP.md](CPP.md) | Formattazione C++, layout dei tipi, ordine dichiarazione/definizione, macro e switch | Confermato |
| [CSHARP.md](CSHARP.md) | Adattamento C# dei principi strutturali C++ e formattazione provvisoria | Provvisorio, revisionato |
| [PYTHON.md](PYTHON.md) | Layout di moduli, tipi e commenti Python | Provvisorio, revisionato |
| [WEB.md](WEB.md) | Layout di moduli e tipi TypeScript/JavaScript | Provvisorio, revisionato |
| [VEROSCRIPT.md](VEROSCRIPT.md) | Layout di sorgenti e tipi VeroScript | Provvisorio, revisionato |
| [PACKAGING.md](PACKAGING.md) | Packaging, artefatti condivisi, configurazioni di destinazione, accettazione e ricostruzione pulita | Adottato; layout e contratti statici implementati |

## Ambito e migrazione

- Le regole di codice si applicano al codice sorgente e ai commenti proprietari mantenuti manualmente nel repository; packaging e rilascio seguono [PACKAGING.md](PACKAGING.md).
- `ThirdParty/`, le directory generate, i file generati automaticamente e le fixture di input grezzo usate per testare i parser non sono soggetti a migrazione obbligatoria.
- I nuovi file devono rispettare integralmente lo standard corrispondente; quando si modificano file esistenti, dare priorità alla conformità del codice nuovo e correlato, senza riformattare estensivamente codice estraneo durante una modifica funzionale.
- I contratti validi di linguaggio, ABI, protocollo o build prevalgono sulle regole di formattazione. In caso di conflitto, preservare il contratto e documentare l'eccezione nello standard pertinente.

## Modalità di manutenzione

Le modifiche agli standard devono essere interventi documentali piccoli ed espliciti: indicare la regola, l'ambito di applicazione, gli esempi necessari e le eccezioni. Non promuovere automaticamente una scrittura occasionale di un singolo file storico a standard globale.

- Modificare prima il testo autorevole `zh-CN` e sincronizzare nella stessa modifica le traduzioni delle altre lingue registrate. Livello delle regole, ambito, eccezioni e stato «provvisorio» devono rimanere coerenti.
- Mantenere il contenuto nella lingua corrispondente in questa directory; rivedere gli esempi quando gli standard cambiano e non dedurre nuove regole dal codice esistente.
- Gli standard sono mantenuti in `Resources/Docs/Standards/<locale>`: `zh-CN` definisce le regole e le traduzioni delle lingue registrate restano equivalenti. Dopo le modifiche eseguire `python Resources/Tools/Packaging/veroscript_docs.py check` e `check-collection`. Gli standard confluiscono solo come materiale per sviluppatori in `All`, non in `User` né nei pacchetti di rilascio funzionali.
- Codice, API, campi di protocollo, comandi e le due righe SPDX non vanno tradotti; i commenti negli esempi di codice restano in inglese.
