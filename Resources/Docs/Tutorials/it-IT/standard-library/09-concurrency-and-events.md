# 09: Concorrenza ed eventi

Lo stato condiviso è il punto in cui la concorrenza diventa difficile. Questo tutorial invia un valore attraverso un canale invece di condividere una normale variabile locale, poi usa un multicast delegate per notificare più gestori.

## Passaggio 1: far elaborare un valore a un task

```VeroScript
import "concurrent.vs";

void worker(channel<int> input)
{
	int value = input.recv();
	input.send(value + 1);
}

int twice(int value)
{
	return value * 2;
}

int main()
{
	channel<int> pipe = channel<int>();
	int task_id = std::concurrent::spawn(worker, pipe);

	pipe.send(41);
	std::concurrent::join_task(task_id);

	int result = pipe.recv();
	assert(result == 42);
	task<int> doubled = std::concurrent::spawn_task<int>(twice, 21);
	assert(doubled.await() == 42);
	print(result);
	return 0;
}
```

Il primo programma stampa `42`.

Il task riceve e invia valori tramite `channel<int>`. `std::concurrent::spawn` accetta una funzione script risolta, un metodo statico o un valore funzione e restituisce un ID task; `join_task` attende il completamento. `spawn_task<T>` accetta le stesse forme chiamabili e restituisce un risultato tipizzato tramite `task<T>.await()`. Gli argomenti chiamabili e le catture lambda devono essere valori trasferibili come scalari, stringhe o handle di canale; ogni worker viene eseguito in una VM isolata. `send`, `recv` e `close` sono normali funzioni libere visibili esposte tramite la sintassi uniforme di chiamata estesa di VeroScript. Le variabili locali ordinarie non sostituiscono un canale di comunicazione tra task. Il supporto ai task chiamabili dipende dal backend di esecuzione; vedere il riferimento alla concorrenza per i suoi limiti.

L'annullamento è cooperativo. Un worker in esecuzione può interrogare `std::concurrent::cancel_requested()` dopo che un'altra parte del programma ha chiamato `std::concurrent::cancel_task(id)`. La richiesta non interrompe un'operazione bloccata né forza l'arresto del worker; `task<T>.cancel()` chiude anche il canale risultato di quel task.

## Passaggio 2: trasmettere un risultato in broadcast

```VeroScript
import "delegate.vs";

int main()
{
	multicast_delegate<int> on_result = multicast_delegate<int>();
	on_result.add(function(int value) -> void => print("log={}", value));
	on_result.add(function(int value) -> void => print("double={}", value * 2));

	on_result.broadcast(21);
	print("listeners={}", on_result.count());
	return 0;
}
```

Il secondo programma stampa `log=21`, `double=42` e `listeners=2` su righe separate.

Un multicast delegate memorizza diversi gestori `void`. `broadcast` li chiama nell'ordine di registrazione corrente, utile quando un singolo risultato deve attivare più risposte indipendenti.

## Scegliere un meccanismo

- Una chiamata di funzione: il chiamante conosce la funzione e necessita di un risultato immediato.
- `delegate`: un singolo gestore sostituibile.
- `multicast_delegate`: notifica per più gestori.
- `channel<T>`: valori scambiati tra task.
- `spawn_task<T>`: un task chiamabile che produce un risultato tipizzato attendibile con `await`.
- `make_synchronized<T>`, mutex e semafori: handle sincronizzati espliciti per stato condiviso trasferibile.

Prestare attenzione all'ordine di attesa. Un mittente in attesa di un destinatario mentre il destinatario attende il mittente è il modello di deadlock più comune. Progettare il flusso dei messaggi prima di aggiungere `spawn` e `join_task`.

## Esercizi

1. Modificare `worker` affinché riceva due interi e ne restituisca la somma.
2. Aggiungere un gestore che stampi solo quando il risultato è maggiore di `40`.
3. Inviare una stringa di stato tramite `channel<string>` e chiudere il canale nella funzione principale.

<a id="host-driven-coroutine-example"></a>

### Esercizio facoltativo: guidare una coroutine da C++

Preparare una nuova Session C++ con un backend VM che supporti le coroutine. Seguire la [configurazione della Session C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md#host-driven-coroutines) e salvare questo sorgente in `pause.vs`.

```veroscript
int two_steps()
{
	yield false;
	return 42;
}
```

1. Sul thread proprietario della Session, chiamare `session.SetCoroutinesEnabled(true)` e verificare che restituisca `true`. Chiamare `session.LoadFile("pause.vs")` e verificare `bSuccess`. Questo carica la funzione senza invocarla.
2. Dichiarare `VeroScript::FCoroutineHandle handle` e chiamare `session.StartCoroutine("two_steps", {}, handle)`. Attendersi `Yielded` e il booleano `false` da `Value.Read()` del risultato.
3. Chiamare `session.ResumeCoroutine(handle)` sullo stesso thread. Attendersi `Completed` e l'intero `42`. Reimpostare o rilasciare entrambi i risultati trattenuti prima di sostituire il programma o distruggere la Session.

Esempi eseguibili: [`examples/concurrent_demo.vs`](../../../../../VeroScript/Resources/Scripts/examples/concurrent_demo.vs) e [`examples/delegates.vs`](../../../../../VeroScript/Resources/Scripts/examples/delegates.vs). Vedere [Concorrenza](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/concurrent.md) ed [Eventi](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/events.md) per le regole complete.

Successivo: [Compilare pacchetti e distribuire un'applicazione](../toolchain/10-packages-and-distribution.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/standard-library/09-concurrency-and-events.md) · [de-DE](../../de-DE/standard-library/09-concurrency-and-events.md) · [es-ES](../../es-ES/standard-library/09-concurrency-and-events.md) · [fr-FR](../../fr-FR/standard-library/09-concurrency-and-events.md) · [it-IT](09-concurrency-and-events.md) · [ja-JP](../../ja-JP/standard-library/09-concurrency-and-events.md) · [ko-KR](../../ko-KR/standard-library/09-concurrency-and-events.md) · [pt-BR](../../pt-BR/standard-library/09-concurrency-and-events.md) · [ru-RU](../../ru-RU/standard-library/09-concurrency-and-events.md) · [zh-CN](../../zh-CN/standard-library/09-concurrency-and-events.md) · [zh-TW](../../zh-TW/standard-library/09-concurrency-and-events.md)
