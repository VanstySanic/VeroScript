# Módulo de concorrência

Arquivo do módulo: `concurrent.vs`

Importe-o com:

```VeroScript
import "concurrent.vs";
```

## Canais

`channel<T>` é um contêiner compartilhado usado para comunicação entre tarefas. A biblioteca padrão expõe operações genéricas para cada tipo de elemento de canal transferível:

| Função | Descrição |
| --- | --- |
| `std::concurrent::channel_send<T>(channel<T> ch, T value)` | Envia um valor para um canal. |
| `std::concurrent::channel_recv<T>(channel<T> ch)` | Recebe um valor de um canal. |
| `std::concurrent::channel_close<T>(channel<T> ch)` | Fecha um canal. |
| `std::concurrent::make_channel<T>(int64 capacity = 0)` | Cria um canal ilimitado (`0`) ou um canal limitado. |
| `ch.try_send(value)` / `ch.send_for(value, timeout_ms)` | Envia sem bloquear ou com um tempo limite; retorna `false` quando não consegue enviar. |
| `ch.try_recv()` / `ch.recv_for(timeout_ms)` | Retorna `optional<T>`; vazio significa fila vazia, tempo limite atingido ou canal fechado. |
| `ch.pending()` / `ch.capacity()` / `ch.is_closed()` | A profundidade da fila e a capacidade retornam `int64` não negativo (capacidade `0` é ilimitada); o estado de fechamento retorna `bool`. |

As formas mais curtas `send`, `recv` e `close` suportam tanto chamadas de namespace quanto sintaxe de extensão: `ch.send(value)`, `ch.recv()` e `ch.close()`. `T` pode ser qualquer escalar suportado por canal (larguras de inteiros com/sem sinal, `float`, `double`, `bool`, `string` ou `wstring`) ou outro `channel<U>`. Canais aninhados passam com segurança capacidades sincronizadas entre workers isolados sem compartilhar objetos mutáveis comuns. Receber de um canal aberto pode aguardar; não continue operações que exigem um envio ou recebimento válido após fechar um canal.

Valores de canal usam semântica de identificador compartilhado.

## Tarefas isoladas

<a id="task-initialization"></a>

Durante código `--eval` de nível superior e durante a inicialização global de uma VM de worker, `spawn` e `spawn_task<T>` relatam um diagnóstico antes de iniciar outra thread. Isso se aplica a alvos nomeados e chamáveis, incluindo inicializações feitas a partir de funções chamadas por um inicializador. Os workers ainda inicializam suas próprias variáveis globais. Inicie tarefas a partir de `main` ou de código chamado por ela após a inicialização para evitar reentrar em um inicializador global em um worker.

`std::concurrent::spawn` inicia uma tarefa isolada e retorna um ID de tarefa. O ponto de entrada do worker deve corresponder ao tipo do canal:

```VeroScript
import "concurrent.vs";

void worker(channel<int> ch)
{
	int value = ch.recv();
	ch.send(value + 1);
}

int main()
{
	channel<int> ch = channel<int>();
	int task_id = std::concurrent::spawn("worker", ch);
	ch.send(41);
	std::concurrent::join_task(task_id);
	int result = ch.recv();
	print(result);
	return 0;
}
```

`std::concurrent::join_task` aguarda a conclusão de uma tarefa. As tarefas devem trocar valores suportados por meio de canais em vez de compartilhar diretamente variáveis locais comuns do script.

`std::concurrent::spawn<T>` aceita qualquer `channel<T>` suportado quando o worker nomeado possui exatamente a assinatura de entrada correspondente:

```text
int std::concurrent::spawn<T>(string name, channel<T> ch);
```

## Resultados tipados de tarefas

`std::concurrent::spawn_task<T>` retorna um `task<T>` para workers que publicam um resultado por meio de um canal de resultado:

```VeroScript
import "concurrent.vs";

void compute(channel<int> output)
{
	output.send(42);
}

int main()
{
	std::task<int> result = std::concurrent::spawn_task<int>("compute");
	int value = result.await();
	print(value);
	return 0;
}
```

Uma entrada de string nomeia um worker com a assinatura exata `void compute(channel<T> output)`. Envie exatamente um resultado antes de retornar. Resultados ausentes ou extras são erros após a conclusão; um worker bloqueado antes da conclusão ainda precisa de cancelamento cooperativo.

`task<T>` fornece estes membros para cada tipo de canal transferível suportado:

| Membro | Descrição |
| --- | --- |
| `valid()` | Testa se a tarefa ainda está ativa. |
| `done()` | Testa a conclusão sem aguardar. |
| `await()` | Aguarda a tarefa, recebe um resultado e a marca como inativa. |
| `await_for(timeout_ms)` | Apenas um tempo limite de conclusão retorna um opcional vazio e mantém a tarefa ativa. A conclusão deve fornecer exatamente um resultado; falha é um erro. |
| `cancel()` | Cancela cooperativamente a tarefa e fecha seu canal de resultado. A VM retém o worker até que ele saia. |

O cancelamento cooperativo não encerra nem desanexa forçadamente uma thread. Um worker usado com `std::concurrent::spawn_task<T>` deve observar o fechamento do canal e sair; o encerramento da VM/sessão aguarda workers que ignoram o cancelamento para que os tempos de vida dos callbacks do host permaneçam seguros.

`task_group<T>` reúne tarefas homogêneas e fornece `add`, `await_all` e
`cancel_all`. Os auxiliares livres equivalentes são `std::concurrent::when_all` e
`std::concurrent::cancel_all`.

A execução comum da VM usa uma VM de worker isolada por tarefa. Ela não torna uma
sessão nem objetos arbitrários do script concorrentemente mutáveis. Os canais aceitam
intencionalmente apenas valores escalares transferíveis e identificadores de canal. O backend AOT C++ preserva a API
pública usando threads nativas e canais sincronizados.

## Entradas de tarefa chamáveis

Após importar `concurrent.vs`, uma função de script resolvida, método estático ou
valor de função (incluindo uma lambda) pode ser passado diretamente para `std::concurrent::spawn` ou
`std::concurrent::spawn_task<T>`. Os argumentos podem ter tipos diferentes e são avaliados uma vez,
da esquerda para a direita. Os parâmetros fixos do chamável e o resultado `T` devem corresponder
exatamente após a conversão normal de argumentos. `std::concurrent::spawn` exige resultado `void`;
`std::concurrent::spawn_task<T>` exige resultado transferível `T`.

```VeroScript
import "concurrent.vs";

int twice(int value)
{
	return value * 2;
}

int main()
{
	std::task<int> work = std::concurrent::spawn_task<int>(twice, 21);
	int factor = 3;
	std::task<int> captured = std::concurrent::spawn_task<int>(
		[factor](int value) -> int => value * factor, 7);
	print(work.await());
	print(captured.await());
	return 0;
}
```

Argumentos e capturas de lambda podem ser escalares transferíveis, strings ou identificadores
de canal. Capturas por referência e de `this`, métodos de instância, objetos mutáveis,
arrays, parâmetros `ref` e retornos por referência não podem cruzar a fronteira do worker.
O worker recebe uma VM isolada e um instantâneo da entrada. `await()` continua sendo uma
espera bloqueante; não é uma palavra-chave `async` da linguagem. Um worker chamável pode
consultar `std::concurrent::cancel_requested()` após `std::concurrent::cancel_task(id)` ou `task<T>.cancel()`.
O cancelamento nunca interrompe o worker à força. Os transpiladores AOT C++, Python e C#
atualmente rejeitam entradas chamáveis em tempo de compilação; entradas de string
continuam disponíveis conforme o suporte existente de cada backend.

## Capacidades de sincronização

`std::concurrent::mutex` e `std::concurrent::counting_semaphore` são aliases explícitos
de identificadores de canal sincronizados. Portanto, podem ser enviados por meio de um
canal aninhado e usados por múltiplas VMs de worker isoladas.

| Função | Descrição |
| --- | --- |
| `std::concurrent::make_mutex()` | Cria um mutex desbloqueado e não recursivo. |
| `std::concurrent::mutex_lock`, `std::concurrent::mutex_try_lock`, `std::concurrent::mutex_lock_for`, `std::concurrent::mutex_unlock` | Adquire ou libera um mutex. Desbloqueio duplo é um erro de tempo de execução. |
| `std::concurrent::make_semaphore(initial, maximum)` | Cria um semáforo de contagem limitado. |
| `std::concurrent::semaphore_acquire`, `std::concurrent::semaphore_try_acquire`, `std::concurrent::semaphore_acquire_for` | Adquire uma permissão. |
| `std::concurrent::semaphore_release(value)` | Libera uma permissão; exceder o máximo é um erro de tempo de execução. |

Para estado transferível compartilhado, `std::concurrent::make_synchronized<T>(initial)` cria uma célula
de canal de capacidade um. `std::concurrent::synchronized_load`, `std::concurrent::synchronized_store`,
`std::concurrent::synchronized_exchange` e `std::concurrent::synchronized_fetch_add` executam operações
serializadas sobre ela. Essas são operações portáveis baseadas em bloqueio; elas não afirmam
as garantias livres de bloqueio de um `atomic<T>` de hardware.

## Solicitações de cancelamento de tarefa

`std::concurrent::cancel_task(int id)` solicita o cancelamento cooperativo de um ID de tarefa válido sem consumi-lo; `std::concurrent::join_task(id)` ainda pode aguardar depois. Um ID inválido é um erro de tempo de execução. `std::concurrent::cancel_requested()` é `true` dentro desse worker após a solicitação e `false` fora de um worker. Um worker deve consultá-lo em torno de esperas limitadas; ele não interrompe uma operação bloqueada nem encerra a thread. `task<T>.cancel()` também fecha seu canal de resultado.

`pending(ch)`, `capacity(ch)` e `task_group<T>.size()` retornam `int64` não negativo. `std::concurrent::make_channel<T>` aceita uma capacidade `int64`: `0` é ilimitado e valores positivos selecionam um canal limitado. Capacidades negativas ou não representáveis são erros; a alocação real permanece sujeita aos limites do host. IDs de tarefa mantêm o tipo `int`.

- [Fundação da biblioteca padrão](foundation.md)

<a id="concurrency-aot-boundary"></a>

Fronteira de AOT autônomo: `task<T>`, `task_group`, `when_all` e `mutex`/`semaphore`/`synchronized` agora exigem identidade de capacidade do Core, propriedade e verificações de consumo, incluindo `spawn_task` com entrada de string. O AOT autônomo em C++/Python/C# rejeita essas operações antes da saída; execute-as pelo Core VM/Mixed/JIT. Os caminhos comuns existentes de canal, `spawn` por string e `join` continuam disponíveis em C++/Python.

Quando uma VM Core proprietária termina, ela interrompe as esperas de canal do Core em seus workers proprietários antes de fazer join neles. O fechamento existente de canal de argumento direto continua se aplicando; a notificação de encerramento não fecha outros canais. O cancelamento explícito permanece cooperativo, workers desanexados permanecem independentes e callbacks bloqueantes do host exigem cooperação do host.

<a id="host-driven-coroutines"></a>

## Suspendendo uma corrotina orientada pelo host

Em uma Sessão C++ habilitada para corrotinas, `yield;` estaciona a invocação sem um valor e `yield expression;` estaciona com o valor avaliado. `await taskExpression` avalia uma `task<T>` de `concurrent.vs` uma vez. Se a tarefa ainda estiver pendente, o controle retorna ao host. Após a retomada, `await` produz seu resultado. O `task.await()` comum aguarda sincronamente. Use um host retomável. Inicializadores globais, de campos e estáticos locais, construtores, destrutores, blocos `finally` e funções `constexpr` não podem suspender.

[Configuração de Sessão C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md#host-driven-coroutines)

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/concurrent.md) · [de-DE](../../de-DE/standard-library/concurrent.md) · [es-ES](../../es-ES/standard-library/concurrent.md) · [fr-FR](../../fr-FR/standard-library/concurrent.md) · [it-IT](../../it-IT/standard-library/concurrent.md) · [ja-JP](../../ja-JP/standard-library/concurrent.md) · [ko-KR](../../ko-KR/standard-library/concurrent.md) · [pt-BR](concurrent.md) · [ru-RU](../../ru-RU/standard-library/concurrent.md) · [zh-CN](../../zh-CN/standard-library/concurrent.md) · [zh-TW](../../zh-TW/standard-library/concurrent.md)
