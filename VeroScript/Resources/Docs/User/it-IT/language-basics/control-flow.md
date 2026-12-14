# Flusso di controllo

Le istruzioni di controllo del flusso determinano l'ordine di esecuzione delle istruzioni. VeroScript supporta condizioni, cicli, `switch`, salti e ritorni di funzione.

## `if`

`if` seleziona un blocco in base a una condizione. `else if` ed `else` sono facoltativi:

```VeroScript
if (score >= 60)
{
	print("pass");
}
else if (score >= 0)
{
	print("fail");
}
else
{
	print("invalid score");
}
```

La condizione deve essere un'espressione valutabile secondo le regole booleane del linguaggio. Le parentesi graffe sono consigliate anche per una singola istruzione perché rendono espliciti i confini del ramo.

### Inizializzazione nella condizione (`if` / `switch` / `if constexpr`)

`if`, `switch` e `if constexpr` supportano un'istruzione di inizializzazione facoltativa prima della condizione, separata da `;`:

```VeroScript
int compute(int x)
{
	if (int doubled = x * 2; doubled > 5)
	{
		return doubled;
	}
	else
	{
		return doubled + 1;
	}
}

int main()
{
	assert(compute(3) == 6);
	switch (int code = 2; code)
	{
	case 2:
		{
			assert(code == 2);
			break;
		}
	default:
		{
			assert(false);
			break;
		}
	}
	if constexpr (constexpr int n = 3; n > 0)
	{
		assert(n == 3);
	}
	return 0;
}
```

L'ambito dell'inizializzatore copre la condizione e tutti i rami (`else if`/`else` o il corpo dello `switch`) e termina immediatamente dopo l'istruzione. Sono consentite dichiarazioni (inclusi `auto`, riferimenti, gruppi dello stesso tipo e structured binding) e assegnazioni; `if constexpr (init; cond)` richiede un inizializzatore `constexpr` a tempo di compilazione e una condizione costante. Inizializzatori vuoti, condizioni vuote e punti e virgola extra vengono rifiutati.

## `while`

`while` verifica la propria condizione prima di ogni iterazione:

```VeroScript
int count = 3;
while (count > 0)
{
	print(count);
	count -= 1;
}
```

Se la condizione è inizialmente falsa, il corpo del ciclo non viene eseguito.

## `do ... while`

`do` esegue il proprio corpo una volta prima di verificare la condizione. Il punto e virgola finale è obbligatorio:

```VeroScript
int count = 0;
do
{
	count += 1;
}
while (count < 3);
```

La condizione deve essere di tipo `bool`. Un `continue` nel corpo passa alla verifica della condizione, mentre un `break` esce dal ciclo.

## `for`

Un'istruzione `for` tradizionale contiene un inizializzatore, una condizione e un'espressione di iterazione:

```VeroScript
for (int i = 0; i < 10; ++i)
{
	print(i);
}
```

Una variabile dichiarata nell'inizializzatore ha lo scope dell'istruzione `for`. La condizione e l'espressione di iterazione possono essere omesse, ma il ciclo deve comunque avere una chiara condizione di terminazione.

Le clausole di inizializzazione e di iterazione possono contenere ciascuna un elenco di espressioni separate da virgola, valutate da sinistra a destra. Questa è una funzionalità specifica delle clausole `for`; VeroScript non fornisce un operatore virgola generico. L'inizializzatore può anche utilizzare un gruppo di dichiarazioni dello stesso tipo come `int index = 0, end = 3`; i nomi diventano visibili da sinistra a destra e hanno lo scope dell'istruzione `for`.

## Cicli basati su intervalli

I cicli basati su intervalli usano `:` per iterare su un array o un contenitore:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Usa una variabile di ciclo per riferimento per modificare gli elementi sul posto:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Anche i contenitori mappa supportano forme di ciclo chiave/valore; vedi il riferimento dei contenitori per le forme esatte.

## `break` e `continue`

`break` esce dal ciclo o dallo `switch` più interno che lo racchiude. `continue` salta il resto dell'iterazione corrente e si applica al ciclo più interno che lo racchiude; uno `switch` non è una destinazione valida per `continue`:

```VeroScript
for (int value : values)
{
	if (value < 0)
	{
		continue;
	}
	if (value == 100)
	{
		break;
	}
	print(value);
}
```

## `switch`

`switch` seleziona un `case` in base a un'espressione. L'implementazione corrente accetta interi, enum, stringhe e stringhe wide come valori di switch:

```VeroScript
switch (state)
{
case 0:
	{
		print("off");
		break;
	}
case 1:
	{
		print("on");
		break;
	}
default:
	{
		print("unknown");
		break;
	}
}
```

VeroScript non consente il fallthrough implicito. Usa `fallthrough` esplicitamente quando l'esecuzione deve proseguire nel `case` successivo:

```VeroScript
switch (value)
{
case 1:
	{
		print("one");
	}
	fallthrough;
case 2:
	{
		print("one or two");
		break;
	}
default:
	{
		break;
	}
}
```

`fallthrough;` deve essere l'ultima istruzione diretta del proprio `case`. Quando raggruppi il contenuto del ramo tra parentesi graffe, posizionalo dopo quel blocco, al di fuori di blocchi annidati, condizioni o cicli.

<a id="exceptions"></a>

## Eccezioni

VeroScript separa le eccezioni di script dai guasti del motore e del runtime. `throw expression;` solleva qualsiasi valore di script diverso da `void`. Un'istruzione `try` deve trovarsi all'interno di una funzione e deve contenere almeno una clausola `catch` o `finally`:

```VeroScript
int main()
{
	try
	{
		throw "failed";
	}
	catch (const string& message)
	{
		print(message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

Le clausole `catch` vengono verificate nell'ordine presente nel sorgente. Un gestore tipizzato può essere scritto come `catch (Type name)`, `catch (const Type& name)` o `catch (Type& name)`. Il nome del binding può essere omesso, come in `catch (Type)`. `catch (...)` accetta qualsiasi eccezione di script, non ha binding e deve essere l'ultima clausola `catch`. Un gestore tipizzato corrisponde al tipo del valore lanciato; i gestori per classi e interfacce accettano anche un oggetto derivato o implementante assegnabile. Non vengono eseguite conversioni numeriche per far corrispondere un `catch`.

Un binding per valore è una copia. Un binding per riferimento osserva il valore originale, quindi modificare un riferimento scrivibile influisce sul valore che può essere propagato. Un `throw;` senza espressione è valido solo all'interno di un gestore `catch` e rilancia l'oggetto eccezione originale, non una copia per valore modificata. Un valore lanciato si propaga lungo lo stack delle chiamate finché non viene trovato un gestore corrispondente.

`finally` può seguire i gestori oppure comparire senza alcun `catch`. Viene eseguito quando il controllo lascia il blocco `try` o `catch` protetto, inclusi il completamento normale, `return`, i trasferimenti di ciclo, la propagazione delle eccezioni di script e la propagazione dei guasti di runtime. I trasferimenti non locali in uscita da `finally`, come `return`, `goto` o un `break`/`continue` rivolto a un ciclo esterno, vengono rifiutati dal compilatore.

Sono consentiti cicli e blocchi `try`/`catch` annidati all'interno di `finally`. Un'eccezione catturata al loro interno lascia intatto il `return` o l'eccezione esterna in sospeso. Un'eccezione di script non catturata che esce da `finally` sostituisce quel trasferimento in sospeso e si propaga a un gestore esterno. Queste regole valgono anche quando la pulizia invoca un distruttore che richiama nuovamente codice di script.

I guasti del motore/runtime non sono valori di script e non possono essere assorbiti da `catch (...)`. Un `assert` fallito rientra tra questi errori di runtime; `finally` viene comunque eseguito durante la propagazione del guasto.

## `goto` ed etichette

Un'etichetta è costituita da un nome seguito da due punti. `goto` salta a quell'etichetta:

```VeroScript
int main()
{
	goto done;

	print("not reached");

	done:
	print("done");
}
```

Riserva `goto` ai casi di controllo di flusso locale che ne traggono reale beneficio; salti eccessivi rendono una funzione più difficile da analizzare.

## `return`

`return` termina la funzione corrente. Una funzione non `void` deve restituire un valore compatibile con il proprio tipo dichiarato su ogni percorso raggiungibile di uscita normale; il compilatore analizza in modo uniforme a tempo di compilazione rami, cicli, `switch` (`break` e `fallthrough;` esplicito), etichette `goto` e `try`/`catch`/`finally`. `int main()` restituisce implicitamente `0` se la sua uscita normale è raggiungibile senza un `return` esplicito. Una funzione `void` può terminare con `return` senza espressione:

```VeroScript
int square(int value)
{
	return value * value;
}

void log_done()
{
	print("done");
	return;
}
```

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/control-flow.md) · [de-DE](../../de-DE/language-basics/control-flow.md) · [es-ES](../../es-ES/language-basics/control-flow.md) · [fr-FR](../../fr-FR/language-basics/control-flow.md) · [it-IT](control-flow.md) · [ja-JP](../../ja-JP/language-basics/control-flow.md) · [ko-KR](../../ko-KR/language-basics/control-flow.md) · [pt-BR](../../pt-BR/language-basics/control-flow.md) · [ru-RU](../../ru-RU/language-basics/control-flow.md) · [zh-CN](../../zh-CN/language-basics/control-flow.md) · [zh-TW](../../zh-TW/language-basics/control-flow.md)
