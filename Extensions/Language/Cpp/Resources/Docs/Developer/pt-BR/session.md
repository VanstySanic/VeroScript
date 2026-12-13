# Incorporação e sessão C++

## Engine sem estado

`VeroScriptEngine` expõe `CheckSource`, `CheckFile`, `RunSource` e `RunFile`
para chamadores que não precisam de estado persistente. Operações de arquivo podem usar o
diretório de cache de bytecode. Rótulos de código-fonte, fluxos de entrada, fluxos de saída, fluxos de erro,
política de importação circular e política de acesso em todo o projeto são parâmetros
explícitos. O resultado contém informações de sucesso/falha e diagnósticos
estruturados; uma linha de erro gravada em um fluxo não substitui o
objeto de resultado.

## Sessão com estado

`VeroScriptSession` é proprietária do módulo carregado, dos registros de host, das pontes de
entrada/saída, da configuração de runtime e do estado opcional de hot reload. O fluxo normal
é:

1. Construir uma sessão com um `IEngineHost`.
2. Aplicar configuração e registrar funções nativas ou tipos de host.
3. Carregar código-fonte, um arquivo ou um pacote validado, ou compilar e efetivar um módulo.
4. Executar, chamar uma função/método, inspecionar valores ou enumerar metadados.
5. Limpar ou recarregar somente quando as pré-condições de estado da operação permitirem.

Configuração, carregamento, compilação, efetivação, recarga, limpeza e
mutações de binding são rejeitados enquanto uma execução estiver em andamento. `LoadFile` registra
o caminho de recarga baseado em arquivo. `LoadSource` não cria um. Operações de recarga
validam a substituição e o tipo de pacote antes de efetivá-la.

## Avaliação e valores

`Run(ERunMode::Eval)` executa a inicialização do módulo sem chamar `main`.
Globais entre chamadas persistem apenas com `SetHotReloadEnabled(true)`. Chamadas de função e método
podem retornar `FValue`, construir objetos, acessar campos/globais e reter
chamáveis. Um chamável retido é liberado explicitamente e pode ser configurado para
invocação somente na thread proprietária. Serializadores externos operam sobre o tipo de runtime
registrado e a versão codificada; serialização, desserialização e enumeração de referências
são operações separadas.

## Bindings de host e metadados

O registro cobre funções nativas, tipos de host, templates genéricos de tipo de host,
membros, operadores, callbacks de clonagem, tipos herdáveis, enums com escopo e
fábricas de subclasse. Erros de registro são relatados por meio de IDs de diagnóstico
estáveis. A reflexão enumera tipos, campos, métodos, funções, globais,
enums e interfaces carregados e consiste em acesso somente leitura a metadados.

## JIT e limpeza

<a id="session-jit-cache"></a>

A reutilização requer uma fábrica selecionada, uma política efetiva não-VM e `FJitPolicy::bReuseSessionCode`. Invocações elegíveis de `Run`, `CallFunction`, `CallMethod` e chamáveis retidos compartilham um cache de geração e uma cota de compilação. Zero em `MaxCompileAttempts` ou `MaxCachedEntries` significa ilimitado, não desabilitado. Sessões persistentes e callbacks estáveis podem reutilizar código; catálogos nativos devem publicar uma revisão de runtime por meio de `IHostBindingCatalog::GetRevision()`. A execução nativa governada pode reutilizar código quando o backend fornecer todas as capacidades de governança necessárias; a Session preserva esse contexto de capacidade entre VMs. Alterações de configuração, política, backend, módulo ou binding invalidam o código retido; uma recarga com falha preserva o programa anterior. Os padrões são 8 MiB executáveis e 32 MiB de carga útil retida. `GetJitCacheStats` relata a contabilização consolidada da geração; `GetLastJitStats` descreve a invocação mais recente, não a memória de todo o processo.

## Governança de execução

`SetExecutionLimits` aceita limites de instruções e de tempo decorrido; zero significa
ilimitado para o campo correspondente. `SetExecutionControl` instala um objeto de
cancelamento compartilhado seguro para threads, e `RequestCancel` pode ser chamado enquanto
`Run` estiver ativo. O cancelamento é cooperativo e nunca encerra à força um
callback nativo nem torna seguro um estado de host não sincronizado.

`SetCapabilities` controla efeitos colaterais da biblioteca padrão, como operações de arquivo, ambiente, console e tarefa. O Core impõe essas permissões nos caminhos interpretados e nativos suportados. Defina `bAllowProcessDirectoryChange` como false para negar `chdir` mesmo quando gravações de ambiente forem permitidas; `chdir` requer ambas as permissões. `SetExecutionBackend` seleciona `Vm`, `Mixed` ou `Jit`. `Mixed` governado usa a VM por padrão; `SetJitPolicy` com `FJitPolicy::bEnableControlledMixed=true` opta pela execução nativa dinâmica. `Jit` explícito e Core AOT estático selecionado em `Mixed` são independentes dessa opção. Capacidades de governança ausentes selecionam a VM antes da entrada; depuração, intervalos de inicialização retidos e limpeza limitada usam a VM.

## Chamadas, interceptação e persistência

A superfície pública de chamada inclui `HasFreeFunction`, `HasInstanceMethod`,
`CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`,
`ConstructObject`, `RetainCallable`, `InvokeCallable`, acesso a campos/globais,
`ApplyClassDefaults` e enumeração de reflexão. O método de desvio ignora apenas
o interceptador de entrada selecionado. Um corpo de método ainda pode fazer chamadas aninhadas que
são interceptadas normalmente. Propriedade de chamável retido, modo de thread proprietária, captura
fraca de `this` e invalidação de geração de módulo continuam sendo regras explícitas de tempo de vida.

`RegisterExternalSerializer`, `SerializeObject`, `DeserializeObject` e
`EnumerateObjectReferences` usam os contratos de serialização e referências emprestadas do
Interop. `Reload`, `ReloadCompiledModule` e `ReloadPackage` preparam e
validam substituições de forma transacional; uma inicialização com falha preserva o último
módulo funcional e relata um diagnóstico estruturado.

## Cotas de bytes retidos

Zero em `MaxNativeBytes` ou `MaxRetainedPayloadBytes` não permite nenhum byte retido dessa categoria; esses limites de bytes diferem dos orçamentos de política em que zero significa ilimitado.

## Cancelamento e entrega ao host

<a id="session-control-and-streams"></a>

`RequestCancel()` captura atomicamente o controle configurado, inclusive enquanto
o proprietário o substitui em um ponto ocioso. Nulo é uma operação nula; o cancelamento não é transferido para um controle diferente. `GetExecutionControl()` é uma referência emprestada na thread proprietária. Aguarde
chamadas de cancelamento e execução antes da destruição da Session. Visualizações de linha do host são
emprestadas apenas durante o callback. Um coletor que lança exceção define falha de fluxo sem
reproduzir o evento tentado na reutilização ou destruição. `ResetForReuse` restaura
o estado do fluxo; a destruição suprime exceções de callback.

Sessões que compartilham o mesmo token `FExecutionControl` compartilham seu estado de
cancelamento. Conclua os chamadores de cancelamento anteriores antes de `Reset()` e reutilização,
para que uma solicitação antiga não possa cancelar a próxima execução que reutiliza o token.

## Propriedade de implementação

<a id="session-debug-implementation"></a>

`VeroScriptSessionDebug.h` define a ponte de depuração da Session e visualizações emprestadas; sua implementação atualmente reside em `VeroScriptSession.cpp`. `VeroScriptLiveDebugDomain.h` define o contrato de domínio ativo de propriedade do host, consumido por `VeroScriptDapAdapter.cpp`. Os arquivos de entrada `.cpp` correspondentes atualmente contêm apenas inclusões de cabeçalho. Não infira propriedade de implementação a partir de seus nomes. Preserve os contratos de thread controladora e de tempo de vida acima.

## Diagnósticos JIT opcionais

`FJitPolicy::Diagnostics.MaxFunctions` tem padrão zero, desabilitando a coleta por função. Para habilitá-la, atualize uma cópia da política existente com os limites de registro/profundidade e o `bMeasureTime` opcional e, em seguida, chame `SetJitPolicy`.

`GetLastJitDiagnostics()` retorna um instantâneo proprietário da execução mais recente, retido após a destruição de sua VM temporária. Copie-o para retê-lo em chamadas posteriores. `Run`, execução de depuração, chamadas de função/método, construção e invocação de chamável retido capturam o mesmo instantâneo. A próxima execução com coleta desabilitada, ou `Clear()`, o limpa. Inspecione `DroppedRecords` quando o limite for atingido. Campos de tempo permanecem zero quando a medição de tempo está desabilitada.

`GetLastJitStats()` relata entradas executáveis reais por meio de `NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`, `LinearExecutions` e `VmTrampolineExecutions`. Contagens de compilação não são contagens de execução. Contagens de chamada escalar/direta e laço tipado podem ser eventos aninhados dentro de uma invocação de função; não as some às contagens de entrada de função. Tempos diagnósticos inclusivos também não devem ser somados entre funções.

## Propriedade de recarga preparada

<a id="prepared-reload-ownership"></a>

`PrepareReloadApplication` mantém as raízes da geração anterior suspensas enquanto inicializa o candidato. `FPreparedReloadView` dá ao validador da thread proprietária acesso ao módulo candidato e às globais. Protótipos temporários avaliam padrões herdados por meio da transação candidata, com callbacks de depurador suprimidos e retenção de raiz nativa desabilitada. Libere os valores temporários em relação às raízes ativas antes de concluir a recarga. A reversão retoma as raízes antigas sobreviventes. A efetivação invalida as raízes da geração antiga e consolida as raízes migráveis. Mantenha a guarda de reentrada ativa durante todo o validador e seus visitantes.

Valide a seleção de desativação antes de drenar as raízes antigas no ponto seguro de substituição. Mantenha os identificadores selecionados fixados até a conclusão e exclua-os como raízes de migração, preservando valores alcançáveis por meio de proprietários sobreviventes. Na efetivação, os valores desativados entram no registro de limpeza da geração antiga. O teste `RetireMigratableRoots` cobre rejeição antecipada, restauração após inicialização com falha, invalidação efetivada e um alias retido de forma independente.

`VeroScriptPreparedInspectionTests` no conjunto Application exercita validação, valores emprestados, leituras aninhadas, reversão e efetivação na VM. A variante `.Jit` também cobre Mixed e JIT quando o alvo de backend AsmJit está presente.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
