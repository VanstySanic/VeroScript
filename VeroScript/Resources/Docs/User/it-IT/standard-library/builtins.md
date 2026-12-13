# Funzioni integrate

Vedere [Fondamenti della libreria standard](foundation.md#foundation-imports).

Il confine tra le funzioni integrate e i [moduli della libreria standard](index.md) è intenzionale: usare le funzioni integrate per le primitive runtime più essenziali e preferire i moduli corrispondenti per le funzionalità di livello superiore su stringhe, file, percorsi, concorrenza ed eventi.

## Output

| Funzione | Descrizione |
| --- | --- |
| `print(value)` | Scrive un valore sullo standard output. Con una stringa di formato e argomenti aggiuntivi, usa la formattazione con parentesi graffe; `{{` e `}}` emettono parentesi graffe letterali. |
| `printf(format, ...)` | Scrive output formattato con conversioni in stile printf; la sua sintassi di formato è diversa da `print`. |
| `eprint(value)` | Scrive un valore sul flusso di errore. |

```VeroScript
int main()
{
	int score = 97;
	print("score={}", score);
	printf("score=%03d", score);
	eprint("diagnostic");
	return 0;
}
```

Usare le funzioni `format` o `formatf` della libreria standard quando il risultato formattato deve essere memorizzato in una variabile. Vedere [Comportamento delle stringhe nel linguaggio](../language-basics/strings.md#formatting) e il [modulo stringhe](string.md) per campi, conversioni, larghezza, precisione e limiti di errore.

## Flussi di console

Le funzioni `std::console` sono fornite dal runtime e non richiedono alcuna
importazione. Sono disponibili esclusivamente tramite namespace affinché la loro semantica
di flusso e terminale interattivo rimanga esplicita:

| Funzione | Descrizione |
| --- | --- |
| `std::console::write(value)` | Scrive un valore sullo standard output senza aggiungere un ritorno a capo. |
| `std::console::error(value)` | Scrive un valore sul flusso di errore senza aggiungere un ritorno a capo. |
| `std::console::flush()` | Svuota il buffer dello standard output in sospeso. |
| `std::console::clear()` | Cancella l'output interattivo quando l'host lo supporta; restituisce se l'operazione è stata eseguita. |
| `std::console::is_interactive()` | Restituisce se sia lo standard input sia lo standard output sono interattivi. |

Usare `std::console::flush()` quando un frammento di avanzamento deve essere visibile prima
del ritorno a capo successivo o prima che lo script ceda il controllo a uno strumento host. Gli adattatori di debug
inoltrano lo standard output e l'output di errore svuotati come eventi di output separati.

### Controlli del terminale

| API | |
| --- | --- |
| `supports_color()`, `supports_cursor()`, `supports_clear()`, `is_output_terminal()` | Sonde di capacità: colore, cursore, cancellazione schermo/riga e terminale di output. |
| `set_color(string foreground, string background)`, `reset_style()` | Imposta il colore di primo piano/sfondo; ripristina lo stile. |
| `clear_line(string mode)` | Cancella `all`, `before` o `after` rispetto al cursore, inclusa la cella corrente; il cursore rimane fermo. |
| `move_cursor(int column, int row)`, `set_cursor_visible(bool visible)` | Sposta il cursore alle coordinate `(column, row)` in base zero; mostra/nasconde il cursore. |
| `width()`, `height()` | Colonne/righe visibili; `0` se sconosciuto. |

I controlli restituiscono `bool`: `false` indica operazione non supportata o fallita. L'output reindirizzato non riceve mai sequenze di escape automatiche del terminale. L'input non deve necessariamente essere interattivo per i controlli di output. `clear()` cancella lo schermo visibile e sposta il cursore all'origine; non elimina lo scrollback. Le coordinate devono essere interi in `0..32766`; le posizioni esterne a una finestra visibile nota restituiscono `false`. Tipi, nomi di colore e modalità di riga non validi generano errori, anche su un flusso semplice. Tutte le mutazioni richiedono il permesso di output su console; le interrogazioni sono in sola lettura.

I colori sono `black`, `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `white`, le relative varianti `bright_` e `default`. Specificare sia il primo piano sia lo sfondo. Al confine esterno dell'esecuzione, lo stile modificato e la visibilità del cursore vengono ripristinati anche dopo errori, annullamento o esaurimento delle istruzioni. Il ripristino avviene al meglio delle possibilità quando l'output stesso fallisce. Gli host POSIX/personalizzati ripristinano lo stile predefinito e un cursore visibile. La VM Windows e tutti e tre i target AOT ripristinano lo stato nativo originale.

I sink di log/UI integrati non espongono controlli del terminale per impostazione predefinita. Gli host C++ possono eseguire l'override di `QueryConsole`/`ExecuteConsole`; le opzioni di sessione dell'ABI C e le opzioni C#/Python offrono corrispondenti callback di interrogazione/controllo. Le callback opzionali per il testo esatto ricevono il testo di `write()` immediatamente senza l'aggiunta di un ritorno a capo. Mantenere attive le callback fino allo smaltimento della sessione; le callback dei worker possono essere eseguite in modo concorrente. I sink di cattura mobile e browser rimangono semplici per impostazione predefinita. Vedere `console_demo.vs` negli esempi.

```VeroScript
if (std::console::supports_color())
{
	std::console::set_color("bright_green", "default");
}
std::console::write("Ready\n");
std::console::flush();
std::console::reset_style();
```

<a id="conversions"></a>

## Conversioni

| Funzione | Descrizione |
| --- | --- |
| `to_int(value)` | Converte in `int`. I valori in virgola mobile vengono troncati verso zero; i valori fuori intervallo e non finiti sono errori. |
| `to_double(value)` | Converte in `double`. |
| `to_float(value)` | Converte in `float`; il risultato è memorizzato come binary32. |
| `to_unsigned(value)` | Converte in `unsigned int`, rifiutando valori negativi, fuori intervallo e non validi. I valori in virgola mobile vengono troncati verso zero. |
| `to_int64(value)` | Converte in `int64` con controllo dell'intervallo. |
| `to_uint64(value)` | Converte in `uint64` con controllo dell'intervallo. |
| `to_string(value)` | Converte un valore in stringa. |
| `to_wstring(value)` | Converte esplicitamente un valore `string` o `wstring` in una stringa larga (`wstring`). |

```VeroScript
int main()
{
	int count = to_int(12.75);
	double ratio = to_double(3);
	unsigned int flags = to_unsigned(true);
	string text = to_string(count);
	wstring wide = to_wstring(text);
	print("count={}, ratio={}, flags={}", count, ratio, flags);
	print(wide);
	return 0;
}
```

Le funzioni di conversione non analizzano testo arbitrario come numeri. Usare `std::io::read_int` o `std::io::read_double` per l'input numerico; per testi di file o protocolli, definire esplicitamente le regole di parsing nello script.

## Helper numerici e per collezioni

| Funzione | Descrizione |
| --- | --- |
| `abs(value)` | Restituisce il valore assoluto di un valore numerico. |
| `min(a, b)` | Restituisce il minore tra due valori numerici. |
| `max(a, b)` | Restituisce il maggiore tra due valori numerici. |
| `len(value)` | Restituisce il numero di elementi di una stringa, di un array o di un contenitore standard. Per un multiset, restituisce il numero totale di occorrenze. |
| `range(int64 count)` | Accetta un conteggio `int64` e restituisce un `array<int>` contenente i valori da `0` a `count - 1`. Un conteggio negativo produce un array vuoto; un conteggio maggiore di `1000000` genera un errore a runtime. |

```VeroScript
int main()
{
	array<int> values = range(4);
	print("size={}", len(values));
	print("low={}, high={}, distance={}", min(-2, 5), max(-2, 5), abs(-9));
	return 0;
}
```

`len(value)` restituisce un `int64` non negativo (da `0` a `9223372036854775807`). Valori nulli, tipi non supportati e lunghezze non rappresentabili segnalano un errore a runtime. Anche le interrogazioni esistenti `size`, `capacity` e di conteggio elementi dei contenitori restituiscono `int64`. Usare `int64` per lunghezze e indici lineari. L'assegnazione di un risultato a `int` esegue la normale conversione numerica controllata e fallisce se il valore non rientra nell'intervallo; un tipo più ampio non rimuove i limiti nativi di allocazione o dei contenitori del backend.

## Ambiente, tempo e flusso di controllo

| Funzione | Descrizione |
| --- | --- |
| `std::environment::getenv(name)` | Legge una variabile d'ambiente del processo host; una variabile mancante restituisce una stringa vuota. Il nome non deve essere vuoto. |
| `std::environment::setenv(name, value)` | `setenv(name, "")` memorizza un valore vuoto esistente. Usare `unsetenv` per eliminare; l'eliminazione di una variabile assente ha successo. `try_getenv` distingue tra assente e vuota. I nomi non devono essere vuoti né contenere `=` o NUL; i valori non devono contenere NUL. I nomi d'ambiente su Windows mantengono la semantica della piattaforma senza distinzione tra maiuscole e minuscole; i nomi POSIX mantengono la distinzione tra maiuscole e minuscole. |
| `std::chrono::now()` | Restituisce il numero di secondi, come `double`, dall'epoca Unix secondo l'orologio di sistema. |
| `std::chrono::steady_now()` | Restituisce un valore di orologio monotonico in secondi. Usare differenze tra letture per misurare il tempo trascorso; non è un timestamp di orologio reale. |
| `std::this_thread::sleep(milliseconds)` | Sospende il thread di script corrente per il numero specificato di millisecondi. L'argomento non deve essere negativo. |
| `assert(condition[, message])` | Richiede una condizione `bool` e un messaggio `string` opzionale. Una condizione `false` segnala un errore a runtime; una condizione `true` non produce output. |
| `exit(code)` | Richiede la terminazione dello script con il codice di uscita intero specificato. |

```VeroScript
int main()
{
	std::environment::setenv("VERO_MODE", "docs");
	print(std::environment::getenv("VERO_MODE"));

	double started = std::chrono::steady_now();
	std::this_thread::sleep(1);
	assert(std::chrono::steady_now() >= started);
	exit(0);
	return 0;
}
```

`assert` accetta uno o due argomenti. Il primo argomento deve essere `bool`; se
presente, il secondo argomento deve essere `string`. In caso di fallimento, un messaggio non vuoto
viene incluso nella diagnostica. Un messaggio vuoto utilizza la diagnostica di asserzione
predefinita. Il fallimento è un errore a runtime, non un'eccezione dello script, quindi non viene
catturato da `catch (...)` né da un altro gestore tipizzato.

Le variabili d'ambiente appartengono al processo host. Se una modifica influenzi o meno la logica host successiva dipende dalla piattaforma host e dalla modalità di integrazione.

## Input standard

| Funzione | Descrizione |
| --- | --- |
| `std::io::read_token()` | Legge il successivo token separato da spazi bianchi dallo standard input. |
| `std::io::read_string()` | Legge il successivo token stringa. |
| `std::io::read_int()` | Legge e analizza il successivo token intero. |
| `std::io::read_double()` | Legge e analizza il successivo token in virgola mobile. |
| `std::io::read_bool()` | Legge e analizza `true` o `false`. |

La fine dell'input o un token non valido produce una diagnostica. Queste funzioni sono destinate a semplici input da riga di comando; protocolli di input più complessi appartengono all'host o alle API della libreria standard orientate ai file.

## Nomi riservati all'implementazione

I nomi che iniziano con `__` (ad esempio `__read_file` e `__format`) sono riservati al compilatore, al runtime e all'implementazione della libreria standard. I normali moduli di script non possono chiamarli; usare le funzioni pubbliche elencate nel [riferimento della libreria standard](index.md).

- [Fondamenti della libreria standard](foundation.md)

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/builtins.md) · [de-DE](../../de-DE/standard-library/builtins.md) · [es-ES](../../es-ES/standard-library/builtins.md) · [fr-FR](../../fr-FR/standard-library/builtins.md) · [it-IT](builtins.md) · [ja-JP](../../ja-JP/standard-library/builtins.md) · [ko-KR](../../ko-KR/standard-library/builtins.md) · [pt-BR](../../pt-BR/standard-library/builtins.md) · [ru-RU](../../ru-RU/standard-library/builtins.md) · [zh-CN](../../zh-CN/standard-library/builtins.md) · [zh-TW](../../zh-TW/standard-library/builtins.md)
