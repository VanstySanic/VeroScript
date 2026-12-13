# Módulo de eventos

Arquivo do módulo: `delegate.vs`

Importe-o com:

```VeroScript
import "delegate.vs";
```

Use `std::delegate` e `std::multicast_delegate` em scripts públicos. Suas grafias não qualificadas nomeiam os mesmos tipos; importar `delegate.vs` é obrigatório para ambos. Todos os membros usam nomes em minúsculas.

## Delegados unicast

`delegate` armazena um manipulador com até três argumentos. Seu primeiro parâmetro de tipo é o tipo de retorno, seguido pelos tipos dos argumentos de chamada:

```VeroScript
std::delegate<int, int> mitigate = std::delegate<int, int>();
mitigate.bind(function(int value) -> int => value / 2);
int result = mitigate.execute(10);
```

O módulo fornece `delegate<R>`, `delegate<R, A>`, `delegate<R, A, B>` e `delegate<R, A, B, C>`. Os membros incluem:

| Membro | Descrição |
| --- | --- |
| `bind(handler)` | Vincula ou substitui o manipulador. |
| `unbind()` | Remove o manipulador atual. |
| `is_bound()` | Testa se um manipulador está vinculado. |
| `execute(...)` | Executa o manipulador; dispara asserção quando não vinculado. |
| `execute_if_bound(...)` | Executa somente quando vinculado e retorna se foi executado. |

`execute_if_bound` informa se a execução ocorreu; não retorna o resultado do manipulador.

O slot do manipulador é privado. `unbind()` limpa a referência do manipulador armazenado no delegado; use `is_bound()` para inspecionar o estado.

## Delegados multicast

`multicast_delegate` armazena uma lista de manipuladores `void` e suporta de zero a três argumentos:

```VeroScript
std::multicast_delegate<int> on_score = std::multicast_delegate<int>();
on_score.add(function(int value) -> void => print(value));
on_score.broadcast(42);
```

Os membros incluem:

| Membro | Descrição |
| --- | --- |
| `add(handler)` | Adiciona um manipulador. |
| `remove(handler)` | Remove um manipulador correspondente. |
| `broadcast(...)` | Chama todos os manipuladores na ordem de registro. |
| `count()` | Retorna o número de manipuladores como `int64` não negativo. |
| `clear()` | Remove todos os manipuladores. |

A difusão primeiro captura um instantâneo da lista de manipuladores, portanto alterações feitas durante uma difusão não mudam o conjunto de chamadas daquela difusão.

O campo `handlers` de `multicast_delegate` é público no módulo de código-fonte. Prefira `add`, `remove` e `clear` quando a ordem de registro e a semântica de instantâneo precisarem ser preservadas.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/events.md) · [de-DE](../../de-DE/standard-library/events.md) · [es-ES](../../es-ES/standard-library/events.md) · [fr-FR](../../fr-FR/standard-library/events.md) · [it-IT](../../it-IT/standard-library/events.md) · [ja-JP](../../ja-JP/standard-library/events.md) · [ko-KR](../../ko-KR/standard-library/events.md) · [pt-BR](events.md) · [ru-RU](../../ru-RU/standard-library/events.md) · [zh-CN](../../zh-CN/standard-library/events.md) · [zh-TW](../../zh-TW/standard-library/events.md)
