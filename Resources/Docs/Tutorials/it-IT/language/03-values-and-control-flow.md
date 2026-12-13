# 03: Valori, condizioni e cicli

Questo tutorial combina variabili, tipi statici, diramazioni e ripetizione in un piccolo calcolatore di punteggi. L'obiettivo è imparare a suddividere un problema in stato, decisioni e azioni ripetute.

## Passaggio 1: preparare lo stato

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	print("total={}", total);
	return 0;
}
```

`total` e `count` sono entrambi `int`. `i` esiste solo all'interno del ciclo `for`; uno scope locale evita che lo stato temporaneo si propaghi a codice non correlato.

## Passaggio 2: aggiungere una decisione

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	if (total >= 15)
	{
		print("pass: {}", total);
	}
	else
	{
		print("retry: {}", total);
	}
	return 0;
}
```

La condizione di `if` deve produrre un risultato booleano. I confronti producono `bool`; usare confronti espliciti invece di affidarsi al fatto che un intero venga trattato come condizione.

## Passaggio 3: spostare i dati in un array

```VeroScript
int main()
{
	int scores[4] = {72, 88, 91, 65};
	int total = 0;

	for (int i = 0; i < len(scores); i = i + 1)
	{
		total = total + scores[i];
	}

	double average = to_double(total) / len(scores);
	print("average={}", average);
	return 0;
}
```

`scores` è un array nativo a dimensione fissa. I suoi indici partono da `0` e `len(scores)` ne restituisce la lunghezza. Usare `array<int>` quando il numero di elementi deve cambiare a runtime.

## Passaggio 4: usare letterali frazionari

La parte intera può essere omessa in un letterale in virgola mobile quando `.` è immediatamente seguito da una cifra decimale. Il suffisso determina comunque il tipo di archiviazione: `.5f` è un `float`, mentre `.5` e `.5e2` sono valori `double`.

```VeroScript
int main()
{
	float ratio = .5f;
	double half = .5;
	double fifty = .5e2;

	print("ratio={}, half={}, fifty={}", ratio, half, fifty);
	return 0;
}
```

`0.5f` e `.5f` hanno lo stesso valore e lo stesso tipo. Mantenere la cifra decimale dopo il punto; un `.` isolato continua a essere usato per l'accesso ai membri.

## Passaggio 5: gestire un'eccezione dello script

Usare `throw` per un errore che lo script può descrivere e recuperare. Il valore dell'eccezione può attraversare una chiamata di funzione ed essere gestito da un `catch` corrispondente. `finally` serve alla pulizia che deve essere eseguita sia in caso di successo sia in caso di uscita tramite eccezione:

```VeroScript
void validate_score(int score)
{
	if (score < 0)
	{
		throw "score must not be negative";
	}
}

int main()
{
	try
	{
		validate_score(-1);
	}
	catch (const string& message)
	{
		print("handled: {}", message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

Questo stampa il messaggio gestito e poi `cleanup`. Usare un gestore tipizzato quando il tipo dell'eccezione è rilevante; usare `catch (...)` solo come fallback finale. Un `throw;` senza espressione dentro un gestore rilancia il valore originale.

Per un esempio completo sulle eccezioni, vedere [`examples/exceptions.vs`](../../../../../VeroScript/Resources/Scripts/examples/exceptions.vs).

## Passaggio 6: verificare un invariante con `assert`

`assert(condition[, message])` è un controllo a runtime. La condizione deve essere `bool` e il messaggio facoltativo deve essere `string`:

```VeroScript
int main()
{
	int total = 15;
	assert(total >= 0, "total must be non-negative");
	print("ready");
	return 0;
}
```

Una condizione vera prosegue senza output. Una condizione falsa segnala un errore a runtime e interrompe l'esecuzione corrente; non è un'eccezione dello script, quindi `catch (...)` non può gestirla.

## Passaggio 7: dichiarare prima di assegnare (assegnazione definita)

Una variabile locale mutabile con tipo esplicito può essere dichiarata senza inizializzatore quando ogni percorso del flusso di controllo assegna un valore prima della prima lettura:

```VeroScript
int select_grade(int total)
{
	int tier;
	if (total >= 15)
	{
		tier = 1;
	}
	else
	{
		tier = 2;
	}
	return tier; // valid: both branches assign tier
}
```

Se un qualsiasi ramo lascia `tier` non assegnata (ad esempio omettendo il ramo `else` e leggendo `tier`), la compilazione fallisce con un errore di assegnazione definita. Le variabili locali `const`, `auto` e i riferimenti richiedono comunque un inizializzatore alla dichiarazione. Vedere [`examples/definite_assignment.vs`](../../../../../VeroScript/Resources/Scripts/examples/definite_assignment.vs) per esempi di rami costanti e costruzione di struct alla prima assegnazione.

## I concetti di flusso di controllo utilizzati

- `if` sceglie un percorso in base a una condizione.
- `for` ripete il lavoro con inizializzazione, condizione e incremento espliciti.
- `try`/`catch` gestisce valori script sollevati da `throw`, mentre `finally` esegue la pulizia.
- `assert` verifica un invariante booleano e segnala un errore runtime quando fallisce.
- `return` esce da una funzione con un risultato; il tutorial successivo ne farà ampio uso.

## Esercizi

1. Calcolare il punteggio più alto e quello più basso.
2. Contare solo i punteggi maggiori o uguali a `60`.
3. Sostituire l'array fisso con `array<int>` e usare l'iterazione basata su intervallo.
4. Sostituire un letterale decimale come `0.5` con `.5`, poi usare `.5f` dove è richiesto un valore `float`.
5. Aggiungere un `catch` tipizzato e un blocco `finally` a una funzione che rifiuta un punteggio negativo.
6. Aggiungere un `assert` con un messaggio per un invariante nel proprio calcolo dei punteggi.

Per un esempio completo sugli array, vedere [`examples/arrays.vs`](../../../../../VeroScript/Resources/Scripts/examples/arrays.vs). Le pagine di riferimento sono [Variabili](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/variables.md), [Flusso di controllo](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/control-flow.md) e [Array](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/arrays.md).

Successivo: [Funzioni e raccolte](04-functions-and-collections.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/language/03-values-and-control-flow.md) · [de-DE](../../de-DE/language/03-values-and-control-flow.md) · [es-ES](../../es-ES/language/03-values-and-control-flow.md) · [fr-FR](../../fr-FR/language/03-values-and-control-flow.md) · [it-IT](03-values-and-control-flow.md) · [ja-JP](../../ja-JP/language/03-values-and-control-flow.md) · [ko-KR](../../ko-KR/language/03-values-and-control-flow.md) · [pt-BR](../../pt-BR/language/03-values-and-control-flow.md) · [ru-RU](../../ru-RU/language/03-values-and-control-flow.md) · [zh-CN](../../zh-CN/language/03-values-and-control-flow.md) · [zh-TW](../../zh-TW/language/03-values-and-control-flow.md)
