# Modulo concorrenza

File del modulo: `concurrent.vs`

Importarlo con:

```VeroScript
import "concurrent.vs";
```

## Canali

`channel<T>` è un contenitore condiviso utilizzato per la comunicazione tra task. La libreria standard espone operazioni generiche per ogni tipo di elemento di canale trasferibile:

| Funzione | Descrizione |
| --- | --- |
| `std::concurrent::channel_send<T>(channel<T> ch, T value)` | Invia un valore su un canale. |
| `std::concurrent::channel_recv<T>(channel<T> ch)` | Riceve un valore da un canale. |
| `std::concurrent::channel_close<T>(channel<T> ch)` | Chiude un canale. |
| `std::concurrent::make_channel<T>(int64 capacity = 0)` | Crea un canale illimitato (`0`) o un canale a capacità limitata. |
| `ch.try_send(value)` / `ch.send_for(value, timeout_ms)` | Invia senza bloccare o con un timeout; restituisce `false` quando non può inviare. |
| `ch.try_recv()` / `ch.recv_for(timeout_ms)` | Restituisce `optional<T>`; un valore vuoto indica coda vuota, timeout o canale chiuso. |
| `ch.pending()` / `ch.capacity()` / `ch.is_closed()` | La profondità della coda e la capacità restituiscono `int64` non negativo (capacità `0` significa illimitato); lo stato di chiusura restituisce `bool`. |

Le forme abbreviate `send`, `recv` e `close` supportano sia le chiamate con namespace sia la sintassi di estensione: `ch.send(value)`, `ch.recv()` e `ch.close()`. `T` può essere qualsiasi scalare supportato dai canali (interi con/senza segno di varie ampiezze, `float`, `double`, `bool`, `string` o `wstring`) oppure un altro `channel<U>`. I canali annidati trasferiscono in sicurezza capacità sincronizzate tra worker isolati senza condividere normali oggetti mutabili. La ricezione da un canale aperto può attendere; non continuare operazioni che richiedono un invio o una ricezione valida dopo la chiusura di un canale.

I valori canale utilizzano una semantica a handle condiviso.

## Task isolati

<a id="task-initialization"></a>

Durante il codice di primo livello `--eval` e durante l'inizializzazione globale della VM di un worker, `spawn` e `spawn_task<T>` segnalano una diagnostica prima di avviare un altro thread. Ciò vale per bersagli nominati e chiamabili, inclusi gli avvii eseguiti da funzioni chiamate da un inizializzatore. I worker inizializzano comunque i propri globali. Avviare i task da `main` o dal codice chiamato da `main` dopo l'inizializzazione per evitare di rientrare in un inizializzatore globale in un worker.

`std::concurrent::spawn` avvia un task isolato e restituisce un ID di task. Il punto di ingresso del worker deve corrispondere al tipo del canale:

```VeroScript
import "concurrent.vs";

void worker(channel<int> ch)
{
	int value = ch.recv();
	ch.send(value + 1);
}

int main()
{
	channel<int> ch = channel<int>();
	int task_id = std::concurrent::spawn("worker", ch);
	ch.send(41);
	std::concurrent::join_task(task_id);
	int result = ch.recv();
	print(result);
	return 0;
}
```

`std::concurrent::join_task` attende la terminazione di un task. I task devono scambiare valori supportati tramite canali invece di condividere direttamente le variabili locali ordinarie dello script.

`std::concurrent::spawn<T>` accetta qualsiasi `channel<T>` supportato quando il worker nominato ha esattamente la firma di ingresso corrispondente:

```text
int std::concurrent::spawn<T>(string name, channel<T> ch);
```

## Risultati tipizzati dei task

`std::concurrent::spawn_task<T>` restituisce un `task<T>` per i worker che pubblicano un singolo risultato tramite un canale di risultato:

```VeroScript
import "concurrent.vs";

void compute(channel<int> output)
{
	output.send(42);
}

int main()
{
	std::task<int> result = std::concurrent::spawn_task<int>("compute");
	int value = result.await();
	print(value);
	return 0;
}
```

Un punto di ingresso stringa nomina un worker con la firma esatta `void compute(channel<T> output)`. Inviare esattamente un risultato prima di terminare. Risultati mancanti o extra generano errori al completamento; un worker bloccato prima del completamento necessita comunque di annullamento cooperativo.

`task<T>` fornisce questi membri per ogni tipo di canale trasferibile supportato:

| Membro | Descrizione |
| --- | --- |
| `valid()` | Verifica se il task è ancora attivo. |
| `done()` | Verifica il completamento senza attendere. |
| `await()` | Attende il task, riceve un risultato e lo contrassegna come inattivo. |
| `await_for(timeout_ms)` | Solo un timeout di completamento restituisce un `optional` vuoto e mantiene attivo il task. Il completamento deve fornire esattamente un risultato; un fallimento è un errore. |
| `cancel()` | Annulla cooperativamente il task e chiude il suo canale di risultato. La VM mantiene il worker finché non esce. |

L'annullamento cooperativo non termina forzatamente né scollega un thread. Un worker usato con `std::concurrent::spawn_task<T>` dovrebbe osservare la chiusura del canale e terminare; la chiusura della VM/sessione attende i worker che ignorano l'annullamento affinché i cicli di vita delle callback host rimangano sicuri.

`task_group<T>` raccoglie task omogenei e fornisce `add`, `await_all` e
`cancel_all`. Gli helper liberi equivalenti sono `std::concurrent::when_all` e
`std::concurrent::cancel_all`.

L'esecuzione VM ordinaria utilizza una VM worker isolata per ciascun task. Non rende una
sessione né oggetti di script arbitrari mutabili in modo concorrente. I canali accettano
intenzionalmente solo valori scalari trasferibili e handle di canale. Il backend C++ AOT preserva l'API
pubblica mediante thread nativi e canali sincronizzati.

## Punti di ingresso chiamabili per i task

Dopo aver importato `concurrent.vs`, una funzione di script risolta, un metodo statico o un
valore funzione (inclusa una lambda) può essere passato direttamente a `std::concurrent::spawn` o
`std::concurrent::spawn_task<T>`. Gli argomenti possono avere tipi diversi e vengono valutati una sola volta,
da sinistra a destra. I parametri fissi dell'oggetto chiamabile e il risultato `T` devono corrispondere
esattamente dopo la normale conversione degli argomenti. `std::concurrent::spawn` richiede un risultato `void`;
`std::concurrent::spawn_task<T>` richiede un risultato `T` trasferibile.

```VeroScript
import "concurrent.vs";

int twice(int value)
{
	return value * 2;
}

int main()
{
	std::task<int> work = std::concurrent::spawn_task<int>(twice, 21);
	int factor = 3;
	std::task<int> captured = std::concurrent::spawn_task<int>(
		[factor](int value) -> int => value * factor, 7);
	print(work.await());
	print(captured.await());
	return 0;
}
```

Gli argomenti e le catture delle lambda possono essere scalari trasferibili, stringhe o handle di
canale. Le catture per riferimento e `this`, i metodi di istanza, gli oggetti mutabili,
gli array, i parametri `ref` e i valori di ritorno per riferimento non possono attraversare il confine del worker.
Il worker riceve una VM isolata e uno snapshot degli input. `await()` rimane un'attesa
bloccante; non è una parola chiave `async` del linguaggio. Un worker chiamabile può
interrogare `std::concurrent::cancel_requested()` dopo `std::concurrent::cancel_task(id)` o `task<T>.cancel()`.
L'annullamento non arresta mai forzatamente il worker. I transpiler AOT C++, Python e C#
attualmente rifiutano i punti di ingresso chiamabili in fase di compilazione; i punti di ingresso stringa
rimangono disponibili secondo il supporto esistente di ciascun backend.

## Capacità di sincronizzazione

`std::concurrent::mutex` e `std::concurrent::counting_semaphore` sono alias espliciti
di handle di canale sincronizzati. Possono quindi essere inviati attraverso un
canale annidato e utilizzati da più VM worker isolate.

| Funzione | Descrizione |
| --- | --- |
| `std::concurrent::make_mutex()` | Crea un mutex sbloccato e non ricorsivo. |
| `std::concurrent::mutex_lock`, `std::concurrent::mutex_try_lock`, `std::concurrent::mutex_lock_for`, `std::concurrent::mutex_unlock` | Acquisisce o rilascia un mutex. Un doppio rilascio è un errore a runtime. |
| `std::concurrent::make_semaphore(initial, maximum)` | Crea un semaforo a conteggio limitato. |
| `std::concurrent::semaphore_acquire`, `std::concurrent::semaphore_try_acquire`, `std::concurrent::semaphore_acquire_for` | Acquisisce un permesso. |
| `std::concurrent::semaphore_release(value)` | Rilascia un permesso; superare il massimo è un errore a runtime. |

Per uno stato trasferibile condiviso, `std::concurrent::make_synchronized<T>(initial)` crea una cella di canale
di capacità uno. `std::concurrent::synchronized_load`, `std::concurrent::synchronized_store`,
`std::concurrent::synchronized_exchange` e `std::concurrent::synchronized_fetch_add` eseguono operazioni serializzate
su di essa. Si tratta di operazioni portabili basate su lock; non garantiscono
le proprietà lock-free di un `atomic<T>` hardware.

## Richieste di annullamento dei task

`std::concurrent::cancel_task(int id)` richiede l'annullamento cooperativo di un ID di task valido senza consumarlo; `std::concurrent::join_task(id)` può comunque attendere in seguito. Un ID non valido genera un errore a runtime. `std::concurrent::cancel_requested()` è `true` all'interno di quel worker dopo la richiesta e `false` al di fuori di un worker. Un worker dovrebbe controllarlo intorno ad attese limitate; non interrompe un'operazione bloccata né termina il thread. `task<T>.cancel()` chiude inoltre il proprio canale di risultato.

`pending(ch)`, `capacity(ch)` e `task_group<T>.size()` restituiscono un `int64` non negativo. `std::concurrent::make_channel<T>` accetta una capacità `int64`: `0` indica un canale illimitato e i valori positivi selezionano un canale limitato. Capacità negative o non rappresentabili generano errori; l'allocazione effettiva rimane soggetta ai limiti dell'host. Gli ID dei task mantengono il tipo `int`.

- [Fondamenti della libreria standard](foundation.md)

<a id="concurrency-aot-boundary"></a>

Confine AOT autonomo: `task<T>`, `task_group`, `when_all` e `mutex`/`semaphore`/`synchronized` richiedono ora l'identità delle capacità Core, il controllo di proprietà e il consumo, incluso `spawn_task` con un punto di ingresso stringa. L'AOT autonomo C++/Python/C# rifiuta queste operazioni prima di generare l'output; eseguirle tramite Core VM/Mixed/JIT. I percorsi esistenti per canali ordinari, `spawn` con stringa e `join` rimangono disponibili in C++/Python.

Quando una VM Core proprietaria termina, interrompe le attese sui canali Core nei propri worker prima di eseguirne il join. Continua ad applicarsi la chiusura esistente dei canali passati come argomento diretto; la notifica di arresto non chiude altri canali. L'annullamento esplicito rimane cooperativo, i worker scollegati rimangono indipendenti e le callback host bloccanti richiedono la cooperazione dell'host.

<a id="host-driven-coroutines"></a>

## Sospensione di una coroutine guidata dall'host

In una `Session` C++ abilitata alle coroutine, `yield;` sospende l'invocazione senza un valore e `yield expression;` la sospende con il valore valutato. `await taskExpression` valuta una sola volta un `task<T>` da `concurrent.vs`. Se il task è ancora in sospeso, il controllo torna all'host. Dopo la ripresa, `await` produce il proprio risultato. Il normale `task.await()` attende in modo sincrono. Usare un host riprendibile. Gli inizializzatori globali, di campo e statici locali, i costruttori, i distruttori, i blocchi `finally` e le funzioni `constexpr` non possono sospendersi.

[Configurazione della Session C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md#host-driven-coroutines)

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/concurrent.md) · [de-DE](../../de-DE/standard-library/concurrent.md) · [es-ES](../../es-ES/standard-library/concurrent.md) · [fr-FR](../../fr-FR/standard-library/concurrent.md) · [it-IT](concurrent.md) · [ja-JP](../../ja-JP/standard-library/concurrent.md) · [ko-KR](../../ko-KR/standard-library/concurrent.md) · [pt-BR](../../pt-BR/standard-library/concurrent.md) · [ru-RU](../../ru-RU/standard-library/concurrent.md) · [zh-CN](../../zh-CN/standard-library/concurrent.md) · [zh-TW](../../zh-TW/standard-library/concurrent.md)
