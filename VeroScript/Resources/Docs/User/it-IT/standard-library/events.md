# Modulo eventi

File del modulo: `delegate.vs`

Importarlo con:

```VeroScript
import "delegate.vs";
```

Utilizzare `std::delegate` e `std::multicast_delegate` negli script pubblici. Le relative forme non qualificate indicano gli stessi tipi; l'importazione di `delegate.vs` è obbligatoria per entrambe. Tutti i membri utilizzano nomi in minuscolo.

## Delegati unicast

`delegate` memorizza un singolo gestore con fino a tre argomenti. Il primo parametro di tipo è il tipo di ritorno, seguito dai tipi degli argomenti di chiamata:

```VeroScript
std::delegate<int, int> mitigate = std::delegate<int, int>();
mitigate.bind(function(int value) -> int => value / 2);
int result = mitigate.execute(10);
```

Il modulo fornisce `delegate<R>`, `delegate<R, A>`, `delegate<R, A, B>` e `delegate<R, A, B, C>`. I membri includono:

| Membro | Descrizione |
| --- | --- |
| `bind(handler)` | Associa o sostituisce il gestore. |
| `unbind()` | Rimuove il gestore corrente. |
| `is_bound()` | Verifica se è associato un gestore. |
| `execute(...)` | Esegue il gestore; fallisce con asserzione se non è associato. |
| `execute_if_bound(...)` | Esegue solo se associato e restituisce se l'esecuzione è avvenuta. |

`execute_if_bound` segnala se l'esecuzione è avvenuta; non restituisce il risultato del gestore.

Lo slot del gestore è privato. `unbind()` azzera il riferimento al gestore memorizzato nel delegato; usare `is_bound()` per ispezionarne lo stato.

## Delegati multicast

`multicast_delegate` memorizza una lista di gestori `void` e supporta da zero a tre argomenti:

```VeroScript
std::multicast_delegate<int> on_score = std::multicast_delegate<int>();
on_score.add(function(int value) -> void => print(value));
on_score.broadcast(42);
```

I membri includono:

| Membro | Descrizione |
| --- | --- |
| `add(handler)` | Aggiunge un gestore. |
| `remove(handler)` | Rimuove un gestore corrispondente. |
| `broadcast(...)` | Chiama tutti i gestori nell'ordine di registrazione. |
| `count()` | Restituisce il numero di gestori come `int64` non negativo. |
| `clear()` | Rimuove tutti i gestori. |

La trasmissione acquisisce prima uno snapshot della lista dei gestori, quindi le modifiche effettuate durante una trasmissione non alterano l'insieme di chiamate di quella trasmissione.

Il campo `handlers` di `multicast_delegate` è pubblico nel modulo sorgente. Preferire `add`, `remove` e `clear` quando occorre preservare l'ordine di registrazione e la semantica di snapshot.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/events.md) · [de-DE](../../de-DE/standard-library/events.md) · [es-ES](../../es-ES/standard-library/events.md) · [fr-FR](../../fr-FR/standard-library/events.md) · [it-IT](events.md) · [ja-JP](../../ja-JP/standard-library/events.md) · [ko-KR](../../ko-KR/standard-library/events.md) · [pt-BR](../../pt-BR/standard-library/events.md) · [ru-RU](../../ru-RU/standard-library/events.md) · [zh-CN](../../zh-CN/standard-library/events.md) · [zh-TW](../../zh-TW/standard-library/events.md)
