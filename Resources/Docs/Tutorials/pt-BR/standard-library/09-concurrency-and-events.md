# 09: Concorrência e eventos

Estado compartilhado é onde a concorrência se torna difícil. Este tutorial envia um valor por meio de um channel em vez de compartilhar uma variável local comum e, em seguida, usa um multicast delegate para notificar múltiplos manipuladores.

## Passo 1: deixe uma tarefa processar um valor

```VeroScript
import "concurrent.vs";

void worker(channel<int> input)
{
	int value = input.recv();
	input.send(value + 1);
}

int twice(int value)
{
	return value * 2;
}

int main()
{
	channel<int> pipe = channel<int>();
	int task_id = std::concurrent::spawn(worker, pipe);

	pipe.send(41);
	std::concurrent::join_task(task_id);

	int result = pipe.recv();
	assert(result == 42);
	task<int> doubled = std::concurrent::spawn_task<int>(twice, 21);
	assert(doubled.await() == 42);
	print(result);
	return 0;
}
```

O primeiro programa imprime `42`.

A tarefa recebe e envia valores por meio de `channel<int>`. `std::concurrent::spawn` aceita uma função de script resolvida, método estático ou valor de função e retorna um ID de tarefa; `join_task` aguarda a conclusão. `spawn_task<T>` aceita as mesmas formas chamáveis e retorna um resultado tipado por meio de `task<T>.await()`. Argumentos chamáveis e capturas de lambda devem ser valores transferíveis, como escalares, strings ou handles de channel; cada worker executa em uma VM isolada. `send`, `recv` e `close` são funções livres visíveis comuns expostas pela sintaxe uniforme de chamada de extensão do VeroScript. Variáveis locais comuns não substituem um channel de comunicação entre tarefas. O suporte a tarefas chamáveis depende do backend de execução; consulte a referência de concorrência para seus limites.

O cancelamento é cooperativo. Um worker em execução pode consultar `std::concurrent::cancel_requested()` após outra parte do programa chamar `std::concurrent::cancel_task(id)`. A solicitação não interrompe uma operação bloqueada nem força a parada do worker; `task<T>.cancel()` também fecha o channel de resultado daquela tarefa.

## Passo 2: transmita um resultado

```VeroScript
import "delegate.vs";

int main()
{
	multicast_delegate<int> on_result = multicast_delegate<int>();
	on_result.add(function(int value) -> void => print("log={}", value));
	on_result.add(function(int value) -> void => print("double={}", value * 2));

	on_result.broadcast(21);
	print("listeners={}", on_result.count());
	return 0;
}
```

O segundo programa imprime `log=21`, `double=42` e `listeners=2` em linhas separadas.

Um multicast delegate armazena vários manipuladores `void`. `broadcast` os chama na ordem atual de registro, o que é útil quando um resultado deve acionar múltiplas respostas independentes.

## Escolhendo um mecanismo

- Uma chamada de função: o chamador conhece a função e precisa de um resultado imediato.
- `delegate`: um manipulador substituível.
- `multicast_delegate`: notificação para múltiplos manipuladores.
- `channel<T>`: valores trocados entre tarefas.
- `spawn_task<T>`: uma tarefa chamável que produz um resultado tipado que você pode aguardar.
- `make_synchronized<T>`, mutexes e semáforos: handles sincronizados explícitos para estado compartilhado transferível.

Preste atenção à ordem de espera. Um remetente esperando um receptor enquanto o receptor espera o remetente é o padrão de deadlock mais comum. Projete o fluxo de mensagens antes de adicionar `spawn` e `join_task`.

## Exercícios

1. Altere `worker` para receber dois inteiros e retornar a soma deles.
2. Adicione um manipulador que imprima apenas quando o resultado for maior que `40`.
3. Envie uma string de status por meio de `channel<string>` e feche o channel na função principal.

<a id="host-driven-coroutine-example"></a>

### Exercício opcional: conduza uma corrotina a partir de C++

Prepare uma Session C++ nova com um backend de VM que suporte corrotinas. Siga a [configuração de Session C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md#host-driven-coroutines) e salve este código-fonte como `pause.vs`.

```veroscript
int two_steps()
{
	yield false;
	return 42;
}
```

1. Na thread proprietária da Session, chame `session.SetCoroutinesEnabled(true)` e verifique se retorna `true`. Chame `session.LoadFile("pause.vs")` e verifique `bSuccess`. Isso carrega a função sem chamá-la.
2. Declare `VeroScript::FCoroutineHandle handle` e chame `session.StartCoroutine("two_steps", {}, handle)`. Espere `Yielded` e um booleano `false` de `Value.Read()` do resultado.
3. Chame `session.ResumeCoroutine(handle)` na mesma thread. Espere `Completed` e o inteiro `42`. Redefina ou libere ambos os resultados retidos antes de substituir o programa ou destruir a Session.

Exemplos executáveis: [`examples/concurrent_demo.vs`](../../../../../VeroScript/Resources/Scripts/examples/concurrent_demo.vs) e [`examples/delegates.vs`](../../../../../VeroScript/Resources/Scripts/examples/delegates.vs). Consulte [Concorrência](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/concurrent.md) e [Eventos](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/events.md) para as regras completas.

Próximo: [Compilando pacotes e distribuindo um aplicativo](../toolchain/10-packages-and-distribution.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/standard-library/09-concurrency-and-events.md) · [de-DE](../../de-DE/standard-library/09-concurrency-and-events.md) · [es-ES](../../es-ES/standard-library/09-concurrency-and-events.md) · [fr-FR](../../fr-FR/standard-library/09-concurrency-and-events.md) · [it-IT](../../it-IT/standard-library/09-concurrency-and-events.md) · [ja-JP](../../ja-JP/standard-library/09-concurrency-and-events.md) · [ko-KR](../../ko-KR/standard-library/09-concurrency-and-events.md) · [pt-BR](09-concurrency-and-events.md) · [ru-RU](../../ru-RU/standard-library/09-concurrency-and-events.md) · [zh-CN](../../zh-CN/standard-library/09-concurrency-and-events.md) · [zh-TW](../../zh-TW/standard-library/09-concurrency-and-events.md)
