# Sessões e runtime em C#

## Implantação

Faça referência ao pacote `VeroScript.CSharp` e implante uma biblioteca compartilhada
`VeroScriptInterop` confiável para o sistema operacional e a arquitetura. O pacote gerenciado
não instala um runtime .NET nem ativos nativos de RID. Se a biblioteca nativa não estiver em
um diretório seguro do carregador, defina `VEROSCRIPT_INTEROP_LIBRARY` com um caminho absoluto.
Caminhos relativos de biblioteca são rejeitados para evitar ambiguidade na busca no diretório
de trabalho. Defina esse caminho antes da primeira chamada ao SDK. Chamadas subsequentes
reutilizam a biblioteca nativa selecionada.

O pacote fornece ativos gerenciados para .NET 8 e .NET 9. O host escolhe a implantação
dependente de framework ou autocontida; a biblioteca nativa ainda deve corresponder à
arquitetura do processo.

## Configuração

`VeroScriptConfiguration` inclui:

| Propriedade | Significado |
| --- | --- |
| `ImportPaths` | Caminhos adicionais de busca de módulos. |
| `ImplicitImportPaths` | Arquivos importados implicitamente em cada módulo de código-fonte. |
| `ScriptArguments` | Argumentos passados para `main(string[] args)`. |
| `Defines` | Macros semelhantes a objetos ou definições de compilação condicional. |
| `StandardLibrarySearchPaths` | Raízes adicionais da biblioteca padrão. |
| `SourceOverlays` | Sobreposições de caminho/código-fonte em memória. |
| `PredefinedMacros` | Macros estruturadas no estilo do host. |
| `BytecodeCacheDirectory` e `UseBytecodeCache` | Localização e chave de ativação do cache de bytecode. |
| `MaxCallDepth` | Limite de recursão por execução; zero usa o padrão do runtime. |
| `MaxInstructions` | Número máximo de instruções executadas na VM e em caminhos JIT controlados elegíveis; zero significa ilimitado. |
| `TimeoutMilliseconds` | Limite de tempo de relógio de parede para execução; zero significa ilimitado. |
| `EnableExecutionControl` | Habilita o cancelamento cooperativo para a sessão. |
| `CapabilityPolicyEnabled` | Habilita a política de efeitos colaterais da biblioteca padrão. |
| `AllowedScriptCapabilities` | Concede capacidades de arquivo, ambiente, console e criação de tarefas quando a política está habilitada. |
| `ExecutionBackend` | `Vm`, `Mixed` (padrão) ou `Jit`. |
| `AllowCircularImports` | Indica se grafos cíclicos de módulos são permitidos. |
| `AllowProjectWideAccess` | Indica se declarações não exportadas são compartilhadas em todo o projeto. |

Aplique a configuração antes de carregar o código-fonte:

```CSharp
session.ApplyConfiguration(new VeroScriptConfiguration
{
	ImportPaths = ["modules"],
	ScriptArguments = ["release"],
	ExecutionBackend = VeroScriptExecutionBackend.Mixed,
	UseBytecodeCache = true,
	AllowCircularImports = true,
});
```

## Carregamento, execução e chamadas

`LoadSource` compila um buffer de código-fonte em memória e `LoadFile` carrega um arquivo.
`Run(VeroScriptRunMode.Script)` inicializa o módulo e invoca `main`; `Eval` usa o caminho de
avaliação incremental. `EvalOnce` executa a inicialização sem `main` e permite a execução JIT
de inicializadores com um backend selecionado. Sessões comuns inicializam um estado novo a
cada execução; sessões com recarregamento a quente retêm globais inicializadas e usam a VM
para a inicialização retida. O modo exige `VeroScriptCapabilities.EvalOnce`; runtimes mais
antigos lançam `NotSupportedException` antes da execução. Uma sessão também pode carregar ou
recarregar um `VeroScriptPackage`. `Clear` descarta o estado do programa carregado, e
`SetInput` fornece o buffer usado pelas funções de entrada da biblioteca padrão na próxima
execução.

Após o carregamento, use `IsLoaded` para inspecionar o estado da sessão e use `CallFunction`,
`CallMethod`, `Construct`, `GetField`, `SetField`, `GetGlobal` e `SetGlobal`. A sobrecarga que
aceita um `VeroScriptValue` de destino evita alocar um wrapper de retorno separado quando o
host já possui um.

Use `HasFunction` e `HasMethod` antes de chamadas opcionais. Habilite explicitamente o
recarregamento de código-fonte com preservação de estado antes de chamar `Reload`:

```CSharp
session.HotReloadEnabled = true;
var reloaded = session.Reload();
```

Chame `GetReloadStatus()` na thread criadora após `Reload`, `ReloadPackage` ou a execução que
inicializa a substituição. `Pending` significa que o candidato aguarda inicialização,
`RolledBack` restaura a geração anterior e `AppliedWithErrors` significa que o candidato foi
confirmado antes de um erro posterior. Inspecione `CommittedGeneration` e `OperationId` para
identificar o resultado. Para `ResetRequired`, chame `Clear` e recarregue o programa. Recrie a
sessão se ela não puder ser limpa. Essa consulta preserva os diagnósticos e exige
`VeroScriptCapabilities.ReloadStatus`.

Quando um resolvedor de backend rejeita `ApplyConfiguration`, ele lança `VeroScriptException` com o motivo nativo e preserva a política de cancelamento anterior. Uma alteração rejeitada de `HotReloadEnabled` também lança exceção. Inspecione `GetReloadStatus()` e siga a instrução de recuperação relatada. Falhas de cancelamento relatam a operação de cancelamento e seu status nativo. Quando o controle de execução está desabilitado, o erro nativo anterior permanece disponível para a thread criadora.

`VeroScriptRunResult` relata `Success`, `ExitRequested`, `ExitCode` e a contagem de
diagnósticos. Falhas de compilação e de script/runtime normalmente são retornadas como
`Success == false`. A rejeição nativa de propriedade também pode retornar uma execução com
falha e diagnósticos estruturados; verifique o resultado e `GetDiagnostics()`. Outras falhas
de status nativo lançam `VeroScriptException`; verificações gerenciadas de argumentos, ciclo
de vida e compatibilidade de ABI lançam suas exceções gerenciadas correspondentes.

## Limites de execução, cancelamento e capacidades

`MaxInstructions` e `TimeoutMilliseconds` são limites cooperativos por execução; zero
desabilita o limite correspondente. A VM e caminhos JIT controlados elegíveis preservam a
contabilização de instruções, os limites, o cancelamento e as restrições de capacidade. O modo
`Mixed` governado usa a VM por padrão; habilite `VeroScriptJitPolicy.EnableControlledMixed`
somente após medir a carga de trabalho de destino. A seleção explícita de `Jit` independe
dessa chave. Entradas não suportadas ou com preferência pela VM mantêm o fallback governado
para a VM. Um limite ou pedido de cancelamento não encerra à força um callback nativo ou
gerenciado do host que já esteja em execução.

Quando `EnableExecutionControl` é `true`, chame `RequestCancellation()` para solicitar o
cancelamento da execução ativa. Ele é seguro entre threads e é a única operação de sessão que
pode ser chamada de uma thread não proprietária. Mantenha a sessão ativa até o retorno da
chamada. A solicitação é cooperativa e só pode ser observada em pontos seguros de execução.
Aplicar uma configuração com sucesso redefine o token de cancelamento da sessão, permitindo
prepará-la para outra execução após um cancelamento.

Quando `CapabilityPolicyEnabled` é `true`, apenas os sinalizadores em
`AllowedScriptCapabilities` ficam disponíveis para efeitos colaterais da biblioteca padrão:
`FileRead`, `FileWrite`, `FileDelete`, `EnvironmentRead`, `EnvironmentWrite`, `ConsoleInput`,
`ConsoleOutput`, `TaskSpawn` e `ProcessDirectoryChange`. `chdir` exige tanto `EnvironmentWrite`
quanto `ProcessDirectoryChange`. A política cobre funções embutidas; callbacks do host
continuam responsáveis por sua própria autorização. Com a política desabilitada, essas funções
embutidas mantêm o comportamento padrão de permitir tudo.

## Diagnósticos e localização

Use `GetDiagnostics()` para registros estruturados e `GetDiagnosticArguments(index)` para
espaços reservados do catálogo. `FormatDiagnostic` formata um registro no idioma atual do
processo. `VeroScriptRuntime` expõe `AbiVersion`, `RuntimeVersion`, `HostPlatform`,
`Capabilities`, `CurrentLanguage` e o JSON de idiomas disponíveis. `GetLastError()` retorna o
texto de erro mais recente em nível de sessão quando uma falha de transporte ou adaptador
precisa de contexto adicional.

```CSharp
VeroScriptRuntime.CurrentLanguage = "zh-CN";
var diagnostic = session.FormatDiagnostic(0);
```

Mensagens de runtime usam o catálogo selecionado. Erros exclusivos do adaptador e espaços
reservados de fallback usam texto em inglês.

## Backends e política JIT

`Mixed` usa compilação JIT para funções suportadas e fallback para VM no restante. `Jit`
solicita compilação antecipada, mas não é um modo estrito sem fallback; `Vm` é somente
interpretador. Um depurador anexado força a execução na VM. O recarregamento a quente usa a VM
para a inicialização retida. Chamadas elegíveis podem usar o backend JIT selecionado.

```CSharp
session.SetJitPolicy(new VeroScriptJitPolicy(
	MixedHotCallThreshold: 2,
	MaxCompileAttempts: 256,
	MaxCachedEntries: 256,
	EagerCompileBudget: 64));
VeroScriptJitStats stats = session.GetLastJitStats();
```

As estatísticas descrevem a atividade de compilação, despacho, fallback, orçamento e caminho
rápido da execução mais recente. `DirectNativeCalls` conta chamadas JIT com escopo de geração
que alcançaram outra entrada nativa sem passar pela ponte de valores da VM. Esses são
contadores de diagnóstico, não garantias de desempenho. Meça execuções normais, sem depuração,
com entradas fixas e considere o aquecimento (warm-up).

### Capacidades e contadores do JIT nativo

`NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`, `LinearExecutions` e
`VmTrampolineExecutions` contam entradas executáveis comuns reais durante a execução mais
recente, incluindo entradas que saem com erros ou transferências de controle. As propriedades
`*Entries` correspondentes contam artefatos gerados. Um cache aquecido pode executar sem
compilar; `GetJitCacheStats().CompileAttempts` permanece cumulativo para o contexto de cache
retido. `ScalarNativeFastPathCalls` conta chamadas nativas do host; chamadas diretas e kernels
de laços tipados são eventos aninhados, portanto não os some às entradas comuns. Runtimes
compatíveis mais antigos retornam zero para contadores que não fornecem. Essas são
estatísticas agregadas; diagnósticos JIT opcionais por função continuam fazendo parte da API
nativa Core/C++.

`CostModelVmFallbacks` é o subconjunto de `Fallbacks` selecionado deliberadamente quando um
caminho compilado válido tem previsão de custo maior que o da VM; não é uma falha de
compilação nem uma mudança na semântica do script. `NativeTypedLoopExecutions` conta
invocações de kernels nativos de laços tipados, incluindo invocações que relatam uma falha de
tempo de execução visível no código-fonte. Não é um contador de sucesso. Verifique
`session.GetJitBackendInfo().CapabilityFlags` separadamente para
`VeroScriptJitBackendCapabilities.NativeCode` e
`VeroScriptJitBackendCapabilities.NativeTypedLoops`. Não infira nenhuma dessas capacidades a
partir de `HostPlatform` nem de um contador diferente de zero.

A capacidade `ControlledExecution` do backend relata suporte para execução JIT controlada.
`ControlledNativeExecutions` conta invocações de entradas nativas controladas, e
`AotExecutions` conta invocações de entradas AOT. Nem o suporte nem a adesão via política
garantem que uma entrada específica execute nativamente.

### Cache reutilizável de código de sessão

Esse cache é separado do cache de bytecode. Quando `VeroScriptRuntime.Capabilities` inclui
`SessionJitCache`, use `SetJitCacheLimits`, `GetJitCacheLimits` e `GetJitCacheStats` para
governar o código compilado retido por execuções elegíveis da sessão.
`VeroScriptJitPolicy.ReuseSessionCode` tem como padrão `true`. Valor zero em
`MaxCompileAttempts` ou `MaxCachedEntries` significa contagens ilimitadas, inclusive no
contexto retido; os tetos em bytes de código nativo e de carga útil completa continuam
valendo. A reutilização exige um backend efetivo diferente de VM e uma revisão estável para
vinculações de funções nativas. Alterações em vinculações ou callbacks invalidam o contexto.
A execução governada pode reutilizar um contexto com requisitos de governança correspondentes.
Os padrões são 8 MiB de código nativo e 32 MiB de carga útil retida total; zero não permite
retenção do recurso correspondente. As estatísticas de cache são valores cumulativos
consolidados para o contexto de cache atual, não contadores de memória ao vivo nem em escopo
de processo. Alterar política, limites de cache, backend, configuração, geração do módulo,
vinculações ou estado de recarregamento a quente/observabilidade invalida esse contexto;
atingir um limite de recurso recorre ao fallback com segurança em vez de alterar a semântica
do script.

## Threading e callbacks

Sessões têm afinidade com a thread criadora. Callbacks de script podem chegar concorrentemente
de threads de trabalho da VM, portanto sincronize o estado gerenciado compartilhado. Callbacks
de saída, diagnóstico e mutação não podem relatar falhas através da ABI; suas exceções são
contidas. Exceções de funções do host, interceptadores, fábricas genéricas e serialização são
convertidas em falhas de callback.

## Seleção independente de VM

<a id="vm-execution-domain"></a>

O produto Interop padrão monta a VM de bytecode explicitamente. A seleção de VM independe de
`ExecutionBackend` e da seleção de JIT. Na thread criadora ociosa, use `SetVmBackend(path)`
para selecionar um arquivo ou diretório de biblioteca de interpretador compatível; `null` ou
string vazia limpa a seleção. Uma substituição que falha preserva a escolha anterior.
`GetVmBackendInfo()` copia sua identidade, versão, alvo, caminho da biblioteca, capacidades
brutas da VM e estado selecionado/congelado. Seleções estáticas possuem um caminho de
biblioteca vazio. Os bits de capacidade da VM descrevem bytecode (1), governança (2),
depuração (4), recarregamento a quente (8) e limpeza (16), independentemente dos sinalizadores
de capacidade do processo.

Verifique `VeroScriptCapabilities.VmBackendSelection`; runtimes mais antigos da mesma ABI sem
esse recurso lançam `NotSupportedException` antes de chamar as exportações opcionais. A
execução confirmada congela o domínio, incluindo extensões JIT e de compilação. `Clear` e o
recarregamento não o descongelam: crie uma nova sessão para alterar uma escolha congelada.
Limpar a seleção não restaura a VM do produto e pode deixar a execução sem interpretador.
Instantâneos de metadados gerenciados permanecem legíveis após substituição ou descarte.

## Seleção explícita de JIT

A política de execução e a seleção de backend são separadas. Sem um ambiente de módulo instalado, o Runtime não fornece nenhum módulo padrão: o modo `mixed` usa a VM sem um backend selecionado; `jit` forçado falha antes da execução. Selecione um arquivo ou diretório de biblioteca compatível instalado de forma independente com `VeroScriptSession.SetJitBackend(path)` enquanto a Sessão estiver ociosa em sua thread proprietária. `SetJitBackend(null)` / `SetJitBackend("")` desabilita a seleção. Uma substituição que falha preserva o backend anterior. Use `GetJitBackend()` / `GetJitBackendInfo()` para a identidade selecionada real e as capacidades nativas; `backend-services` por si só é o contrato de serviço do Core. A execução governada segue a política JIT controlada descrita acima. As regras de descoberta de arquivos/diretórios e de ABI estão descritas no guia do JIT.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/pt-BR/index.md)

```CSharp
using var session = new VeroScriptSession();
session.SetJitBackend("/absolute/path/to/Jit");
session.LoadSource("int main(){ return 0; }");
var result = session.Run();
```

<a id="jit-backend-capabilities"></a>

Consulte `session.GetJitBackendInfo().CapabilityFlags` com `VeroScriptJitBackendCapabilities` para o backend selecionado. `Capabilities` preserva a máscara nativa bruta, incluindo bits desconhecidos. O instantâneo é proprietário de suas strings e sobrevive à substituição de backend ou ao descarte da sessão. Sem nenhum backend selecionado, seus sinalizadores são `None`. `VeroScriptRuntime.Capabilities`, em escopo de runtime, relata serviços do Core em vez dos recursos nativos do backend selecionado.

<a id="diagnostic-translation"></a>

`VeroScriptRuntime.Translate(englishMessage)` traduz um diagnóstico usando o idioma e os catálogos atuais em escopo de processo. Mensagens desconhecidas, incluindo caracteres NUL embutidos, são retornadas inalteradas; entrada vazia retorna uma string vazia. Entrada nula e UTF-16 inválido são rejeitados. A vinculação copia o buffer UTF-8 pertencente ao módulo de `vs_interop_locale_translate` para uma string gerenciada e o libera com `vs_interop_buffer_destroy` em caso de sucesso ou falha.

<a id="session-disposal"></a>

## Descarte de sessão

Após `VeroScriptSession.Dispose()` ter sucesso, o wrapper gerenciado rejeita usos posteriores. Uma chamada nativa ou encerramento já em andamento pode continuar entregando callbacks até retornar. Mantenha disponível o estado da aplicação usado por esses callbacks até lá. As regras de thread criadora e de valores emprestados continuam valendo.

## Descarte de callables retidos

<a id="callable-disposal"></a>

`VeroScriptCallable.Dispose()` invalida imediatamente o wrapper gerenciado. Se uma invocação estiver ativa, a destruição nativa é adiada até que sua última invocação ativa retorne. O descarte não aguarda atrás da execução nativa, portanto um callback pode aguardar que outra thread descarte esse wrapper. Invocações no mesmo wrapper permanecem serializadas. Essa regra de ciclo de vida não relaxa as verificações de thread proprietária nem o requisito de serializar externamente o acesso à sessão.

## Serviços de anotação e severidade de diagnósticos

`VeroScriptRuntime.CompileCapabilities` relata serviços em tempo de compilação independentemente das capacidades de execução e JIT. `AnnotationProcessing` habilita `SetAnnotationProcessingService(nint)` com um identificador de serviço opaco e válido fornecido por uma extensão nativa. Anexe ou limpe o serviço na thread criadora enquanto a sessão estiver ociosa; `0` o limpa. A sessão copia a configuração, de modo que o chamador pode liberar seu identificador após anexá-lo. `ApplyConfiguration` preserva o serviço. Mantenha o código do processador e os dados de callback válidos até seu último uso. Runtimes mais antigos da mesma ABI relatam `None` e rejeitam essa operação com `NotSupportedException`.

`GetDiagnostics()` preserva `Severity`: `Error`, `Warning`, `Information` ou `Hint`. Uma contagem de diagnósticos diferente de zero não implica falha de compilação: avisos, informações e dicas de processadores podem acompanhar `Success == true`. Runtimes mais antigos sem a consulta de severidade continuam legíveis e relatam `Error`.

## Callbacks de console do host

`VeroScriptSessionOptions.ConsoleQuery` relata `VeroScriptConsoleInfo`: terminal de saída, suporte a cor/cursor/limpeza e contagens visíveis de colunas/linhas. Dimensões não positivas significam desconhecidas. Controles exigem tanto uma consulta quanto `ConsoleControl`; omitir qualquer um dos dois deixa os controles não suportados. `ConsoleControl` recebe `VeroScriptConsoleOperation` e dois inteiros: cores ANSI de primeiro plano/fundo `0..15` ou padrão `-1`; modo de limpeza de linha após/antes/tudo `0/1/2`; coluna/linha baseadas em zero; visibilidade do cursor `0/1` no primeiro argumento. Argumentos não utilizados são zero.

`ConsoleWrite` recebe o texto exato de `std::console::write`, incluindo NUL embutido, sem quebra de linha adicionada. Omiti-lo mantém a saída `Print` em buffer. Retorne `true` apenas após conclusão síncrona bem-sucedida. Exceções de consulta relatam ausência de capacidades; exceções de controle retornam falha; `false` ou uma exceção do callback de escrita falha a execução do script.

Callbacks permanecem enraizados durante toda a destruição da sessão, podem ser executados concorrentemente em workers da VM e devem sincronizar o estado compartilhado. O runtime pode redefinir o estilo e exibir o cursor na fronteira de execução, inclusive após falha ou cancelamento. Não descarte a sessão nem reentre em operações comuns de sessão a partir desses callbacks. A entrada de terminal independe das capacidades de saída. Novos callbacks exigem um runtime nativo correspondente; runtimes mais antigos da mesma ABI preservam a saída por linha, mas ignoram os callbacks finais de console.

Scripts carregados pelo SDK C# podem usar aliases primitivos em reflexão executável e assinaturas de callables, incluindo contêineres de valor aninhados e armazenamento por referência. Por exemplo, `array<long>` pode ser solicitado como `array<int64>`. Isso não relaxa sinal, largura de inteiros, identidade de objeto nem constância de referência. A execução a partir de código-fonte e de pacotes serializados usa as mesmas verificações do Core.

Callbacks de protocolo do host (`Clone`, `Equals`, `Hash`, fábricas de subclasse) permanecem enraizados até que seu último valor nativo carimbado seja liberado, inclusive após o descarte da sessão e em outra thread. Callbacks não devem acessar a sessão descartada. Fornecer callbacks gerenciados de protocolo exige a exportação nativa opcional de retenção de callbacks; runtimes mais antigos da mesma ABI lançam `NotSupportedException` antes do registro. Se a retenção falhar após o registro do protocolo, a sessão é fechada para evitar dados de callback inválidos. A reversão de fábrica genérica libera raízes transferidas ou gerenciadas uma única vez.

## Serviços gerais de compilação e ambientes de módulo

`SetCompileProcessingService(nint)` anexa um pipeline de compilação nativo do SDK e exige `CompileCapabilities.GeneralProcessing`; `0` o limpa. Chame na thread criadora de uma sessão ociosa com um identificador opaco válido. A sessão copia a configuração, de modo que o chamador pode então liberar seu identificador. Um `ApplyConfiguration` comum preserva o serviço. O código do processador e os dados de callback devem sobreviver até seu uso final.

`ApplyConfiguration(configuration, moduleEnvironment)` seleciona explicitamente um instantâneo imutável do SDK nativo e exige `Capabilities.ModuleEnvironment`. `0` o remove; a sobrecarga de um argumento preserva a seleção. Chame na thread criadora de uma sessão ociosa. Após o sucesso, a sessão retém o instantâneo e o chamador pode liberar seu identificador. Chame `Clear()` antes de trocar instantâneos. Catálogos pertencentes ao ambiente proíbem registro local e importações de catálogo; prepare em vez disso um instantâneo nativo combinado. Vinculações locais conflitantes são rejeitadas antes de alterar o estado de configuração ou cancelamento. Mantenha carregados os módulos nativos de provedor, vinculação e processador até seu uso final. Runtimes mais antigos sem suporte lançam `NotSupportedException`.

## Argumentos de seleção de backend da sessão

`VeroScriptSession.SetVmBackend` / `SetJitBackend`

Esses setters da Sessão aceitam um arquivo/diretório compatível ou um ID de backend instalado quando o ambiente de módulo fornecido disponibiliza seu resolvedor. `auto` solicita candidatos do ambiente; para a VM, pode usar o fallback retido do produto. `none` ou uma string nativa vazia desabilita a seleção; `null` / `""` mapeiam para essa solicitação vazia. Em uma nova sessão, omitir uma configuração de backend permite a seleção pelo ambiente; isso difere de limpar explicitamente essa configuração. Ao reconfigurar uma sessão existente, omitir a seleção de VM preserva seu domínio de execução. Uma seleção explícita que falha preserva o backend anterior. Defina na thread criadora ociosa; alterações de VM devem preceder a execução porque o domínio permanece congelado após `Clear`/recarregamento. A seleção de JIT permanece independente da política de execução VM/Mixed/JIT.

Regras unificadas de seleção automática, explícita e desabilitada estão documentadas em [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

`VeroScriptRuntime.CompileCapabilities` usa `VeroScriptCompileCapabilities`, separadamente das capacidades de execução. Runtimes mais antigos da mesma ABI sem a consulta relatam `VeroScriptCompileCapabilities.None`. `GetJitBackendInfo().CapabilityFlags` usa `VeroScriptJitBackendCapabilities`, incluindo `DirectScalarCalls`; esses sinalizadores descrevem o suporte do backend em vez de provar que uma entrada nativa foi executada. `VeroScriptDiagnostic.Severity` classifica cada diagnóstico estruturado.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
