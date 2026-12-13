# 06: Riferimenti, ritorni per riferimento e catture lambda

Questo tutorial usa alcuni piccoli programmi eseguibili per spiegare la differenza tra un alias di un valore esistente e una closure che condivide lo stato esterno. I riferimenti sono utili per modificare sul posto un oggetto o un elemento esistente; le catture lambda determinano il modo in cui una closure conserva un binding contenitore.

## Passaggio 1: creare un alias di riferimento locale

```VeroScript
int main()
{
	int score = 40;
	int& alias = score;
	alias += 2;

	print("score={}, alias={}", score, alias);
	return 0;
}
```

`alias` non è un secondo intero. È un alias di riferimento per `score`, quindi scrivere tramite `alias` modifica `score`. Un riferimento non può essere riassociato a un altro intero dopo l'inizializzazione; usare una variabile ordinaria quando serve un valore indipendente.

## Passaggio 2: passare un riferimento a una funzione

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	int value = 40;
	add_one(&value);
	print(value);
	return 0;
}
```

`int&` dichiara un parametro riferimento scrivibile. La chiamata usa `&value` per rendere esplicita l'operazione di aliasing. Per l'accesso in sola lettura, usare `const int&`: evita una copia impedendo alla funzione di mutare l'oggetto tramite quel riferimento.

## Passaggio 3: restituire un riferimento scrivibile

Un riferimento può anche essere il valore di ritorno di una funzione, ma l'oggetto restituito deve continuare a esistere dopo il termine della chiamata:

```VeroScript
int counter = 1;

int& counter_ref()
{
	return counter;
}

int main()
{
	counter_ref() += 4;
	int& alias = counter_ref();
	alias += 1;
	print(counter);
	return 0;
}
```

Questo restituisce la variabile globale `counter`, così il chiamante può continuare a modificarla tramite il risultato. Non restituire un riferimento a una normale variabile locale: quella variabile è uscita dal proprio scope al ritorno della funzione. Anche gli elementi di un contenitore e i membri di un oggetto possono essere restituiti per riferimento finché il loro proprietario resta valido.

## Passaggio 4: modificare un contenitore tramite iterazione per riferimento

```VeroScript
int main()
{
	array<int> values = array<int>();
	values.push(1);
	values.push(2);

	for (int& value : values)
	{
		value += 10;
	}

	print(values[0]);
	print(values[1]);
	return 0;
}
```

`for (int& value : values)` rende `value` un alias per ciascun elemento dell'array, quindi le assegnazioni nel ciclo scrivono nell'array. Senza `&`, la variabile del ciclo riceve un valore e le modifiche non si riflettono sul contenitore. Passare un elemento per indice usa la stessa forma esplicita, ad esempio `add_one(&values[0])`.

## Passaggio 5: far catturare a una lambda lo stato esterno

```VeroScript
function() -> int make_counter()
{
	int running = 40;
	return [&]() -> int
	{
		running++;
		return running;
	};
}

int main()
{
	function() -> int next = make_counter();
	print(next());
	print(next());
	return 0;
}
```

`[&]` cattura per riferimento le variabili locali contenitrici utilizzate. VeroScript promuove un binding locale catturato in spazio di archiviazione condiviso sicuro, così dopo il ritorno di `make_counter`, `next` può ancora accedere e modificare `running` in sicurezza.

Se solo una variabile necessita di mutazione condivisa, scrivere `[&running]`. Per una politica mista, usare `[=, &running]` affinché le altre variabili siano catturate per valore mentre solo `running` è catturata per riferimento.

## Passaggio 6: catturare il ricevitore di una funzione membro

La cattura del ricevitore segue la semantica propria del tipo:

```VeroScript
class Counter
{
public:
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

struct Snapshot
{
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

int main()
{
	Counter counter = Counter();
	counter.value = 1;
	function() -> int live = counter.getter();
	counter.value = 2;

	Snapshot snapshot = Snapshot();
	snapshot.value = 3;
	function() -> int copied = snapshot.getter();
	snapshot.value = 4;

	print(live());
	print(copied());
	return 0;
}
```

La closure di classe trattiene l'oggetto e stampa `2`; la closure di struct mantiene uno snapshot per valore e stampa `3`. Una lambda senza catture `[]` non può accedere a `this`.

## Come scegliere

- Usare un valore ordinario o una cattura per valore quando serve una copia indipendente.
- Usare un parametro riferimento scrivibile quando una funzione deve modificare un valore posseduto dal chiamante.
- Usare una variabile di ciclo range-for per riferimento quando un ciclo deve aggiornare sul posto gli elementi di un contenitore.
- Usare una cattura per riferimento quando una closure restituita deve continuare a condividere stato esterno mutabile.
- Valutare `const T&` per accesso in sola lettura senza copiare un oggetto grande, assicurandosi che l'oggetto referenziato resti in vita abbastanza a lungo.

## Esercizi

1. Scrivere `swap_values(int& left, int& right)` e chiamarla con `swap_values(&a, &b)`.
2. Usare un ciclo range-for per riferimento su `array<int>` per moltiplicare ogni elemento per `2`.
3. Aggiungere un `step` catturato per valore a `make_counter` e implementare la politica `[=, &running]`.
4. Provare a restituire un riferimento a una normale variabile locale, leggere la diagnostica di `--check` e modificarlo per restituire una globale o un membro ancora valido.
5. Modificare `Counter` per mutarne il campo dopo la creazione della closure, poi confrontare con il risultato della struct.

Vedere [Riferimenti e semantica dei riferimenti](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/references.md) e [Lambda e valori funzione](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/lambdas.md) per le regole complete. Esempi eseguibili: [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs), [`examples/reference_returns.vs`](../../../../../VeroScript/Resources/Scripts/examples/reference_returns.vs) e [`examples/lambda.vs`](../../../../../VeroScript/Resources/Scripts/examples/lambda.vs).

Successivo: [Moduli, importazioni e preprocessore](07-modules-and-preprocessor.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/language/06-references-and-captures.md) · [de-DE](../../de-DE/language/06-references-and-captures.md) · [es-ES](../../es-ES/language/06-references-and-captures.md) · [fr-FR](../../fr-FR/language/06-references-and-captures.md) · [it-IT](06-references-and-captures.md) · [ja-JP](../../ja-JP/language/06-references-and-captures.md) · [ko-KR](../../ko-KR/language/06-references-and-captures.md) · [pt-BR](../../pt-BR/language/06-references-and-captures.md) · [ru-RU](../../ru-RU/language/06-references-and-captures.md) · [zh-CN](../../zh-CN/language/06-references-and-captures.md) · [zh-TW](../../zh-TW/language/06-references-and-captures.md)
