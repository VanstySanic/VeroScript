# Array

VeroScript dispone di due forme di array: l'array dinamico `array<T>` e l'array nativo a dimensione fissa `T[N]`. Entrambi supportano l'indicizzazione e l'iterazione su intervalli, ma sono tipi diversi con semantica di runtime diversa.

## Array dinamici

`array<T>` è un contenitore dinamico parametrizzato da un tipo di elemento `T`:

```VeroScript
array<int> values = array<int>();
values.push(10);
values.push(20);

print(values[0]);
print(len(values));
```

È supportata anche l'inizializzazione con parentesi graffe (sia nella forma copy-list sia in quella diretta con parentesi graffe, valutata rigorosamente da sinistra a destra); le forme multi-elemento tra parentesi tonde come `array<int> a(3, 4);` vengono rifiutate:

```VeroScript
array<int> values{1, 2, 3};
```

Le operazioni comuni includono:

| Operazione | Descrizione |
| --- | --- |
| `values[index]` | Legge o modifica un elemento a un determinato indice |
| `values.push(value)` | Aggiunge un elemento in coda e restituisce l'array |
| `values.remove(value)` | Rimuove il primo elemento uguale e restituisce se è stato rimosso |
| `values.remove_at(index)` | Rimuove l'elemento a un determinato indice |
| `values.clear()` | Svuota l'array e restituisce l'array |
| `values.reserve(count)` | Riserva capacità e restituisce l'array |
| `values.capacity()` | Restituisce la capacità corrente |
| `len(values)` | Restituisce il numero di elementi |

Ogni elemento inserito in un `array<T>` deve corrispondere a `T`. Struct e array nativi vengono copiati secondo la semantica per valore al momento dell'inserimento; classi e altri tipi handle mantengono la propria semantica di handle.

Gli array dinamici sono archiviati tramite un handle di contenitore condiviso. Assegnare una variabile `array<T>` a un'altra fa sì che entrambe facciano riferimento allo stesso array dinamico. Costruisci un array indipendente e copiane gli elementi quando occorre una copia indipendente.

## Array nativi a dimensione fissa

Un array nativo colloca la propria lunghezza dopo il tipo dell'elemento e supporta sia `= {...}` sia l'inizializzazione diretta con parentesi graffe (`int numbers[3]{10, 20, 30};`), nonché gli structured binding a singolo livello (`auto [a, b, c] = numbers;`):

```VeroScript
int numbers[3]{10, 20, 30};
```

La lunghezza fa parte del tipo. `int[3]`, `int[4]` e `array<int>` sono tipi diversi. Gli array nativi possono essere campi di struct e possono essere multidimensionali:

```VeroScript
struct GridRow
{
	int cells[3] = {1, 2, 3};
};

int matrix[2][3] = {
	{1, 2, 3},
	{4, 5, 6}
};
```

Un array nativo multidimensionale è composto da array nativi annidati. `len(matrix)` restituisce la lunghezza della prima dimensione e `len(matrix[0])` restituisce la lunghezza della seconda dimensione.

Un tipo di array nativo può avere al massimo 64 dimensioni. Ogni dimensione può contenere al massimo 65.536 elementi e il prodotto appiattito di tutte le dimensioni può contenere al massimo 1.048.576 elementi. Il codice sorgente che supera qualsiasi limite viene rifiutato durante la compilazione.

## Indicizzazione

Gli indici degli array partono da `0`:

```VeroScript
array<string> names = array<string>{"Ada", "Linus"};
string first = names[0];
names[1] = "Grace";
```

Il risultato di un'espressione di indicizzazione ha il tipo dell'elemento. Gli indici non interi (come `string`, `bool` o `double`) vengono rifiutati in fase di compilazione; un indice intero esterno all'intervallo valido dell'array corrente produce un errore di runtime.

## Iterazione su intervalli

Usa `for` con i due punti per iterare su un array. Una normale variabile di ciclo riceve il valore dell'elemento:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Usa una variabile di ciclo per riferimento per modificare gli elementi originali:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Per un array di struct, modificare una variabile di ciclo per valore non aggiorna l'array. Usa `T&` per modificare l'elemento originale. Sia gli array dinamici sia gli array nativi supportano l'iterazione per riferimento.

## Scegliere la forma di array

Usa `T[N]` quando la lunghezza è fissa e fa parte del layout dei dati. Usa `array<T>` quando la lunghezza cambia a runtime o quando servono operazioni come `push` e `remove_at`. Usa `array<T>` quando un contenitore mutabile deve essere condiviso tra funzioni, e un array nativo quando occorre un valore a layout fisso.

`len(values)` e `values.capacity()` restituiscono un `int64` non negativo. Gli indici lineari, `remove_at(index)` e `reserve(count)` accettano `int64`; gli indici devono soddisfare `0 <= index < len(values)` e i conteggi di riserva devono essere non negativi e rientrare nei limiti della piattaforma host. Continuano ad applicarsi i limiti di allocazione. Le regole di conversione controllata sono descritte in [Funzioni incorporate](../standard-library/builtins.md).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/arrays.md) · [de-DE](../../de-DE/language-basics/arrays.md) · [es-ES](../../es-ES/language-basics/arrays.md) · [fr-FR](../../fr-FR/language-basics/arrays.md) · [it-IT](arrays.md) · [ja-JP](../../ja-JP/language-basics/arrays.md) · [ko-KR](../../ko-KR/language-basics/arrays.md) · [pt-BR](../../pt-BR/language-basics/arrays.md) · [ru-RU](../../ru-RU/language-basics/arrays.md) · [zh-CN](../../zh-CN/language-basics/arrays.md) · [zh-TW](../../zh-TW/language-basics/arrays.md)
