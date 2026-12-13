# 04: Funzioni e raccolte

Quando `main` inizia a crescere, estrarre codice con una responsabilità chiara è di solito più utile che aggiungere altri commenti. Questo tutorial scrive una funzione somma e memorizza un numero variabile di valori in `array<int>`.

## Passaggio 1: scrivere una funzione somma

```VeroScript
int sum(array<int> values)
{
	int result = 0;
	for (int value : values)
	{
		result = result + value;
	}
	return result;
}

int main()
{
	array<int> values = array<int>();
	values.push(10);
	values.push(20);
	values.push(30);

	print("sum={}", sum(values));
	return 0;
}
```

Una dichiarazione di funzione specifica tipo di ritorno, nome e parametri. `sum` riceve un `array<int>` e restituisce un `int`.

## Passaggio 2: far crescere la raccolta

`array<int>()` crea un array dinamico vuoto e `push` aggiunge un elemento alla fine. Si può anche usare l'inizializzazione tra graffe:

```VeroScript
int main()
{
	array<int> values = array<int>{10, 20, 30};

	values.push(40);
	for (int& value : values)
	{
		value = value + 1;
	}

	print("size={}", len(values));
	print("first={}", values[0]);
	return 0;
}
```

Il normale ciclo range-for `for (int value : values)` riceve una copia dell'elemento. Aggiungere `&` crea un alias dell'elemento, così le modifiche vengono scritte nel contenitore.

## Passaggio 3: usare un parametro predefinito

```VeroScript
void print_values(array<int> values, string label = "values")
{
	print(label);
	for (int value : values)
	{
		print(value);
	}
}

int main()
{
	array<int> values = array<int>{1, 2, 3};
	print_values(values);
	print_values(values, "numbers");
	return 0;
}
```

I parametri predefiniti consentono ai chiamanti di omettere configurazioni comuni. Il valore predefinito deve essere compatibile con il tipo del parametro.

## Scegliere un contenitore

Iniziare con `array<T>` per dati ordinati ed espandibili. Valutare `map<K, V>` per la ricerca per chiave e `set<T>` per l'unicità. Non aggiungere un contenitore più complesso prima che il modello di accesso lo richieda.

## Esercizi

1. Scrivere una funzione `average` che restituisca `0.0` per un array vuoto.
2. Scrivere una funzione che sostituisca ogni valore negativo con `0` usando un ciclo range-for con alias.
3. Memorizzare i punteggi in `map<string, int>` e stampare il punteggio per un nome.

Vedere [`examples/dynamic_array.vs`](../../../../../VeroScript/Resources/Scripts/examples/dynamic_array.vs) e [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs). La pagina [Tipi di dati](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/data-types.md) riassume i contenitori disponibili.

Successivo: [Struct, classi e interfacce](05-structs-classes-and-interfaces.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/language/04-functions-and-collections.md) · [de-DE](../../de-DE/language/04-functions-and-collections.md) · [es-ES](../../es-ES/language/04-functions-and-collections.md) · [fr-FR](../../fr-FR/language/04-functions-and-collections.md) · [it-IT](04-functions-and-collections.md) · [ja-JP](../../ja-JP/language/04-functions-and-collections.md) · [ko-KR](../../ko-KR/language/04-functions-and-collections.md) · [pt-BR](../../pt-BR/language/04-functions-and-collections.md) · [ru-RU](../../ru-RU/language/04-functions-and-collections.md) · [zh-CN](../../zh-CN/language/04-functions-and-collections.md) · [zh-TW](../../zh-TW/language/04-functions-and-collections.md)
