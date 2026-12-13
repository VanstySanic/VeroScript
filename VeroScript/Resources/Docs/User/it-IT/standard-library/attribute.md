# Attributi e metodi chiamabili

`attribute.vs` · `callable.vs` · `core.vs`

`std::attribute<T>` memorizza un valore fisso oppure un getter sincrono. Le copie hanno configurazioni indipendenti; le catture degli oggetti chiamabili mantengono la normale proprietà del linguaggio. La lettura non memorizza mai il risultato in cache.

```VeroScript
import "attribute.vs";

int read_count()
{
	return 42;
}
void main()
{
	std::attribute<int> count = 10;
	count.bind(read_count);
	int snapshot = count;
	assert(snapshot == 42 && count() == 42);
	count.reset();
	assert(!count.try_get().has_value());
}
```

`get()` e `operator()` eseguono una sola lettura; anche la conversione in `T` esegue una sola lettura. `try_get()` restituisce un `optional`; `get_or(fallback)` utilizza un valore di fallback valutato in modo immediato (eager). I getter vuoti e gli errori di esecuzione vengono propagati. Solo uno stato non impostato, un lettore opzionale vuoto o un bersaglio debole scaduto indicano l'assenza di valore.

`set(value)`, `bind(fn()->T)`, `bind_optional(fn()->optional<T>)` e `reset()` sostituiscono l'intera configurazione. `is_set()` e `is_bound()` ispezionano la configurazione senza valutare il getter.

`try_get(output)` (parametro `T& output`) legge una volta in una variabile esistente e restituisce se era disponibile un valore. Un attributo non impostato o un lettore opzionale vuoto lascia `output` invariato; le eccezioni del getter vengono propagate. Usare questo overload per scrivere in una variabile esistente; il metodo `try_get()` che restituisce un `optional` rimane disponibile.

`has_same_configuration(other)` (parametro `const std::attribute<T>& other`) confronta l'identità della configurazione senza valutare nessuno dei due getter. Le copie condividono inizialmente tale identità; la sostituzione dell'una o dell'altra configurazione le rende diverse anche quando i valori risultano uguali. I risultati associati possono cambiare senza modificare la configurazione, quindi questo confronto non giustifica l'omissione di getter dinamici.

`std::make_attribute_by_name<T>(target, "read")` associa un getter forte senza argomenti. `T` è esplicito; il tipo del ricevitore viene dedotto oppure fornito come secondo argomento di tipo. Il nome distingue tra maiuscole e minuscole, viene risolto alla creazione e l'invocazione mantiene le normali regole di accesso e chiamata virtuale.

`std::make_weak_attribute<T>(weak_target, getter)` blocca il bersaglio una volta per lettura. Il getter ha firma `fn(U)->T`. `std::make_weak_attribute_by_name<T>(weak_target, "read")` associa un metodo senza argomenti. Le associazioni deboli scadute restano configurate. Racchiudere le struct in `shared<S>` o `handle<S>`.

`std::bind_method<F>(target, "method")` restituisce un normale valore funzione tipizzato. Richiede un metodo di istanza pubblico con la firma esatta, preserva il dispatch virtuale e mantiene il ricevitore forte. Può essere passato a `attribute.bind`, `delegate.bind` o `multicast_delegate.add`. Conservare l'oggetto chiamabile effettivo per la rimozione successiva. Importare direttamente `callable.vs` quando serve solo questa factory.

AOT autonomo: C++ supporta valori fissi, getter e bersagli deboli; C# e Python supportano valori fissi, getter per nome e nomi letterali di metodi forti. Le lambda sorgente di Python e le associazioni deboli di C#/Python mantengono il confine non supportato esistente. I nomi dinamici, le associazioni di nomi host e le selezioni generiche ambigue richiedono il runtime e vengono rifiutati all'esportazione. VM, Mixed e JIT condividono l'implementazione di base.

Gli esportatori sorgente C++ e C# supportano `try_get()` e `try_get(output)`. Python supporta `try_get()` ma rifiuta l'output per riferimento scrivibile. Tutti e tre gli esportatori supportano il confronto in sola lettura `has_same_configuration(other)`; questo lowering speciale non aggiunge il supporto generale ai riferimenti scrivibili in Python.

[`attribute_demo.vs`](../../../../Scripts/examples/attribute_demo.vs) · [`attribute_functions.vs`](../../../../Scripts/examples/attribute_functions.vs) · [`attribute_methods.vs`](../../../../Scripts/examples/attribute_methods.vs) · [`attribute_weak.vs`](../../../../Scripts/examples/attribute_weak.vs)

Mantenere un'unica identità di modulo per ciascuna dichiarazione della libreria standard. Se un pacchetto di libreria include e riesporta già gli attributi, usare le sue dichiarazioni esportate o una dipendenza condivisa; importare un'altra copia sorgente di `core.vs` / `attribute.vs` crea esportazioni duplicate.

Nel caso di più pacchetti di libreria, compilare prima un unico `shared-stdlib.vslib` a partire da `export import "attribute.vs";`. Ogni libreria importa tale componente e l'applicazione importa le librerie insieme allo stesso componente anziché la copia sorgente.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/attribute.md) · [de-DE](../../de-DE/standard-library/attribute.md) · [es-ES](../../es-ES/standard-library/attribute.md) · [fr-FR](../../fr-FR/standard-library/attribute.md) · [it-IT](attribute.md) · [ja-JP](../../ja-JP/standard-library/attribute.md) · [ko-KR](../../ko-KR/standard-library/attribute.md) · [pt-BR](../../pt-BR/standard-library/attribute.md) · [ru-RU](../../ru-RU/standard-library/attribute.md) · [zh-CN](../../zh-CN/standard-library/attribute.md) · [zh-TW](../../zh-TW/standard-library/attribute.md)
