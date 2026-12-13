# 17: Valori opzionali, riferimenti deboli e handle struct condivisi

Questo tutorial costruisce un piccolo esempio di condivisione dello stato usando i tipi di utilità forniti dal compilatore di VeroScript. Imparerai quando usare `optional<T>`, `weak<T>`, `handle<T>` e `pair<T, U>`, e come differiscono le loro regole di valore e proprietà.

`shared<T>` è la grafia consigliata di `handle<T>`; entrambi i nomi indicano esattamente lo stesso tipo, anche dentro contenitori, funzioni generiche e `weak<T>`. `std::shared<T>` e `std::handle<T>` usano quella stessa identità. `shared<T>()` esplicito costruisce un wrapper non nullo; assegnare `nullptr` azzera un handle. Per un payload struct, la costruzione copia il valore nel wrapper, mentre copiare un handle condiviso preserva l'identità. `weak<shared<T>>` osserva il wrapper; `lock()` restituisce un handle forte allo stesso oggetto oppure `nullptr` dopo la scadenza. Verificare il risultato di `lock()` prima di accedere a `.value`. La grafia `shared` è un alias di tipo integrato riservato, non una parola chiave sintattica. Come nelle regole generiche morbide esistenti, un `handle<T>` dichiarato dall'utente con arietà corrispondente fornisce il tipo dietro entrambe le grafie.

## Obiettivo

Al termine sarai in grado di:

- rappresentare un risultato potenzialmente assente senza usare un valore sentinella;
- osservare una classe senza mantenerla in vita;
- condividere un payload struct tramite un handle di classe;
- distinguere gli snapshot di voci di mappa dalle viste di voce scrivibili.

Il riferimento completo è [Tipi di utilità di valore](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/value-utility-types.md). Eseguire ogni esempio con `--check` prima di eseguirlo.

## Passaggio 1: rappresentare un risultato opzionale

Usare `optional<T>()` per un risultato vuoto e `optional<T>(value)` per un risultato contenente un valore. Verificare `has_value()` prima di chiamare `get()`:

```VeroScript
optional<int> find_score(bool available)
{
	if (available)
	{
		return optional<int>(95);
	}
	return optional<int>();
}

int main()
{
	optional<int> missing = find_score(false);
	print(missing.value_or(0));

	optional<int> found = find_score(true);
	if (found.has_value())
	{
		print(found.get());
	}

	return 0;
}
```

`value_or` è utile quando basta un valore predefinito. `get()` è utile dopo un controllo di stato esplicito; chiamarlo su un optional vuoto fallisce tramite `assert`. `try_cast<T>` usa lo stesso schema di risultato per conversioni fallibili.

## Passaggio 2: osservare una classe senza possederla

Una variabile di classe è un handle forte. Un valore `weak<T>` osserva quell'oggetto ma non lo mantiene in vita:

```VeroScript
class Session
{
public:
	int id = 0;
};

int main()
{
	Session owner = Session();
	owner.id = 42;

	weak<Session> watcher = weak<Session>(owner);
	if (!watcher.expired())
	{
		Session locked = watcher.lock();
		print(locked.id);
	}

	owner = nullptr;
	print(watcher.expired());
	return 0;
}
```

`lock()` restituisce un handle forte finché l'oggetto è vivo e un handle nullo altrimenti. Verificare sempre `expired()` o il risultato di `lock()` prima di accedere ai membri. Copiare un valore debole crea un'altra osservazione; azzerare una copia non azzera le altre.

## Passaggio 3: condividere un payload struct

L'assegnazione di una struct copia normalmente un valore. Quando più parti di un programma devono mutare un singolo payload struct condiviso, inserirlo in `handle<T>`:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;
};

void move_right(handle<Point> point)
{
	point.value.x += 1;
}

int main()
{
	shared<Point> first = shared<Point>(Point());
	handle<Point> second = first;

	first.value.x = 10;
	move_right(second);
	print(first.value.x);
	print(second.value.x);

	return 0;
}
```

Assegnare un `handle<T>` a un altro copia l'handle di classe, quindi entrambe le variabili vedono lo stesso `value`. `handle<T>(source)` copia invece il payload in un nuovo oggetto condiviso. Assegnare `nullptr` azzera l'handle. L'esempio completo è [examples/handle_struct.vs](../../../../../VeroScript/Resources/Scripts/examples/handle_struct.vs).

## Passaggio 4: scegliere una vista `pair`

Le API delle mappe usano `pair<K, V>`. Il risultato di `entries()` è un array di snapshot per valore, quindi modificare uno snapshot non modifica la mappa. Iterare direttamente la mappa con `pair<K, V>&` fornisce una vista di voce scrivibile:

```VeroScript
int main()
{
	ordered_map<string, int> scores = ordered_map<string, int>();
	scores["alice"] = 95;
	scores["bob"] = 88;

	for (pair<string, int> snapshot : scores.entries())
	{
		print("{} -> {}", snapshot.first, snapshot.second);
	}

	for (pair<string, int>& entry : scores)
	{
		entry.second += 1;
	}

	for (auto& [key, value] : scores)
	{
		print("{} -> {}", key, value);
	}

	return 0;
}
```

Usare `m.entries()` quando serve una raccolta di valori di voce indipendenti. Usare l'iterazione diretta sulla mappa quando serve scrivere direttamente nella voce. L'esempio completo è [examples/pair_map.vs](../../../../../VeroScript/Resources/Scripts/examples/pair_map.vs).

## Esercizi

1. Modificare `find_score` affinché restituisca un messaggio `optional<string>` anziché un intero.
2. Aggiungere un secondo osservatore `weak<Session>` e verificare che azzerare un osservatore non azzeri l'altro.
3. Aggiungere una funzione di spostamento su `y` all'esempio `handle<Point>` e chiamarla tramite il secondo handle.
4. Aggiungere una `map<string, Point>` e aggiornare un campo annidato tramite `pair<string, Point>&`.

## Cosa ricordare

- `optional<T>` rappresenta un valore vuoto o presente ed è un tipo valore.
- `weak<T>` osserva una classe senza estenderne la durata.
- `handle<T>` condivide un oggetto classe il cui campo pubblico `value` contiene il payload.
- `pair<K, V>` da `entries()` è uno snapshot per valore; un riferimento pair dall'iterazione diretta sulla mappa scrive nella voce.

Successivo: [Usare il namespace standard std](14-standard-namespace.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/advanced/17-value-utility-types.md) · [de-DE](../../de-DE/advanced/17-value-utility-types.md) · [es-ES](../../es-ES/advanced/17-value-utility-types.md) · [fr-FR](../../fr-FR/advanced/17-value-utility-types.md) · [it-IT](17-value-utility-types.md) · [ja-JP](../../ja-JP/advanced/17-value-utility-types.md) · [ko-KR](../../ko-KR/advanced/17-value-utility-types.md) · [pt-BR](../../pt-BR/advanced/17-value-utility-types.md) · [ru-RU](../../ru-RU/advanced/17-value-utility-types.md) · [zh-CN](../../zh-CN/advanced/17-value-utility-types.md) · [zh-TW](../../zh-TW/advanced/17-value-utility-types.md)
