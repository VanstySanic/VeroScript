# Conclusão e tempo de vida do programa

Capturas por valor em script seguem as regras de vinculação somente leitura do Core. Para chamar um método nativo mutador em um valor de host capturado, use uma lambda `mutable` ou uma captura por referência de uma vinculação gravável. Capturas de inicialização e estáticas locais usam a semântica comum do Core. Um contexto mantido em uma estática local ainda pertence à sua geração de programa e é fechado quando essa geração é encerrada.

VS::Network::operation, VS::Http::operation e VS::WebSocket::operation aceitam um on_complete(fn(operation)->void), usando delegates, lambdas ou métodos vinculados. Raízes de geração do Core retêm funções e capturas. Registrar após a conclusão ainda aguarda despacho explícito e nunca invoca inline. O callback recebe uma operação com propriedade independente que pode ser retida.

context.poll conduz apenas E/S HostDriven; ambos os modos exigem context.dispatch(max_callbacks) na thread de script criadora. A contagem é de registros concluídos tratados neste lote, 0 não executa nenhum e o máximo é 1.048.576. Uma operação terminal não comprova que seu registro de conclusão já está na fila. Novos registros gerados por callbacks aguardam outro lote; recursão no mesmo contexto falha. Um erro de callback falha a chamada de script atual sem alterar resultados de rede nem reexecutá-lo; callbacks de script posteriores naquele lote são ignorados, incluindo falhas de argumento, alocação ou nativas. O estado de despacho é redefinido para lotes posteriores. Limites de trabalho/instrução/cancelamento/prazo da VM permanecem cooperativos e não podem interromper callbacks C++ bloqueantes arbitrários.

A E/S nativa não retém VM emprestada, ScriptInvoker, Args nem endereços de referência. O despacho na thread proprietária empresta apenas os serviços válidos da chamada atual; a limpeza entre threads aposenta raízes em um ponto seguro do proprietário. Retornos de função em Session persistente preservam contextos e callbacks da mesma geração. O término de nível superior de uma VM bruta, fechamento de sessão ou entrada em substituição/recarregamento invalida raízes, fecha contextos e cancela trabalhos pendentes. Compilação com falha antes da substituição preserva callbacks antigos; uma reversão posterior de migração não revive trabalho de rede invalidado, portanto recrie os contextos. Referências nativas externas não revivem callbacks de script, e o registro ou despacho de callbacks aposentados relata erros de geração.

Callbacks podem encerrar seu contexto com shutdown sem aguardar por si mesmos. Shutdown descarta callbacks enfileirados, retém resultados já de propriedade e quebra ciclos de captura por meio da limpeza de raízes. Raízes de host exportadas comuns ainda bloqueiam a substituição até serem liberadas; raízes internas de conclusão são invalidadas ativamente. Inicialização com falha de estado persistente revoga novas raízes antes que quadros temporários e globais desapareçam. Erros de limpeza permanecem visíveis, e limpeza/destruição não podem registrar novas raízes assíncronas. Outros hosts e AOT precisam de seu próprio adaptador; nenhum await no nível da linguagem está implícito.

## Exemplos

```VeroScript
class CompletionFlag
{
public:
	bool done = false;
};
VS::Network::context context = VS::Network::create_context(false);
CompletionFlag flag = CompletionFlag();
VS::Network::operation operation = VS::Network::resolve(context, "localhost", 80, 5000);
operation.on_complete([flag](VS::Network::operation completed) mutable -> void
{
	assert(completed.done());
	print(completed.message_id());
	flag.done = true;
});
for (int round = 0; round < 10000 && !flag.done; ++round)
{
	context.dispatch(64);
	if (!flag.done)
	{
		std::this_thread::sleep(1);
	}
}
assert(flag.done);
context.shutdown();
```

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/completion.md) · [de-DE](../../de-DE/Reference/completion.md) · [es-ES](../../es-ES/Reference/completion.md) · [fr-FR](../../fr-FR/Reference/completion.md) · [it-IT](../../it-IT/Reference/completion.md) · [ja-JP](../../ja-JP/Reference/completion.md) · [ko-KR](../../ko-KR/Reference/completion.md) · [pt-BR](completion.md) · [ru-RU](../../ru-RU/Reference/completion.md) · [zh-CN](../../zh-CN/Reference/completion.md) · [zh-TW](../../zh-TW/Reference/completion.md)
