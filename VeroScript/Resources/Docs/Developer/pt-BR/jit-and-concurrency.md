# Serviços JIT e concorrência do núcleo

[Backends de VM substituíveis](vm-backends.md)

<a id="native-abi-version"></a>

`VEROSCRIPT_VERSION_CODE` codifica a versão do produto (`VEROSCRIPT_VERSION`) como bits major:8/minor:8/patch:16. O handshake do módulo JIT e os campos `CoreVersion` de JIT/AOT usam esse mesmo valor; o descritor C AOT o chama de `core_version`. Não existe um contador separado de contrato JIT ou de versão da API. A compatibilidade binária ainda exige impressões digitais de cabeçalhos públicos, layouts de descritores, verificações de cadeia de ferramentas e de plataforma; o AOT também verifica a identidade de implementação do Core. Recompile consumidores C++ estáticos e binários de backend com cabeçalhos e bibliotecas correspondentes. Versões de lançamento de pacotes permanecem metadados independentes.

## Propriedade e seleção

Consulte [Backends de VM substituíveis](vm-backends.md#vm-provider-assembly).

[O módulo opcional AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/pt-BR/index.md)
é proprietário da IR, rebaixamento, emissão nativa, execução Linear portátil, adaptadores de ABI,
alvos diretos e memória temporária (*scratch*) de execução. Seus cabeçalhos privados e macros de
arquitetura não fazem parte do Core SDK. O Core informa `backend-services`; consulte
a descrição da fábrica selecionada para o alvo real e as capacidades nativas.

## Compilação e invocação

`EJitCompilationResult` distingue `Ready`, `Unsupported`, `Deferred` e
`Failed`. Código não suportado e adiamentos de recursos inalterados podem usar a VM;
uma falha de compilação é um erro. A publicação segue a validação de propriedade, serviço e
recurso. A identidade do programa inclui gerações de módulo e de vinculação nativa.

`EJitInvocationResult` distingue `NotEntered`, `Returned`,
`ControlTransfer` e `Failed`. Somente `NotEntered` permite repetição pelo interpretador.
Uma vez entrado, falhas, `throw`, saída e cancelamento se propagam sem repetir
efeitos colaterais. Valores retornados são verificados pelo Core. Executáveis retêm seu código
e o proprietário do módulo; contextos de invocação, tokens de quadro e visualizações de dados são emprestados.
Após uma chamada aninhada ou reentrada do host, readquira o armazenamento emprestado de objeto/contêiner.

Os cabeçalhos de serviço públicos são `VeroScriptJitRuntimeServices.h`,
`VeroScriptJitFrameServices.h`, `VeroScriptJitValueServices.h`,
`VeroScriptJitCallServices.h` e `VeroScriptJitScalarServices.h`.
Eles preservam a semântica do interpretador para cópia, referências, campos `const`,
despacho de métodos, notificações de mutação, erros e profundidade lógica de chamadas.

Um proprietário fornecido via `SetJitProgramOwner` mantém viva uma geração imutável de módulo:
não altere seu conteúdo por meio de outro alias mutável. Substitua módulos
em um limite ocioso. A execução direta em `VeroScriptVm` não avança automaticamente
a geração do programa ou o proprietário configurado. Se valores sobreviverem a uma mudança de programa,
o host deve atualizar essa identidade e manter o módulo definidor vivo para limpeza
ou migração suportada. A substituição e o recarregamento da Session gerenciam essa identidade.

## Política, estatísticas e reutilização de Session

`FJitPolicy` controla aquecimento (*hotness*), tentativas de compilação, decisões em cache e compilação
antecipada (*eager*). Orçamentos de política zero significam capacidade ilimitada. `Vm` ignora o
backend; `Mixed` aguarda aquecimento; `Jit` prefere compilação sujeita à política.
A governança de execução e as capacidades do backend selecionam um caminho JIT controlado validado
ou a VM. Depuração e caminhos não suportados mantêm a VM.

`bReuseSessionCode` tem como padrão `true`. Invocações elegíveis de `Run`, `CallFunction`, `CallMethod`
e chamáveis retidos alugam o mesmo cache de geração e cota cumulativa de
compilação, incluindo orçamentos de política ilimitados. A reutilização exige uma fábrica
injetada e um modo diferente de VM; execução persistente e callbacks estáveis podem reutilizar código. Catálogos nativos publicam revisões de runtime por meio de `IHostBindingCatalog::GetRevision()`. Alterações de política/configuração,
`Reload` e `Clear` invalidam o estado retido. Um recarregamento com falha preserva o programa anterior.

`FSessionJitCacheLimits` tem como padrão 8 MiB de executável e 32 MiB de payload retido;
zero não permite retenção para essa categoria. O scratch é incluído no payload
retido. A recusa de recursos faz fallback sem cobrar novamente a cota de compilação consumida.
`FSessionJitCacheStats` relata a contabilização consolidada da geração. `FJitStats` é o
snapshot da última execução; contadores de caminho específicos do backend descrevem a execução real.
`NativeTypedLoopExecutions`, `DirectNativeCalls` e `CostModelVmFallbacks`
permanecem distintos. Um fallback do modelo de custo não é uma falha de execução.

## Concorrência

O Core é proprietário da criação de tarefas, joins, timeouts, cancelamento cooperativo, canais,
mutexes, semáforos e valores sincronizados. Canais bloqueados observam o fechamento.
Workers compartilham fábricas imutáveis e o programa próprio, enquanto instâncias,
estatísticas, scratch e erros permanecem locais. A conclusão de tarefas libera raízes da linguagem.

## Validação

Alterações exigem regressões de contrato, diferenciais de backend, tempo de vida, depuração e concorrência.
Compile o módulo habilitado, desabilitado e habilitado sem emissão nativa.
Uma árvore de código-fonte separada sem o módulo deve compilar o Core e consumidores C++.
Preserve os portões de desempenho existentes e teste a injeção explícita de SDK.

<a id="construction-dispatch"></a>

Durante a construção ou destruição, alvos virtuais devem ser resolvidos por meio da fase atual de tempo de vida do Core. `bConstructionIncomplete` e `bDestroying` exigem essa verificação; `GetTypeName` e `RuntimeTypeIndex` ainda descrevem o objeto real e o layout de campos. Uma otimização deve recusar antes de efeitos colaterais quando não puder preservar o despacho de fase e não deve reutilizar um cache virtual comum do tipo real. Chamadas não virtuais explicitamente vinculadas e entradas de construtor nativo selecionadas pelo Core mantêm seus caminhos existentes.

## Diagnósticos de execução

`PlanReason` / `PlannedKind` descrevem o plano em cache atual quando o snapshot é consultado. `Fallbacks` retém eventos históricos de rejeição dessa execução, incluindo decisões de aquecimento antes de uma compilação bem-sucedida.

A coleta detalhada usa o despacho instrumentado da VM oficial, o que pode reduzir a fusão de instruções e expor limites adicionais de chamada ao Core. Seus tempos e contagens de limites não são uma medição do caminho desabilitado. Contadores agregados de entradas reais permanecem disponíveis sem coleta detalhada.

`NativeLeafEntries` / `NativeCfgEntries` contam artefatos compilados. `NativeLeafExecutions` / `NativeCfgExecutions` contam entradas executáveis reais, incluindo entradas terminadas com erros. Entradas controladas, laços tipados e chamadas diretas aninhadas mantêm seus contadores separados. `ScalarNativeFastPathCalls` conta apenas o caminho rápido escalar nativo do host. Entradas Linear, Bridge e trampolim de VM têm contadores separados. Esses eventos se sobrepõem e não devem ser somados como chamadas de script independentes.

Configure `FJitPolicy::Diagnostics` antes da execução: defina `MaxFunctions` (por exemplo 128), `MaxDepth` (256) e opcionalmente `bMeasureTime`. Após a execução, consulte `VeroScriptVm::GetJitDiagnostics()` ou `VeroScriptSession::GetLastJitDiagnostics()`. Os registros contêm identidade da função no escopo da geração, módulo, tipos de entrada reais, resultados, histogramas de fallback e nanossegundos inclusivos/próprios opcionais. Apenas limites de chamada ao Core são registrados; operações embutidas (*inlined*) e recursão nativa direta sem entrada no Core não têm registros separados. Tempos inclusivos se sobrepõem; o tempo próprio subtrai apenas filhos registrados. A execução mais externa redefine o snapshot; reentrada e limpeza pertencem a essa execução. `ResetJitStats()` também o limpa.

Defina `MaxSites` junto com `MaxFunctions` para coletar registros limitados de locais de laço e chamada direta. `BytecodeOffset` identifica uma localização no plano JIT executado. O *inlining* pode deslocar offsets em relação ao bytecode original da função. Use diagnósticos de código-fonte para localizações de código-fonte.

O padrão `MaxFunctions=0` não realiza alocação de registros, leituras de relógio ou registro de logs. A coleta é limitada a 4096 funções, profundidade 32768 e 4096 bytes por nome/motivo. `DroppedRecords` marca cobertura parcial. Desabilite a medição de tempo para coleta apenas de contagens. Faça benchmarks com diagnósticos desabilitados e execute uma passagem de diagnóstico separada.

`GetFunctionReason()` / `GetFunctionFallbackReason()` expõem decisões de compilação e a última rejeição em tempo de execução, incluindo planos bem-sucedidos da VM. Limitações obrigatórias de exceção, referência e propriedade são distintas da seleção do modelo de custo; restrições desconhecidas em tempo de execução usam `RuntimeGuard`. `CostModelVmFallbacks` exclui fallbacks obrigatórios de `finally`/ref. Um fallback razoável para a VM continua sendo parte da política normal de execução.

`finally` mantém o desenrolamento (*unwinding*) do Core e a limpeza limitada. A ordem/contagem de getters e o estado explícito de vinculação permanecem inalterados. Uma expressão escalar limitada pode atualizar uma captura por referência simples gravável sem callbacks ou governança; capturas com alias/múltiplas, wrappers somente leitura, origens de mutação e sondagens falhas mantêm a execução canônica. Caches de busca de quadro reutilizados são protegidos por função, módulo e geração.

Contadores agregados são mapeados por meio das APIs existentes de C Interop, C++, C# e Python. Snapshots detalhados estão disponíveis em Core/C++. Recompile Core, VM, JIT, Interop e consumidores nativos correspondentes após essas alterações de layout público/serviço.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/jit-and-concurrency.md) · [de-DE](../de-DE/jit-and-concurrency.md) · [es-ES](../es-ES/jit-and-concurrency.md) · [fr-FR](../fr-FR/jit-and-concurrency.md) · [it-IT](../it-IT/jit-and-concurrency.md) · [ja-JP](../ja-JP/jit-and-concurrency.md) · [ko-KR](../ko-KR/jit-and-concurrency.md) · [pt-BR](jit-and-concurrency.md) · [ru-RU](../ru-RU/jit-and-concurrency.md) · [zh-CN](../zh-CN/jit-and-concurrency.md) · [zh-TW](../zh-TW/jit-and-concurrency.md)
