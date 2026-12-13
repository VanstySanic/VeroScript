# Runtime C# e adaptador Interop

## Estatística de laços tipados

`NativeTypedLoopExecutions` conta invocações de kernels nativos de laços tipados, incluindo uma invocação que termina após relatar uma falha de tempo de execução visível no código-fonte. É um contador de observabilidade de execução, não um contador de sucesso.

`VeroScriptCSharp` é um wrapper gerenciado sobre `VeroScriptInterop`. O wrapper
é responsável por conversões ergonômicas, concessões (leases), raízes de callbacks e
exceções gerenciadas; a ABI C é responsável pelo layout nativo, pelos valores de status e
pelas regras de ciclo de vida.

## Portão de compatibilidade

`VeroScriptRuntime` expõe a versão da ABI, a versão semântica do runtime, a plataforma do host,
os bits de capacidade, o idioma atual, o JSON de idiomas disponíveis e operações de
carregamento e mesclagem de catálogos. `EnsureCompatible()` é o portão de entrada gerenciado.
A versão da ABI e a versão semântica do produto são valores distintos e nunca devem ser
combinados em uma mesma string de versão exibida.

`EnsureCompatible()` compara o valor completo da ABI com `SupportedAbiVersion`, atualmente `0x00000102` (0.1.2). Qualquer incompatibilidade lança `NotSupportedException`; uma versão principal correspondente ou uma ABI numericamente mais nova não é suficiente. Mantenha `NativeMethods.AbiVersion`, o cabeçalho nativo, o contrato de API pública e a documentação do pacote alinhados sempre que a ABI mudar.

`LoadCatalogDirectory` substitui a árvore de catálogos do runtime após validar sua linha de
base `en-US`. `MergeCatalogDirectory` adiciona uma árvore validada aos catálogos atuais e pode
permitir explicitamente que IDs existentes sejam substituídos. Um host gerenciado deve
escolher entre substituição e ampliação de forma deliberada; ele não deve emular a mesclagem
de catálogos copiando arquivos JSON para um diretório de saída nem fixando uma lista de
culturas no código.

## Sessão e identificadores

`VeroScriptSession` é proprietária do identificador nativo da sessão e das raízes gerenciadas
registradas. As operações da sessão devem seguir as regras subjacentes de estado ocioso/em
execução e de thread criadora. `VeroScriptValue` pode ser proprietário de um valor nativo ou
expor uma visualização emprestada dentro de um `BorrowScope`; valores emprestados não podem
escapar do escopo. `VeroScriptPackage` é proprietário de um identificador de pacote, expõe
metadados do pacote e bytes canônicos assinados e rastreia se o módulo compilado ainda está
disponível para carregamento.

`VeroScriptCallable` registra uma thread proprietária quando solicitado. O descarte enquanto
uma invocação está ativa é adiado até que a chamada nativa libere o identificador.
Isso protege apenas o ciclo de vida; não torna legal a invocação entre threads.

## Marshaling

O adaptador realiza marshaling explícito de inteiros de largura fixa, valores de ponto
flutuante, booleanos, strings UTF-8, strings largas, enumerações, objetos do host, buffers,
arrays, mapas, conjuntos, filas, pilhas, deques e canais. Auxiliares UTF-8/UTF-16 e concessões
de buffers nativos devem preservar a propriedade e copiar qualquer visualização emprestada
antes que seu proprietário seja liberado.

Exceções gerenciadas são capturadas nas fronteiras de callbacks nativos e convertidas para o
canal de erro da ABI. Elas não devem cruzar um quadro de callback C sem gerenciamento.

## Domínios de execução da VM

Consulte [Sessões e runtime em C# — Seleção independente de VM](../../User/pt-BR/session.md#vm-execution-domain).

## Configuração, cancelamento e JIT

`VeroScriptConfiguration` é aplicada antes de carregar ou executar uma sessão. Seus campos
de execução são `MaxCallDepth`, `MaxInstructions`, `TimeoutMilliseconds`,
`EnableExecutionControl`, `CapabilityPolicyEnabled`, `AllowedScriptCapabilities` e
`ExecutionBackend`, além das sobreposições de código-fonte e da política de importação.
Valores zero de instruções e tempo limite deixam o respectivo limite ilimitado. Quando a
política de capacidades está habilitada, os sinalizadores permitidos controlam os efeitos
colaterais da biblioteca padrão em arquivos, ambiente, console e tarefas; a VM deve impor
qualquer restrição antes que qualquer entrada JIT possa contorná-la.

`RequestCancellation` marca o objeto nativo de controle de execução e é seguro para chamada a
partir de uma thread não proprietária. É cooperativo e não interrompe um callback que já esteja
em execução em código nativo ou gerenciado. `SetJitPolicy` aplica configurações de compilação
adaptativa e invalida o estado compilado reutilizável. `GetLastJitStats` retorna o delta mais
recente com escopo de execução. Invocações comuns elegíveis de `CallFunction` reutilizam código
compilado entre novas instâncias da VM por padrão; variáveis globais e objetos de script não
persistem entre chamadas. Defina `VeroScriptJitPolicy.ReuseSessionCode` como `false` para
desativar. A reutilização exige um backend efetivo diferente de VM e um catálogo nativo de
vinculação versionado. Alterações em vinculações, observadores ou na geração do programa
invalidam o código retido. A execução governada pode reutilizar um contexto com requisitos de
governança correspondentes. Orçamentos zero de tentativas de compilação ou de entradas em cache
significam contagens ilimitadas; os tetos em bytes de código nativo retido e de carga útil
completa continuam valendo.

A execução `Mixed` governada usa a VM por padrão. Habilite
`VeroScriptJitPolicy.EnableControlledMixed` somente após medir a carga de trabalho de destino.
A seleção explícita de `Jit` independe dessa opção. Entradas não suportadas ou com preferência
pela VM mantêm o fallback governado para a VM. A capacidade `ControlledExecution` do backend
relata suporte, enquanto `ControlledNativeExecutions` e `AotExecutions` relatam invocações
reais de entradas nativas controladas e AOT.

`SetJitCacheLimits` e `GetJitCacheLimits` controlam os tetos de código nativo e de carga útil
retida completa. Os padrões são 8 MiB e 32 MiB; zero não permite retenção desse recurso.
`GetJitCacheStats` retorna tentativas cumulativas de compilação, bytes retidos consolidados e a
trava de limite de recurso para o contexto de cache atual. Não é um contador de memória ao vivo
nem de pico do processo. Esses métodos opcionais exigem `VeroScriptCapabilities.SessionJitCache`
e lançam `NotSupportedException` quando um runtime compatível implantado separadamente não o
possui. A inicialização retida usa a VM. Chamadas elegíveis na mesma geração podem reutilizar
código compilado. `GetReloadStatus()` lê o instantâneo nativo de operação e geração na thread
criadora quando `VeroScriptCapabilities.ReloadStatus` está disponível.

## Operações de sessão

A sessão gerenciada suporta `LoadSource`, `LoadFile`, `LoadPackage`, `Reload`,
`ReloadPackage`, `BuildPackageFile`, `Run`, diagnósticos, entrada, verificações de existência
de funções e métodos, `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`,
`Construct`, acesso a campos/globais e `ApplyClassDefaults`. A forma de contorno (bypass)
ignora apenas o interceptador de entrada; chamadas aninhadas feitas pelo corpo invocado
continuam interceptáveis.

A integração com o host inclui registro de funções, anotações, tipos/membros do host,
protocolos, aliases de tipo, tipos genéricos do host, interceptadores de instância,
manipuladores de mutação e serializadores externos. Os JSONs de reflexão e de vinculação são
saídas de inspeção. `VeroScriptValue` também expõe operações de sequência/mapa/conjunto/canal,
e `VeroScriptCallable` retém e invoca uma função sob sua política configurada de ciclo de vida
de thread proprietária e `this` fraco.

## Diagnósticos e ciclo de vida gerenciado

`GetDiagnostics`, `GetDiagnosticArguments` e `FormatDiagnostic` preservam o ID estruturado da
mensagem, o rótulo do arquivo, as coordenadas de origem e os argumentos de substituição.
`VeroScriptRunResult` relata sucesso da execução, estado de saída, código de saída e contagem
de diagnósticos; os chamadores não devem substituir o resultado por uma mensagem impressa.
Valores emprestados expiram com seu `BorrowScope`, exceções de callback são capturadas e
relançadas após a enumeração nativa, e buffers nativos são copiados antes que sua concessão
seja liberada.

## Mapeamento de estatísticas JIT

O instantâneo gerenciado `VeroScriptJitStats` preserva a separação entre caminhos rápidos
escalares, tipos de entrada de trampolim e chamadas nativas diretas aninhadas.
`DirectNativeCalls` não é uma contagem de compilação e não deve ser combinado com
`ScalarNativeFastPathCalls`. Esses valores descrevem o instantâneo da última execução; eles não
alteram o backend solicitado nem estabelecem um novo contrato de ABI/versão. Entradas não
suportadas ou protegidas continuam recorrendo à VM.
`CostModelVmFallbacks` é o subconjunto de `Fallbacks` selecionado porque um caminho compilado
válido tem previsão de custo maior que o da VM. `NativeTypedLoopExecutions` conta invocações de
kernel, incluindo aquelas encerradas após uma falha de tempo de execução visível no
código-fonte; não é uma contagem de sucesso. Verifique
`VeroScriptJitBackendCapabilities.NativeCode` e `VeroScriptJitBackendCapabilities.NativeTypedLoops`,
respectivamente; nenhuma dessas capacidades pode ser inferida a partir de `HostPlatform`.
`VeroScriptJitCacheStats` tem um ciclo de vida diferente: descreve o contexto reutilizável
cumulativo e consolidado e é redefinido quando a política, os limites, o backend, o módulo ou o
estado relevante de observabilidade do host invalidam esse contexto.

Consulte [Sessões e runtime em C# — Seleção explícita de JIT](../../User/pt-BR/session.md#jit-backend-capabilities).

Consulte [Sessões e runtime em C# — Seleção explícita de JIT](../../User/pt-BR/session.md#diagnostic-translation).

## Descarte de callables retidos

Consulte [Sessões e runtime em C# — Descarte de callables retidos](../../User/pt-BR/session.md#callable-disposal).

Marque chamadas nativas que podem executar callbacks gerenciados com `NativeLifetime(..., mayInvokeCallbacks: true)`, incluindo chamadas que liberam valores e acionam limpeza de script. Após um fechamento bem-sucedido, adie a liberação das raízes de callback até que a chamada mais externa desse tipo naquela thread tenha retornado. Consulte [Descarte de sessão](../../User/pt-BR/session.md#session-disposal).

<a id="managed-marshalling-maintenance"></a>

Chamadas nativas mantêm vivos os proprietários gerenciados de valores e pacotes até que a execução e a cópia de visualizações nativas terminem. Operações bloqueantes de canal e visitantes de mapa/conjunto retêm seu receptor, e listas de argumentos ou elementos retêm cada wrapper de valor produzido por seu indexador até o término do uso nativo. Isso evita finalização prematura pelo GC; as regras de descarte explícito e de escopo de callback continuam válidas. Verificações de regressão forçam o GC durante recebimentos nativos, visitantes e marshaling de listas sob demanda, usando execução .NET 8/9 otimizada e consumidores de pacote NativeAOT.

O marshaling nativo de argumentos e elementos retém um instantâneo dos wrappers de valor exatos que forneceram os identificadores. Se um indexador de lista ou um callback gerenciado substituir uma posição do array de entrada, o wrapper original permanecerá vivo até que o uso nativo termine, e a regravação de `ref`/`out` atualizará esse wrapper original. Testes de regressão forçam o GC após a substituição durante a construção de mapas, chamadas diretas de função e invocação de callables retidos.

[Android e iOS / MAUI](../../User/pt-BR/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

O empacotamento com suporte móvel usa esse mesmo projeto e identidade de pacote: `VeroScriptIncludeMobile=true` inclui os alvos desktop .NET 8/9 e ambos os alvos Android/iOS .NET 10 com o SDK nativo verificado.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/runtime-and-interop.md) · [de-DE](../de-DE/runtime-and-interop.md) · [es-ES](../es-ES/runtime-and-interop.md) · [fr-FR](../fr-FR/runtime-and-interop.md) · [it-IT](../it-IT/runtime-and-interop.md) · [ja-JP](../ja-JP/runtime-and-interop.md) · [ko-KR](../ko-KR/runtime-and-interop.md) · [pt-BR](runtime-and-interop.md) · [ru-RU](../ru-RU/runtime-and-interop.md) · [zh-CN](../zh-CN/runtime-and-interop.md) · [zh-TW](../zh-TW/runtime-and-interop.md)
