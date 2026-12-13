# Completamento e ciclo di vita del programma

Le catture per valore negli script seguono le regole di binding in sola lettura di Core. Per chiamare un metodo nativo mutante su un valore host catturato, usa una lambda `mutable` oppure una cattura per riferimento di un binding scrivibile. Le catture con inizializzazione e le variabili locali statiche usano la normale semantica di Core. Un contesto conservato in una variabile locale statica appartiene comunque alla propria generazione di programma e viene chiuso quando tale generazione viene ritirata.

`VS::Network::operation`, `VS::Http::operation` e `VS::WebSocket::operation` accettano un singolo `on_complete(fn(operation)->void)`, tramite delegati, lambda o metodi associati. Le radici di generazione di Core trattengono funzioni e catture. La registrazione dopo il completamento attende comunque il dispatch esplicito e non invoca mai inline. Il callback riceve un'operazione posseduta in modo indipendente che può essere trattenuta.

`context.poll` guida solo l'I/O `HostDriven`; entrambe le modalità richiedono `context.dispatch(max_callbacks)` sul thread script creatore. Il valore restituito è il numero di record di completamento gestiti in quel batch; `0` non ne esegue alcuno e il massimo è `1,048,576`. Un'operazione in stato terminale non dimostra che il relativo record di completamento sia già in coda. I nuovi record prodotti dai callback attendono un batch successivo; la ricorsione sullo stesso contesto fallisce. Un errore in un callback fa fallire la chiamata script corrente senza alterare i risultati di rete né rieseguire il callback; i callback script successivi nello stesso batch vengono saltati, inclusi errori di argomenti, allocazione o nativi. Lo stato di dispatch si reimposta per i batch successivi. I limiti VM di lavoro, istruzioni, annullamento e scadenza restano cooperativi e non possono interrompere callback C++ bloccanti arbitrari.

L'I/O nativo non trattiene VM, `ScriptInvoker`, `Args` o indirizzi di riferimento presi in prestito. Il dispatch sul thread proprietario prende in prestito solo i servizi della chiamata valida corrente; la pulizia cross-thread ritira le radici in attesa di un safe point del proprietario. I ritorni di funzione in una `Session` persistente preservano contesti e callback della stessa generazione. La fine del livello superiore di una VM grezza, la chiusura della sessione o l'ingresso in sostituzione/ricaricamento invalida le radici, chiude i contesti e annulla il lavoro pendente. Una compilazione fallita prima della sostituzione preserva i vecchi callback; un successivo rollback della migrazione non ripristina il lavoro di rete invalidato, quindi ricrea i contesti. Riferimenti nativi esterni non ripristinano i callback script, e la registrazione o il dispatch di callback ritirati segnala errori di generazione.

I callback possono eseguire `shutdown` del proprio contesto senza attendere sé stessi. `Shutdown` scarta i callback in coda, trattiene i risultati già posseduti e interrompe i cicli di cattura tramite la pulizia delle radici. Le normali radici host esportate bloccano ancora la sostituzione finché non vengono rilasciate; le radici di completamento interne vengono invalidate attivamente. Il fallimento nell'inizializzazione dello stato persistente revoca le nuove radici prima che frame temporanei e globali scompaiano. Gli errori di pulizia restano visibili, e pulizia/distruzione non possono registrare nuove radici asincrone. Altri host o AOT necessitano del proprio adattatore; non è implicito alcun `await` a livello di linguaggio.

## Esempi

```VeroScript
class CompletionFlag
{
public:
	bool done = false;
};
VS::Network::context context = VS::Network::create_context(false);
CompletionFlag flag = CompletionFlag();
VS::Network::operation operation = VS::Network::resolve(context, "localhost", 80, 5000);
operation.on_complete([flag](VS::Network::operation completed) mutable -> void
{
	assert(completed.done());
	print(completed.message_id());
	flag.done = true;
});
for (int round = 0; round < 10000 && !flag.done; ++round)
{
	context.dispatch(64);
	if (!flag.done)
	{
		std::this_thread::sleep(1);
	}
}
assert(flag.done);
context.shutdown();
```

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/completion.md) · [de-DE](../../de-DE/Reference/completion.md) · [es-ES](../../es-ES/Reference/completion.md) · [fr-FR](../../fr-FR/Reference/completion.md) · [it-IT](completion.md) · [ja-JP](../../ja-JP/Reference/completion.md) · [ko-KR](../../ko-KR/Reference/completion.md) · [pt-BR](../../pt-BR/Reference/completion.md) · [ru-RU](../../ru-RU/Reference/completion.md) · [zh-CN](../../zh-CN/Reference/completion.md) · [zh-TW](../../zh-TW/Reference/completion.md)
