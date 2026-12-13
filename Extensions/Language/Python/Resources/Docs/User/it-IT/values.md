# Valori e contenitori Python

`Value` è il confine Python per un valore VeroScript tipizzato esplicitamente.
Usalo quando un'API script richiede una larghezza numerica fissa, un tipo
contenitore, un argomento riferimento mutabile, un handle di oggetto o un valore
che non deve essere dedotto dal tipo runtime di Python.

Ogni `Value` possiede il proprio handle nativo. Le operazioni di sessione e i
callable trattenuti dipendono anche dal ciclo di vita della sessione. I valori
proprietari di oggetti host e i loro protocolli rimangono utilizzabili dopo la
chiusura della sessione di origine; consulta [binding host](host-bindings.md).

## Scalari

```Python
from veroscript import Value

count = Value(4, "int32")
count.value = 5
assert count.value == 5

wide = Value(2.5, "double")
text = Value("hello", "string")
```

Le proprietà `kind`, `type_name` e `value` espongono la rappresentazione
corrente del valore. Usa `clone()` per ottenere un altro handle `Value`
proprietario. Segue la semantica di clonazione del runtime e non promette una
copia profonda. I tipi numerici come `int8`, `uint16`, `int64`, `float` e
`double` rimangono distinti al confine Interop.

`Value(None)` crea un valore VeroScript `null`, e assegnare `None` a un valore
il cui tipo dichiarato non è nullable genera `TypeError`. Un valore null non
equivale a un handle non valido o vuoto.

## Contenitori tipizzati

Le factory dei contenitori richiedono tipi di elemento o chiave/valore. Ciò
rende i contenitori vuoti non ambigui ed evita inferenze di tipo lato Python:

```Python
numbers = Value.array("int", [1, 2, 3])
lookup = Value.map("string", "int", {"one": 1})
ordered = Value.map("string", "int", {"first": 1}, ordered=True)
unique = Value.set("int", [1, 1, 2])
pending = Value.queue("string", ["a"])
urgent = Value.priority_queue("int", [3, 1, 2])
history = Value.stack("int", [1, 2])
window = Value.deque("double", [1.0, 2.0])
channel = Value.channel("int")
```

Le factory supportate sono `array`, `map`, `set`, `queue`, `priority_queue`,
`stack`, `deque` e `channel`. `len`, iterazione, indicizzazione, `get`,
`contains`, `keys`, `values` e `items` espongono un comportamento Python di
sola lettura per i contenitori. Le factory ordinarie `map` e `set` utilizzano
semantica a chiave unica ed elemento unico; usa il runtime VeroScript o un
binding host quando è richiesta una multi-mappa o un multi-insieme.
`to_python()` converte un valore in normali dati Python quando il tipo supporta
tale conversione.

L'iterazione su mappe e insiemi restituisce istantanee proprietarie. Gli
scalari diventano normali valori Python; gli altri elementi hanno handle
`Value` proprietari indipendenti. L'ordine di una mappa o di un insieme
ordinario non è specificato; una mappa ordinata preserva l'ordine di primo
inserimento. L'attuale superficie dei valori Python non fornisce
intenzionalmente la mutazione write-through degli elementi dei contenitori;
muta tramite una funzione VeroScript o un callback host.

I canali utilizzano `send(value)`, `try_send(value)`, `send_for(value, timeout_ms)`,
`receive()`, `try_receive()`, `receive_for(timeout_ms)` e `close_channel()`.
`try_send` e `send_for` restituiscono `bool`; i metodi di ricezione non
bloccanti e temporizzati restituiscono un valore o `None`. `count` segnala il
numero corrente di elementi in attesa, `channel_capacity` segnala la capacità
configurata e `channel_closed` indica se il canale è chiuso. Una ricezione
bloccante rilascia il GIL. Il tipo di elemento deve essere supportato dal
contratto runtime dei canali.

## Riferimenti mutabili

Dichiara un parametro host con `HostParameter`:

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"bump",
		lambda value: setattr(value, "value", value.value + 1),
		parameters=(HostParameter("int", by_ref=True),),
	)
	session.load_source("int main() { int x = 4; bump(x); print(x); return 0; }", "ref.vs")
	value = Value(4, "int32")
	session.call("bump", value)
	assert value.value == 5
```

`by_ref=True` contrassegna un riferimento script mutabile; `const_ref=True`
contrassegna un riferimento di sola lettura. Un parametro non può impostare
entrambi i flag. La riscrittura del riferimento segue il contratto runtime del
core e non avviene dopo una chiamata fallita o un'uscita esplicita.

## Oggetti e callable

`Session.construct` restituisce un `Value` contenente un oggetto script o host.
`get_field`, `set_field` e `call_method` operano su quel valore. Un valore
funzione script può essere trattenuto finché la sessione proprietaria rimane
aperta:

```Python
from veroscript import Session

with Session() as session:
	session.load_source("""
int add(int left, int right) { return left + right; }
function(int, int)->int make_callback() { return add; }
void main() {}
""", "callback.vs")
	function_value = session.call("make_callback")
	with session.retain_callable(function_value) as callback:
		result = callback(20, 22)
		assert result == 42
```

I callable trattenuti espongono `closed` e `is_valid` affinché un host possa
distinguere un wrapper chiuso esplicitamente da un callable il cui target
script non è più valido. Sono confinati al thread creatore per impostazione
predefinita. `weak_this=True` evita di trattenere il ricevitore quando il
callable è un metodo, ma il chiamante deve poi gestire un ricevitore scaduto in
base al risultato runtime.

## Ciclo di vita ed errori

Le istanze `Value` possiedono i propri handle nativi, che vengono rilasciati
alla distruzione degli oggetti Python. Il context manager è disponibile per
sessioni e callable trattenuti; un `Value` non dispone di un metodo pubblico
`close()` separato. Un valore restituito da un'operazione di sessione è di
proprietà del chiamante. `TypeMismatchError` indica che il valore Python o il
tipo dichiarato non corrisponde al contratto dei valori VeroScript.

I valori host Python proprietari trattengono i propri callback di clone/uguaglianza/hash finché rimangono vivi, anche se i callback formano un ciclo di riferimenti o la sessione di origine viene chiusa. La pulizia automatica della sessione sul proprio thread creatore preserva questi protocolli attivi. Usa un context manager di sessione per una pulizia deterministica; chiudi la sessione sul proprio thread creatore prima di passare il valore finale a un altro thread.

`count`, `channel_capacity` e `channel_closed` sono proprietà di sola lettura, senza parentesi. L'esempio completo seguente riesce senza output.

```Python
from veroscript import Value

channel = Value.channel("int", 1)
assert channel.channel_capacity == 1 and not channel.channel_closed
assert channel.try_send(42)
assert channel.count == 1
assert channel.receive() == 42
channel.close_channel()
assert channel.channel_closed
```

## Tipi numerici esatti

`RuntimeCapabilities.NUMERICS` identifica il supporto Core per bigint/rational.
Questi valori rimangono istanze `Value` opache con `kind == "host_object"`;
`NumericKind(value.numeric_kind)` verifica `BIGINT`, `RATIONAL` o `NONE`.
Vengono passati agli script e ai callback host come `Value`, senza conversione
automatica in interi o float Python.

`session.numerics.bigint(text)`, `rational(text)` e
`parse(text, NumericKind.BIGINT)` analizzano testo esplicito. `to_text(value)`
restituisce il testo canonico. `convert(value, type_name, exact_float=False)`
restituisce un `Value` che preserva il tipo intero fisso, `float` o `double`
richiesto; overflow e conversione inesatta con `exact_float=True` generano un
errore.

```Python
from veroscript import Backend, NumericKind, Session

with Session(backend=Backend.VM) as session:
	numerics = session.numerics
	integer = numerics.bigint("18446744073709551615")
	assert integer.numeric_kind == NumericKind.BIGINT
	assert numerics.convert(integer, "uint64").value == 18446744073709551615
	assert numerics.to_text(numerics.rational("6/18")) == "1/3"
```

`Session.set_numeric_limits` accetta gli argomenti con parola chiave
`max_value_bits`, `max_input_bytes`, `max_output_bytes`, `max_scratch_bytes` e
`max_work_units`. Zero seleziona i valori predefiniti finiti del Core. Questi
budget operativi non limitano la memoria totale del processo. Le operazioni
numeriche della sessione richiedono una sessione inattiva sul proprio thread
creatore. All'interno di un callback host usa `current_numerics()` per il
contesto attivo in prestito; i suoi metodi falliscono fuori da un callback
attivo. Le operazioni numeriche native rilasciano il GIL. L'output standalone
Python AOT non supporta bigint/rational.

## Proprietà dei valori dipendenti dal modulo

Consulta [Interop SDK — Proprietà dei valori dipendenti dal modulo](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#value-domain-confinement).

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/values.md) · [de-DE](../de-DE/values.md) · [es-ES](../es-ES/values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](../pt-BR/values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
