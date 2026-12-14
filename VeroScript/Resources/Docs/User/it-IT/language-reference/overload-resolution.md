# Risoluzione degli overload

Quando più funzioni, metodi o operatori condividono lo stesso nome in uno scope, il compilatore seleziona un candidato chiamabile in base al contesto della chiamata.

## Funzioni candidate

La risoluzione degli overload raccoglie prima i candidati per nome e forma di chiamata, quindi verifica:

- se il numero di argomenti corrisponde;
- se i tipi degli argomenti soddisfano le regole di conversione dei parametri;
- se le regole di binding per riferimento (`T&`, `const T&` e marcatori espliciti opzionali `&x`) sono soddisfatte;
- se gli argomenti di tipo/valore generici possono essere dedotti e se tutti i vincoli `where`, abbreviazioni di concept e clausole `requires` in coda sono soddisfatti;
- se gli argomenti predefiniti possono riempire le posizioni finali omesse.

Il tipo di ritorno normalmente non è sufficiente per distinguere overload con lo stesso nome:

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

Quando vengono forniti gli argomenti, il compilatore seleziona il candidato migliore utilizzando i loro tipi e le conversioni disponibili. Se nessun candidato corrisponde o se più candidati corrispondono allo stesso livello, la compilazione segnala una diagnostica.

Durante la corrispondenza dei candidati vengono considerate le conversioni implicite, incluse le conversioni numeriche compatibili e i costruttori di conversione a singolo valore non `explicit`. Un costruttore `explicit` non è candidato per un'assegnazione ordinaria o una conversione di argomento; richiedilo tramite costruzione diretta o `cast<T>`. Il compilatore non concatena più conversioni definite dall'utente.

## Parametri per riferimento

Le chiamate ordinarie associano automaticamente i parametri per riferimento; un argomento esplicito `&x` richiede un parametro per riferimento e rifiuta parametri per valore o temporanei:

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // selects int& (writable lvalue prefers T& over const T&)
```

Più overload ammissibili vengono confrontati a coppie mediante dominanza di Pareto: un candidato vince se non è peggiore su nessun parametro ed è strettamente migliore su almeno uno:

- **Singolo parametro dello stesso tipo preferisce per valore**: quando `f(T)` e `f(T&)` (o `f(const T&)`) hanno corrispondenze altrettanto esatte su un singolo parametro, `f(x)` seleziona `f(T)` per valore (e anche un temporaneo preferisce `f(T)` rispetto a `f(const T&)`); scrivi `f(&x)` per selezionare `f(T&)`. Quando sono ammissibili solo `f(T&)` e `f(const T&)`, un lvalue mutabile preferisce `f(T&)` e un lvalue in sola lettura preferisce `f(const T&)`. Entrambi prevalgono sulle conversioni numeriche implicite (ad esempio, `f(int&)` prevale su `f(double)` per una variabile `int` `a`; scrivi `f(cast<double>(a))` per selezionare `f(double)`).
- **Vera ambiguità multiparametro**: quando parametri diversi favoriscono candidati diversi (ad esempio `f(int, int&)` rispetto a `f(int&, int)` chiamati come `f(a, b)`), nessun candidato domina su tutti i parametri e la chiamata viene rifiutata come genuinamente ambigua; disambigua con `f(a, &b)` o `f(&a, b)`.
- **Il marcatore `&x` nel punto di chiamata non si applica agli operatori**: `&x` esplicito è un marcatore di argomento valido solo per chiamate di funzioni, metodi e costruttori, mai per espressioni di operatori (`a + b`, `a[i]`).

## Overload generici

Un candidato generico è ammissibile solo quando i suoi argomenti di tipo possono essere determinati, i suoi vincoli sono soddisfatti e i suoi parametri possono accettare gli argomenti:

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

Fornisci argomenti di tipo espliciti o adegua i parametri quando l'inferenza è ambigua.

## Overload degli operatori

Gli overload degli operatori seguono le stesse regole di corrispondenza dei candidati secondo Pareto (incluse la preferenza per valore su singolo operando rispetto alla vera ambiguità multi-operando quando operandi diversi favoriscono candidati diversi), senza il marcatore `&x` nel punto di chiamata. Un operatore membro include l'oggetto corrente implicito, mentre un operatore non membro utilizza operandi espliciti; i relativi tipi di parametro e di ritorno devono soddisfare le regole di implementazione dell'operatore. Consulta [Operatori](../language-basics/operators.md) per le dichiarazioni.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
