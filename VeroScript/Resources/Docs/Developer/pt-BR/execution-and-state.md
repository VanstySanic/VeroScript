# Execução, estado e pacotes do núcleo

[Backends de VM substituíveis](vm-backends.md)

## Estado da VM

Consulte [Backends de VM substituíveis](vm-backends.md#vm-provider-assembly).

## Metadados de bytecode e fluxo de controle

O bytecode carrega os metadados necessários para preservar o comportamento do código-fonte e dos pacotes: flags de parâmetro por referência, nomes e tipos de captura de closure, estado de função somente declaração ou abstrata, tabelas de interface e enum, propriedade de arquivos de depuração, regiões de exceção, intervalos de `finally`, intervalos de inicializadores globais e propriedade de componentes de pacote. Opcodes de referência, casts verificados e opcionais, `throw` e limpeza de regiões protegidas são operações semânticas, não otimizações intercambiáveis da VM. Serialização, recarregamento a quente, reflexão e ferramentas devem manter os metadados associados alinhados com as tabelas executáveis.

## Workers e sincronização

Variáveis globais de script e campos estáticos de classe são isolados por worker nativo. Um registro de tarefas de worker e seus IDs de tarefa são locais ao worker. `channel<T>` é a capacidade explícita sincronizada entre workers; callbacks do host e estado nativo alcançável exigem sincronização fornecida pelo host. Um worker não pode usar um ID de tarefa de outro worker como se fosse local.

## Pacotes e recarregamento

O carregamento de pacotes valida metadados de módulo e o formato de entrada de aplicação/biblioteca. O recarregamento de sessão é opcional e prepara uma substituição antes da confirmação. Recarregamentos baseados em arquivo, módulo compilado e pacote possuem entradas distintas. Um recarregamento com falha deve manter o módulo funcional anterior e expor um diagnóstico estruturado.

## Depuração e diagnósticos

Localizações de depuração, quadros de pilha, variáveis, pontos de interrupção, avaliação e motivos de parada são contratos públicos de dados consumidos por Tooling e DAP. IDs de diagnóstico, intervalos de código-fonte e argumentos de substituição são dados de máquina estáveis; mensagens localizadas são apresentação.

## Governança de execução

`FExecutionLimits` contém um limite de instruções e um timeout de tempo real; zero significa ilimitado para esse campo. `FExecutionControl` é um objeto de controle compartilhado seguro para threads. Um host pode chamar `RequestCancel` enquanto `Run` está ativo, e a VM observa a solicitação em pontos cooperativos de execução. O cancelamento nunca interrompe à força um callback nativo ou um callback gerenciado já em andamento, portanto o estado de callback do host ainda exige sua sincronização normal.

`FScriptCapabilities` é a política de efeitos colaterais da biblioteca padrão. A política pode restringir operações de arquivo, ambiente, console e tarefas. A configuração padrão é permissiva; quando um host fornece restrições, o caminho de execução deve impô-las antes que qualquer entrada JIT possa ser executada. Esta é uma política de segurança, não apenas uma dica de otimização. `FEngineConfig` carrega esses limites, controle e capacidades junto com sobreposições de código-fonte e o `EExecutionBackend` solicitado.

Limites de execução, controle de cancelamento ativo e capacidades restritas usam o caminho do interpretador quando necessário para imposição. Anexação de depurador, intervalos de inicialização retidos e limpeza limitada usam `Vm`; o backend solicitado permanece um valor de configuração e não deve ser relatado como o backend efetivo em diagnósticos.

## Limpeza reentrante e transferências de exceção

A liberação de valores pode invocar destrutores de script que reentram na execução e realocam o armazenamento de quadros de chamada. Mantenha índices de quadro através dessas chamadas e readquira referências de quadro depois. Leituras de operandos de bytecode devem permanecer acima do `StackBase` do quadro atual; a limpeza de desenrolamento entre quadros libera operandos salvos explicitamente.

Um retorno ou exceção pendente pertence à sua continuação `finally` envolvente. Laços e `throw` capturados localmente dentro de `finally` preservam essa transferência; uma transferência que sai da região libera valores substituídos pelo caminho normal de propriedade. Uma exceção de limpeza não capturada pode substituir uma exceção de script em propagação, enquanto uma exceção capturada dentro de um destrutor deve preservar a exceção externa. Falha de execução e reutilização da VM devem liberar objetos de exceção pendentes. Verifique esses casos em `VeroScriptExceptionTests`, incluindo modos de depurador e de limite de instruções; a execução governada ainda deve contar e verificar `throw` de forma independente.

## Serviços numéricos

`VeroScriptNumerics.h` fornece valores imutáveis `FBigInteger`/`FRational` e operações transacionais `noexcept` `Numerics::Try*`. `FNumericError` usa metadados fixos; falhas de alocação não alocam strings de erro. Cópia/movimentação/troca/destruição não alocam e valores movidos tornam-se zero. Valores imutáveis podem ser compartilhados entre threads do host; cada operação precisa de seu próprio contexto e callback de trabalho sincronizado.

`FNumericOperationContext` combina `FNumericLimits` com um callback de trabalho emprestado síncrono. Um limite zero seleciona um padrão finito: 65.536 bits de valor (máximo rígido 1.048.576), 1 MiB de entrada/saída, 16 MiB de scratch e 16.777.216 unidades de trabalho por operação. O scratch mede o armazenamento nativo de trabalho solicitado, incluindo saídas pendentes; não é o heap da VM nem o RSS do processo. Operações rejeitadas preservam saídas.

Defina limites antes da execução por meio de `VeroScriptVm::SetNumericLimits`, `FEngineConfig::NumericLimits` ou `VeroScriptSession::SetNumericLimits`. Workers herdam limites. O trabalho numérico participa do orçamento ativo de instruções, timeout e cancelamento, incluindo inicialização global. `VeroScriptNumericBindings.h` converte valores verificados do Core de/para `FValue` e fornece a interface de serviço nativo. C Interop expõe `VS_INTEROP_CAP_NUMERICS`, `vs_interop_numeric_parse/to_text/convert`, consultas de tipo verificadas e um setter de limite de sessão; strings retêm seu comprimento explícito. Mapeamento direto específico de linguagem para BigInteger/Fraction não é automático. O AOT independente rejeita operações numéricas em tempo de execução.

Hooks de pacote usam os mesmos serviços com `Packages::FLimits::HookNumericLimits` antes da inicialização. O formato de pacote, o protocolo de registro e as regras de números JSON não mudam.

```cpp
#include "VeroScriptNumerics.h"

VeroScript::FNumericOperationContext context;
VeroScript::FNumericError error;
VeroScript::FBigInteger value;
bool parsed = VeroScript::Numerics::TryParse("18446744073709551616", value, context, error);
```

## variant / FValueRoot

Consulte [SDK Interop — variant](../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#exported-value-lifetime).

`FVariantTypeDescriptor` é validado pela VM antes do boxing. `Variant::Box` e `Variant::Snapshot` reutilizam a clonagem normal. Caixas (*boxes*) não expõem armazenamento mutável de payload. `VisitValueGraph` inclui caixas, objetos, closures e contêineres; a aposentadoria nunca invoca script em uma thread de finalizador. Reserve slots de resultado antes de executar callbacks ou clonar payloads e, em seguida, confirme sem alocação. A atividade externa drena valores aposentados após a execução. Um fechamento de sessão solicitado dentro de um callback conclui o encerramento após a chamada ativa.

A VM suporta a semântica completa. Mixed/asmjit fazem fallback seguro para a VM em instruções de variant não suportadas. Bytecode portátil e pacotes preservam declarações e instruções. O AOT independente C++, C# e Python rejeita dependências de variant explicitamente antes de gerar saída. O depurador expõe filhos somente leitura `$present`, `$type` e `$value`; `type<variant>().kind()` retorna `"variant"`.
Pontos seguros de chamada protegem argumentos e receptores emprestados durante a execução. Na saída, eles mantêm vivos valores de retorno, objetos construídos e resultados de argumentos graváveis até que o chamador possa retê-los; empréstimos somente de entrada terminam com a chamada. Uma falha ao drenar valores aposentados transforma uma chamada bem-sucedida em uma falha em tempo de execução; um erro de execução existente permanece primário. O fechamento relata falhas de limpeza por meio do fluxo de diagnóstico do host.

## Raízes de callback assíncrono nativo

Uma chamada nativa ativa pode reter funções e capturas por meio de `IScriptCallInvoker::RetainForGeneration`. Armazene seu `FValueRoot`, nunca o invocador emprestado, VM ou Args. A aposentadoria pode ocorrer em outra thread; o acesso e a limpeza da linguagem permanecem na thread proprietária. Exportações comuns e raízes de conclusão protegem o mesmo grafo vivo.

Pontos seguros nativos drenam raízes de conclusão; `DrainGeneration` preserva raízes comuns de empréstimo do host. O trabalho de destrutor conta contra o orçamento ativo de execução, cancelamento e prazo absoluto. Sessions persistentes retêm raízes para sua geração. Retorno de nível superior, substituição, recarregamento ou fechamento em VM direta as invalida. Exportações comuns ainda bloqueiam substituição. Uma falha de compilação preserva a geração antiga; invalidação após o início da migração não é desfeita por reversão.

## Caches de preparação e serviços de execução JIT

`VeroScriptProgramPreparation::TryGetCacheInputFingerprint` admite uma busca antecipada em cache somente quando a entrada analisada não precisa de execução de processadores, reprodução de pacotes ou validação de vinculação de host. Combine essa impressão digital com as impressões digitais completas de código-fonte e resolução do carregador e com a identidade de compilação do compilador. Uma busca recusada usa preparação normal e validação de dependências do programa preparado. Metadados de código-fonte e limites efetivos de avaliação de constantes participam dessa identidade.

`ICompiledFunctionServices::ExecuteBlock` amortiza a fronteira nativo-para-Core para uma sequência limitada de instruções. Cada instrução ainda executa suas verificações normais de orçamento, timeout, cancelamento e permissão; um desvio, retorno ou falha encerra a sequência. Isso não habilita execução governada sem verificação nem altera a política padrão Mixed governada.

Caches JIT emprestados, não retidos e de workers isolados preparam a entrada primeiro; chamados alcançados permanecem elegíveis para compilação. Caches retidos reutilizam uma preparação concluída somente para os mesmos requisitos de execução. Caminhos não suportados ou não lucrativos continuam pela VM.

Essas alterações de serviço C++ exigem recompilar Core, backends e consumidores do SDK a partir de código-fonte correspondente.

A entrada de módulo inteiro ainda segue o orçamento configurado de compilação antecipada.

`FJitCompiledFunction::bPreferVmForExecution` permite que um backend publique uma preferência pela VM independente da entrada. O Core aplica preferências em cache antes de ativar serviços de backend; estatísticas de fallback, verificações normais da VM e despacho independente de chamados permanecem disponíveis.

## Limpeza limitada após interrupção

Consulte [Embarque em C++ — Limpeza limitada após interrupção](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md#bounded-interruption-cleanup).

## Propriedade do memo de compatibilidade de tipos

`VeroScriptVm::IsActiveObjectTypeAssignableTo` armazena em cache a compatibilidade canônica exata de classe/interface por módulo e `ProgramGeneration`. O memo pertence a cada contexto de execução e é limpo na alteração de módulo/geração ou quando seu limite de 4096 entradas é atingido. Programas imutáveis próprios permitem reutilização fora de chamadas ativas. Programas emprestados armazenam em cache apenas durante a execução e são limpos entre chamadas em `BeginExecutionGovernance`; aliases e nomes não canônicos mantêm a resolução autoritativa de metadados. Preserve essas condições de propriedade e invalidação ao otimizar chamadas JIT, cópias de valor ou consultas do host.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/execution-and-state.md) · [de-DE](../de-DE/execution-and-state.md) · [es-ES](../es-ES/execution-and-state.md) · [fr-FR](../fr-FR/execution-and-state.md) · [it-IT](../it-IT/execution-and-state.md) · [ja-JP](../ja-JP/execution-and-state.md) · [ko-KR](../ko-KR/execution-and-state.md) · [pt-BR](execution-and-state.md) · [ru-RU](../ru-RU/execution-and-state.md) · [zh-CN](../zh-CN/execution-and-state.md) · [zh-TW](../zh-TW/execution-and-state.md)
