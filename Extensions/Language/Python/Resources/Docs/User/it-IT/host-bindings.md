# Binding host Python

Le istanze proprietarie `Value` di oggetti host e i relativi controlli sui sottotipi rimangono sicuri dopo la chiusura della `Session` di origine. La ricerca dei tipi utilizza riferimenti deboli alle classi Python. I valori con protocolli di clone/uguaglianza/hash trattengono il grafo dei callback necessario per utilizzare tali protocolli, anche come chiavi di mappe/insiemi, fino al rilascio dell'ultimo valore correlato. I valori privi di questi protocolli non trattengono classi non correlate né il grafo dei callback della sessione.

Registra funzioni e classi host prima di caricare il sorgente che vi fa
riferimento. L'adattatore Python fornisce sempre una firma VeroScript esplicita;
le sole annotazioni dei callback non definiscono il tipo visibile dallo script.

## Funzioni tipizzate

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"py_add",
		lambda left, right: left + right,
		return_type="int",
		parameters=("int", "int"),
		documentation="Adds two integers.",
	)

	@session.host_function(
		"py_bump",
		parameters=(HostParameter("int", by_ref=True),),
	)
	def py_bump(value: Value) -> None:
		value.value += 1
```

I parametri scalari vengono convertiti in normali valori Python. Un parametro
`ref` mutabile viene consegnato come `Value` e l'assegnazione al suo attributo
`.value` scrive indietro nello script. `HostParameter` trasporta inoltre nome e
documentazione opzionali; `const_ref` espone un riferimento di sola lettura.

I nomi di tipo dichiarati devono essere nomi VeroScript/Interop validi. Usa
firme ricorsive per contenitori o funzioni dove necessario, ad esempio
`array<int>`, `map<string, int>` o `fn(int)->int` secondo il contratto di
binding. Un callback host deve restituire un valore compatibile con il proprio
tipo di ritorno dichiarato.

## Classi basate su Python

```Python
class Counter:
	def __init__(self, initial: int) -> None:
		self.value = initial

	def add(self, delta: int) -> int:
		self.value += delta
		return self.value

with Session() as session:
	counter = session.register_class("Counter", Counter)
	counter.constructor(parameters=("int",))
	counter.method("Add", "add", return_type="int", parameters=("int",))
```

`register_class` crea una descrizione di classe host. `HostClass` espone
`constructor(...)`, `method(...)`, `static_method(...)`, `property(...)` e
`field(...)` per costruttori, metodi di istanza/statici, descrittori property
Python e attributi ordinari. I membri delle classi host utilizzano attualmente
firme descritte esplicitamente. Le firme di funzioni e membri host possono
usare scalari, oggetti host registrati, `enum<Name>` e grafie di contenitori
annidati come `array<int>` e `map<string,PythonObject>`; i valori non scalari
nei callback sono rappresentati da `Value`. I membri delle classi host accettano
attualmente parametri per valore, mentre le funzioni libere supportano inoltre
parametri scalari `ref` mutabili e parametri `const_ref` di sola lettura.

`field(...)` espone un normale attributo di istanza tramite un getter live e un
setter scrivibile per impostazione predefinita. Passa `writable=False` per
l'accesso in sola lettura. `property(...)` è destinato ai descrittori `property`
di Python e segue il contratto getter/setter del descrittore.

`register_struct(...)` descrive un tipo con semantica di valore basato su
Python. Registra un callback di clonazione con `protocol(...)` ogni volta che
VeroScript può copiare il valore; un valore usato come chiave di mappa o
insieme richiede anche callback di uguaglianza e hash. Usa
`register_enum(...)` per un enum host `IntEnum` o `IntFlag`; una semplice
`enum.Enum` viene rifiutata. I template di classi e struct host generiche si
registrano con `register_generic_class(...)` o `register_generic_struct(...)` e
devono essere istanziati esplicitamente con `instantiate(...)` prima del
caricamento del sorgente dipendente. Per una classe host ereditabile, passa
`inheritable=True` a `register_class(...)` e fornisci una `subclass_factory`
tramite `protocol(...)` quando le sottoclassi script devono creare istanze
gestite.

Gli oggetti host utilizzano il conteggio dei riferimenti tramite il contratto
dei valori Interop. L'oggetto Python rimane radicato finché un valore nativo
trattiene il proprio payload host.

Quando una classe base host registrata viene usata in una firma, un'istanza
gestita di un sottotipo compatibile registrato può essere passata attraverso lo
stesso confine di oggetto host. Il runtime utilizza la relazione di sottotipo
registrata durante la validazione dei tipi; non deduce la compatibilità da una
classe Python non correlata.

## Callback di serializzazione e mutazione

La serializzazione esterna viene registrata prima di caricare il sorgente:

```Python
session.register_serializer(
	"Counter",
	1,
	lambda type_name, version, fields: str(fields["value"]).encode(),
	lambda data, version: {"value": int(data)},
)
```

Il serializzatore riceve il nome del tipo qualificato dal modulo, la versione di
mutazione e la mappatura dei campi. Il deserializzatore restituisce nomi di
campi mappati a valori scalari Python o a oggetti `Value` espliciti.
`serialize_object` e `deserialize_object` eseguono le corrispondenti operazioni
su un'istanza.

`apply_class_defaults(instance)` applica i valori predefiniti registrati della
classe dopo la creazione o il caricamento di un oggetto. `set_mutation_callback`
osserva scritture di campi e mutazioni di contenitori. Un'eccezione nel callback
viene segnalata dopo il ritorno dell'operazione nativa; non annulla una
mutazione già avvenuta.

## Metadati e intercettazione di istanza

`register_annotation(...)` registra un vocabolario di annotazioni e i relativi
argomenti consentiti. `register_type_alias(...)` registra un alias di tipo
concreto o generico. Queste dichiarazioni influiscono sul contratto host e sui
metadati di reflection; non deducono una firma di callback da un'annotazione di
tipo Python.

I nomi delle annotazioni corrispondono esattamente per impostazione predefinita.
Usa `register_annotation("@GuiWidget", case_sensitive=False)` per ignorare
maiuscole e minuscole delle lettere ASCII nelle sottoscrizioni dei processori e
nella reflection degli script preservando la grafia del sorgente. I nomi degli
argomenti e le chiavi dei metadati rimangono esatti. Policy sui nomi
sovrapposte generano `Error` e lasciano intatta la registrazione esistente.
Questa registrazione non installa un processore a tempo di compilazione.

`set_instance_call_interceptor(...)` riceve una chiamata di istanza risolta
tramite un `InterceptContext`. Restituisci `InterceptResult.UNHANDLED` per usare
l'implementazione normale, chiama `context.proceed()` al massimo una volta e
restituisci `InterceptResult.HANDLED` per continuare con quel risultato, oppure
restituisci `(InterceptResult.HANDLED, replacement)` per sostituire il
risultato. Restituisci `InterceptResult.FAILED` quando la chiamata deve fallire.
Il contesto è valido solo mentre il callback dell'intercettore è in esecuzione.
Il codice attendibile lato host può usare
`call_method_bypassing_interceptor(...)` quando l'intercettazione deve essere
saltata.

## Limiti di binding e callback

La sessione trattiene i callback registrati fino alla sua chiusura. Le eccezioni
dei callback vengono tradotte in `CallbackError` e non si propagano attraverso
l'ABI nativa. I callback degli script possono essere eseguiti su thread worker;
proteggi lo stato Python condiviso. Un callback worker non deve chiamare metodi
di `Session` o di callable trattenuti confinati al thread creatore. I tipi host
generici devono essere istanziati prima che venga caricato il sorgente che li
nomina, e le struct host devono fornire i protocolli richiesti dalla loro
semantica di valore e chiave.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/host-bindings.md) · [de-DE](../de-DE/host-bindings.md) · [es-ES](../es-ES/host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](../pt-BR/host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
