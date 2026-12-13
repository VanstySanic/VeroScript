# Standard generali di codice

Ambito: [Sviluppo e contribuzione al progetto VeroScript](README.md).

Questo file raccoglie solo le regole condivise da tutti i linguaggi. Indentazione specifica del linguaggio, parentesi graffe, layout dei tipi e dettagli sintattici fanno riferimento ai rispettivi standard.

## Struttura e gerarchia

- Suddividere il codice in blocchi per responsabilità; ogni blocco esprime un singolo concetto facilmente nominabile, ad esempio interfacce ereditate, tipi interni, metodi pubblici, helper privati o dati membro.
- Separare i blocchi con una riga vuota. Non usare righe vuote consecutive, lunghe linee separatrici o intestazioni di regione prive di significato al posto di una struttura chiara.
- Ambiti annidati, namespace, tipi, metodi, condizioni e cicli devono riflettere la gerarchia reale; non sacrificare la chiarezza strutturale per comprimere il numero di righe.
- Se una regola non è definita, scegliere lo stile coerente già presente più vicino al codice interessato, evitando di introdurre un nuovo stile in una singola modifica.

## Indentazione

- Sorgenti proprietari mantenuti manualmente, test, esempi e script di build/strumenti usano uniformemente una vera tabulazione (Tab) per ogni livello logico, con larghezza di visualizzazione predefinita di quattro colonne; non usare soli spazi per l'indentazione di livello.
- Il Tab esprime il livello logico; quando le righe di continuazione richiedono allineamento di colonna, è possibile usare spazi di allineamento dove consentito dalla sintassi del linguaggio, senza mescolarli all'indentazione di livello dei blocchi.
- I requisiti sintattici del linguaggio o del formato di file hanno la precedenza. [L'indentazione gerarchica di YAML deve usare spazi](https://yaml.org/spec/1.2.2/#61-indentation-spaces), costituendo un'eccezione esplicita a questa regola; per le regole di parsing di Python vedere [PYTHON.md](PYTHON.md).
- Preservare la struttura del documento Markdown e indentare l'interno dei blocchi di codice secondo lo standard del rispettivo linguaggio. Non convertire meccanicamente stringhe, input di test, testi originali di terze parti o output generati; regolare il formato dei sorgenti generati tramite il relativo template quando necessario.

## Fine riga dei file

- I file di testo proprietari di questo repository usano uniformemente LF (`\n`), inclusi sorgenti, codice di test, esempi, documentazione, configurazioni e script di build/strumenti; la stessa regola si applica al checkout e alla modifica su Windows, Linux e macOS. La regola di indentazione con Tab resta invariata.
- `.editorconfig` e `.gitattributes` devono rimanere coerenti; gli strumenti generatori che manutengono i file di questo repository devono usare esplicitamente LF. Convertire solo i terminatori di riga effettivi, preservando codifica e BOM; in particolare preservare il BOM UTF-8 richiesto da Windows PowerShell 5.1. Non riscrivere sequenze di escape `\r\n` nelle stringhe, separatori di protocollo, input utente o dati letterali, né ridurre il supporto di linguaggio e strumenti per l'input CRLF.
- Testi originali di terze parti, file di licenza/build importati dall'esterno, risorse binarie e fixture sensibili ai byte non partecipano alla conversione meccanica e conservano il proprio contenuto e la propria strategia di fine riga Git; le pagine di navigazione e note sulle licenze scritte dal progetto continuano a usare LF. Non saltare normale codice di test solo perché la directory contiene `Tests`.
- Gli script di avvio Windows `.bat` e `.cmd` usano CRLF. Altri letterali multiriga o fixture che dipendono da terminatori di riga fisici devono preservare i byte esistenti per percorso specifico e dichiarare un'eccezione motivata nella configurazione Git e dell'editor; rimuovere l'eccezione dopo aver verificato che la dipendenza non esiste più. Non alterare input di test, output o comportamento a runtime per soddisfare la regola LF.

## Denominazione

- I nomi devono descrivere la responsabilità, lo stato o il valore dell'entità; non usare nomi transitori come `New`, `Old`, `Temp`, `Final`, `v2`.
- Lo stesso concetto nello stesso modulo deve avere un solo nome stabile; i nomi di protocollo attraverso confini tra linguaggi mantengono l'ortografia del contratto originale.
- I nomi booleani devono esprimere semantica positiva, così che le condizioni siano leggibili direttamente.
- Le nuove abbreviazioni devono essere chiare nel contesto locale; le abbreviazioni pubbliche esistenti mantengono maiuscole/minuscole e ortografia coerenti.

## Commenti

- Tutti i commenti nei sorgenti proprietari mantenuti manualmente devono essere in inglese, inclusi commenti su riga singola, commenti a blocco, commenti di documentazione e commenti di regione. I testi originali di protocolli esterni, le licenze di terze parti e i contenuti generati automaticamente non vengono tradotti secondo questa regola.
- I commenti spiegano **il perché**, gli invarianti, i limiti, la proprietà delle risorse, i requisiti di threading, la compatibilità o scelte non ovvie; non parafrasano codice già evidente.
- Fornire commenti essenziali per tipi, metodi membro e variabili membro secondo necessità. Dare priorità alla superficie pubblica, agli stati complessi, alla proprietà delle risorse e alle interfacce facili da usare impropriamente; non scrivere commenti ripetitivi per membri semplici il cui nome è già esplicativo.
- Usare la sintassi di commento su riga singola idiomatica del linguaggio (es. `//` nei linguaggi della famiglia C, `#` in Python). Usare i commenti di documentazione idiomatici del linguaggio per testo esplicativo continuo, semantica di parametri/ritorno o documentazione formattata.
- Usare i commenti a blocco multiriga solo per spiegazioni da leggere integralmente, licenze o testo incorporato; non usarli per racchiudere codice ordinario.
- Mantenere i commenti adiacenti al codice descritto; aggiornare o rimuovere i commenti obsoleti quando il codice cambia.

## Intestazione di copyright dei file

I template seguenti si applicano solo al codice con corrispondente titolarità di copyright in questo progetto, facendo riferimento al file `LICENSE` nella radice per il titolare esatto; i progetti esterni devono indicare il proprio titolare effettivo. Quando si copia o distribuisce codice di questo progetto, gli avvisi di copyright e di licenza esistenti devono comunque essere conservati secondo la licenza applicabile.

- Sorgenti proprietari mantenuti manualmente sotto licenza MIT, test, esempi e script di build/strumenti usano uniformemente la seguente dichiarazione SPDX su due righe. I nuovi file devono includerla; le vecchie intestazioni proprietarie vanno sostituite col nuovo formato durante la migrazione o modifiche correlate.
- Prima di usare il template, sostituire `<copyright-holder>` con la grafia esatta del titolare dei diritti presente in `LICENSE` nella radice; non inserire anni né URL nell'intestazione del file. L'ordine delle due righe è fisso; nomi dei campi, titolare del copyright e identificatore di licenza non si traducono.
- Linguaggi della famiglia C, C#, VeroScript, TypeScript/JavaScript, Java e Kotlin usano `//`:

```cpp
// SPDX-FileCopyrightText: <copyright-holder>
// SPDX-License-Identifier: MIT
```

- Python, CMake, PowerShell e script Shell usano `#`:

```python
# SPDX-FileCopyrightText: <copyright-holder>
# SPDX-License-Identifier: MIT
```

- XML, XAML e sorgenti Avalonia `.axaml` usano due righe separate di commento XML:

```xml
<!-- SPDX-FileCopyrightText: <copyright-holder> -->
<!-- SPDX-License-Identifier: MIT -->
```

- La dichiarazione precede la prima riga di sorgente ordinaria ed è seguita da una riga vuota. Direttive con vincoli posizionali come shebang, dichiarazione di codifica, `#requires` di PowerShell o dichiarazione XML restano prima, seguite subito dalle due righe SPDX.
- Sorgenti generati e dichiarazioni di tipo emettono l'intestazione tramite il relativo template generatore secondo necessità; non modificare manualmente gli output generati solo per adeguare l'intestazione.
- Il codice di terze parti o importato dall'esterno conserva i propri avvisi originali di copyright e licenza e non va sostituito con il nome di questo progetto o l'identificatore MIT.
- Non è richiesto aggiungere intestazioni di codice file per file a documentazione Markdown, configurazioni JSON/YAML, immagini e altre risorse.
- Le due righe SPDX non sostituiscono il testo completo della licenza. Il file `LICENSE` nella radice conserva l'anno di copyright, il testo MIT completo e il titolare originale; le distribuzioni conservano l'avviso completo di copyright e licenza come richiesto dalla licenza.

## Interruzioni di riga e leggibilità

- Le interruzioni di riga devono servire la gerarchia semantica, il raggruppamento dei parametri e la direzione di lettura, anziché adattare meccanicamente la lunghezza di riga.
- Quando parametri, parametri template, inizializzatori o condizioni sono troppo lunghi, andare a capo per unità logiche rendendo evidente l'appartenenza delle righe di continuazione alla stessa espressione.
- Non è obbligatorio inserire una riga vuota dopo ogni parentesi graffa di apertura o prima di ogni parentesi graffa di chiusura; l'uso della riga vuota dipende dal primo/ultimo blocco logico.
- Ogni riga esprime un solo intento principale. Eventuali eccezioni per guardie semplici, funzioni vuote o abbreviazioni idiomatiche sono definite esplicitamente nello standard del rispettivo linguaggio; se non previste, non usare abbreviazioni.
- Nei linguaggi che supportano la relativa sintassi, `else`, `else if` (`elseif` in PowerShell), `catch`, `finally` e il `while` finale di `do…while` devono iniziare su una nuova riga, allineati alla parentesi graffa di chiusura del blocco precedente; non scrivere `} else` o forme simili sulla stessa riga.
  Se la clausola ha un blocco, anche la sua parentesi graffa di apertura deve trovarsi su una nuova riga allineata alla clausola, con le istruzioni del blocco e la parentesi graffa di chiusura su righe distinte.
  Non riscrivere stringhe, input di test o testi originali di terze parti solo per adeguare il layout; le interruzioni di riga nelle macro devono preservare la semantica di continuazione.

- Anche i formattatori, i template di generazione del codice che emettono sorgenti e gli esempi nella documentazione corrente devono seguire il layout delle clausole sopra descritto; gli input di test mantengono il loro scopo di copertura originale.

```cpp
if (bPrimary)
{
	HandlePrimary();
}
else
{
	HandleFallback();
}
```

## Principi di modifica

- Modificare solo ciò che è necessario per il compito corrente; non eliminare, sovrascrivere o riordinare modifiche utente non correlate.
- Quando cambiano comportamento, interfacce pubbliche, formati di serializzazione o confini tra linguaggi, aggiornare in sincrono dichiarazioni, implementazioni, chiamanti e test.
- I casi di rifiuto, ripristino o degradazione devono essere osservabili dal chiamante; non mascherare mai un errore da successo.
- Validazione e pulizia di input esterni, percorsi di file, argomenti di processo e cicli di vita delle risorse devono avvenire al rispettivo confine.


## Editor e piattaforme di incorporamento

Core gestisce la semantica del linguaggio, i servizi di esecuzione e i contratti comuni VM/JIT. Il ciclo di interpretazione del bytecode appartiene a `Modules/Execution/VeroScriptBytecodeVm`; compilazione JIT specifica, IR, emissione nativa e dipendenze di backend di terze parti appartengono a `Modules/Execution`. I backend usano contratti pubblici e mantengono la proprietà del modulo per tutta la durata di istanze, thread worker e codice conservato. La selezione dinamica verifica l'ABI prima di invocare la factory; in caso di errore conserva il backend precedente e non è consentito cambiare backend o modificarne la configurazione durante l'esecuzione.

I client editor gestiscono impostazioni e presentazione del protocollo. Gli adattatori Mobile/Android/iOS usano l'ABI C pubblica, forniscono le risorse in modo esplicito e registrano l'accettazione reale della piattaforma. Rispettano la proprietà del thread creatore, la durata delle callback e i contratti di annullamento/reset; le quote non vanno descritte come sandbox completo. Denominazione e struttura di Kotlin/Java seguono le convenzioni del modulo, mentre l'indentazione segue la regola unificata di questo file; Objective-C/Objective-C++ seguono le convenzioni di proprietà della piattaforma e le regole dei confini nativi. Gli identificatori di protocollo restano stabili.

`User` è orientato ai compiti, al comportamento osservabile e all'uso delle API pubbliche; `Developer` è orientato all'architettura dei sorgenti, alla build, ai gate di test e alla pubblicazione; le versioni storiche e le registrazioni di accettazione ambientale restano nel controllo di versione o nelle evidenze ignorate e non fanno parte della documentazione pubblicata. Le modifiche di interfaccia sincronizzano la documentazione corrente di tutte le lingue registrate; la validazione UI e la diagnostica vengono tradotte tramite i rispettivi cataloghi mantenendo ID, chiavi di opzione e segnaposto. Verificare i collegamenti nei sorgenti e la pubblicazione `All`/`User`; i test di piattaforma o IDE saltati non possono certificare un rilascio.
