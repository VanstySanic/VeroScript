# Depurando uma Session existente

Esta ponte não seleciona um backend de VM. Antes de executar, configure explicitamente um backend com `VmDebugCapability`, conforme descrito em [Integração de host](embedding.md); anexar um depurador não fornece um interpretador.

Instale `ISessionDebugBridge` de `VeroScriptSessionDebug.h` com `SetDebugBridge` antes da execução. `BeginExecution` pode retornar um depurador compartilhado para a chamada atual; isso seleciona a depuração na VM sem reproduzir uma chamada JIT já em execução. `Run`, construção de objetos, chamadas de método/função, chamáveis retidos e padrões de classe são cobertos. `EndExecution` é executado uma vez para cada callback de início, incluindo falhas e desenrolamento de exceções. Workers não são contextos adicionais desta ponte.

Todos os callbacks da ponte e a inspeção, avaliação, mutação e retomada da VM parada pertencem à thread controladora da Session. Um callback de parada deve processar solicitações nessa thread enquanto estiver pausado. Somente `RequestPause()` e o cancelamento são controles entre threads: use o `FExecutionControl::RequestCancel()` compartilhado, ou `Session::RequestCancel()` com tempo de vida garantido da Session. Visualizações emprestadas de programa, binding, sobreposição de código-fonte e nome de entrada expiram quando o callback retorna. Copie os metadados necessários; sobreposições de código-fonte são a configuração atual, não um instantâneo congelado do código-fonte. Publique revisões de código-fonte/binding separadamente.

<a id="debug-disconnect-lifetime"></a>

A desconexão libera a conexão pausada de acordo com a política do host; por si só, ela não cancela a execução nem destrói a Session. `Detached` é executado na remoção/substituição e antes da destruição da Session. Drene callbacks sem aguardar trabalho enfileirado na mesma thread controladora. Antes do encerramento, libere a execução pausada, solicite cancelamento se desejado, aguarde a conclusão da execução e do transporte e, em seguida, destrua a Session. Redefina um token de cancelamento acionado antes de reutilizá-lo. Callbacks nativos bloqueantes exigem sua própria cooperação.

[DAP](../../../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md)

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/session-debugging.md) · [de-DE](../de-DE/session-debugging.md) · [es-ES](../es-ES/session-debugging.md) · [fr-FR](../fr-FR/session-debugging.md) · [it-IT](../it-IT/session-debugging.md) · [ja-JP](../ja-JP/session-debugging.md) · [ko-KR](../ko-KR/session-debugging.md) · [pt-BR](session-debugging.md) · [ru-RU](../ru-RU/session-debugging.md) · [zh-CN](../zh-CN/session-debugging.md) · [zh-TW](../zh-TW/session-debugging.md)
