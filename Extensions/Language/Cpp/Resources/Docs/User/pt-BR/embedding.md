# Incorporação em C++

O VeroScript pode ser incorporado em um host C++. Hosts normalmente usam `VeroScriptEngine` para verificação ou execução única e `VeroScriptSession` para módulos, bindings, estado de runtime e hot reload de longa duração.

## Selecione uma VM explicitamente

O Core não fornece um interpretador implícito. Os exemplos abaixo usam a VM estática de bytecode distribuída separadamente: localize ambos os pacotes SDK, vincule ambos os alvos e configure explicitamente cada configuração de engine ou Session. Vincular por si só não seleciona um backend.

```cmake
find_package(VeroScriptCpp 0.8.1 EXACT CONFIG REQUIRED COMPONENTS Runtime)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScriptCpp VeroScript::VeroScriptBytecodeVm)
```

Para carregamento dinâmico, defina `FEngineConfig::VmBackendPath` ou chame `Session::SetVmBackendPath`, usando o arquivo ou diretório da VM implantada. Uma fábrica e um caminho são exclusivos. A seleção de backend fica fixa depois que a execução começa; `Clear()` não a desbloqueia. Scripts de compilador herdam a VM selecionada, a menos que `ScriptCompileExtensions` especifique sua própria fábrica ou caminho. A compilação comum sem scripts de compilador não precisa de VM.

Para uma Session existente, um `FEngineConfig` sem fábrica nem caminho de VM preserva a seleção atual. Defina `bClearVmBackend=true` para solicitar uma limpeza explícita antes que o domínio congele; fábrica, caminho e limpeza são mutuamente exclusivos. `Clear()` redefine o programa carregado, enquanto o domínio da VM permanece congelado após a execução. Use uma nova Session para alterar seu interpretador após esse ponto.

## Pontos de entrada de alto nível da engine

Inclua o cabeçalho público `VeroScriptEngine.h` fornecido pelo SDK. `VeroScriptEngine` fornece pontos de entrada para buffer de código-fonte e arquivo:

- `CheckSource` / `CheckFile` executam verificação léxica, sintática e semântica;
- `RunSource` / `RunFile` carregam e executam um script.

Esses pontos de entrada podem receber caminhos de importação, argumentos de script, definições, caminhos de busca da biblioteca padrão, diretórios de cache de bytecode, backends de execução e catálogos de bindings.

`FEngineConfig` também expõe macros predefinidas estruturadas, caminhos de importação implícita,
sobreposições de código-fonte em memória, uma profundidade máxima de chamada, opções de importação circular e
acesso em todo o projeto e um fluxo de entrada. O `RunFile` incorporado tem por padrão
o cache de bytecode desabilitado; habilite-o explicitamente com `bUseBytecodeCache` e
`BytecodeCacheDirectory` quando apropriado. O backend de execução é `Vm`,
`Mixed` ou `Jit`, e o padrão é `Mixed`.

Caches de bytecode incluem as identidades da implementação e da API pública do Core.
Alterar o código do Core invalida caches existentes mesmo quando as versões do produto e
do bytecode permanecem inalteradas; execuções repetidas da mesma compilação os reutilizam.

`ExecutionLimits.MaxInstructions` e `ExecutionLimits.TimeoutMilliseconds` são limites cooperativos por execução; zero significa ilimitado. `ExecutionControl` aceita um `FExecutionControl` compartilhado; chame `RequestCancel()` de outra thread para solicitar cancelamento. O Core impõe as mesmas verificações de instrução, cancelamento e permissão para execução interpretada e nativa suportada. A execução `Mixed` governada usa a VM por padrão; uma Session pode optar pela execução nativa dinâmica com `SetJitPolicy` e `FJitPolicy::bEnableControlledMixed=true`. `Jit` explícito e um programa Core AOT estático selecionado são independentes dessa opção. Código sem as capacidades de governança necessárias faz fallback para a VM antes da entrada. Um callback nativo já em execução não é encerrado à força. O token de controle não é redefinido automaticamente; chame `Reset()` antes de reutilizá-lo.

`Capabilities` controla efeitos colaterais da biblioteca padrão. Suas flags cobrem leitura/gravação/exclusão
de arquivos, leitura/gravação de ambiente, entrada/saída de console e criação de
tarefas. O padrão permite tudo isso; restrições aplicam-se apenas a built-ins,
portanto o host continua responsável pela autorização dentro de callbacks registrados.
`bAllowProcessDirectoryChange` nega separadamente que `chdir` altere o diretório de trabalho
do processo host; `chdir` também exige permissão de gravação de ambiente.

Os pontos de entrada retornam `FRunResult`. `bSuccess` relata compilação/execução
normal; um `int main` bem-sucedido ou `exit(n)` ainda pode produzir um
`ExitCode` diferente de zero. `bExitRequested` é definido apenas por um `exit(n)` explícito,
incluindo `exit(0)`; um retorno comum de `int main` não o define. Leia `Error`
e `Diagnostics` para detalhes de falha.

Quando um callback nativo invoca script por meio de `FNativeCallContext::ScriptInvoker`, verifique `TryGetRequestedExitCode` antes de usar o resultado ou continuar o callback. Uma invocação bem-sucedida pode solicitar `exit(0)` ou outro código de saída sem produzir um valor de retorno. Retorne do callback e deixe a execução envolvente relatar a saída em `FRunResult`.

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptEngine.h"

#include <iostream>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	config.ScriptArgs = {"alpha", "beta"};

	const VeroScript::FRunResult result = VeroScript::VeroScriptEngine::RunFile(
		"main.vs",
		host,
		config);

	if (!result.bSuccess)
	{
		return result.ExitCode;
	}
	return result.ExitCode;
}
```

`ERunMode` é independente do backend: `Eval` usa o caminho de inicialização
incremental/REPL, `EvalOnce` avalia o código-fonte uma vez e `Script` invoca
`main` após o carregamento. Execuções de depurador, intervalos de inicialização retidos e limpeza limitada usam o caminho da VM; funções persistentes comuns podem usar o JIT selecionado.

## Depurador de VM incorporado

`VeroScriptDebugger` é o depurador síncrono em processo para hosts que possuem
diretamente uma `VeroScriptVm`. Ele é separado do DAP: não abre uma conexão de rede
nem codifica JSON. Inclua `VeroScriptCompile.h`,
`VeroScriptDebugger.h` e `VeroScriptVm.h`, compile um buffer de código-fonte ou arquivo
para um `FBytecodeModule`, anexe um depurador não proprietário com `SetDebugger` e
execute o módulo.

Para usar o interpretador de bytecode, inclua `VeroScriptBytecodeVmAssembly.h`
e chame `VeroScript::BytecodeVm::Configure(vm)` antes da execução.

```cpp
#include "VeroScriptCompile.h"
#include "VeroScriptDebugger.h"
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"

#include <iostream>
#include <sstream>

int main()
{
	VeroScript::FCompileResult compiled =
		VeroScript::VeroScriptCompile::CompileFile("main.vs");
	if (!compiled.bSuccess || !compiled.Module)
	{
		return 1;
	}

	std::ostringstream output;
	std::ostringstream errors;
	VeroScript::VeroScriptVm vm(output, std::cin, errors);
	VeroScript::BytecodeVm::Configure(vm);
	VeroScript::VeroScriptDebugger debugger;
	debugger.SetBreakpoint("main.vs", 4);
	debugger.SetStopCallback(
		[](VeroScript::VeroScriptDebugger& active,
			VeroScript::EDebugStopReason reason)
		{
			if (reason == VeroScript::EDebugStopReason::Breakpoint)
			{
				const auto frames = active.GetStackTrace();
				const auto locals = active.GetLocals();
				(void)frames;
				(void)locals;
			}
			active.SetRunMode(VeroScript::EDebugRunMode::Continue);
		});

	vm.SetDebugger(&debugger);
	const bool ok = vm.Execute(
		*compiled.Module,
		VeroScript::ERunMode::Script);
	vm.SetDebugger(nullptr);
	return ok ? vm.GetProcessExitCode() : 1;
}
```

`SetBreakpoint` usa linhas de código-fonte baseadas em um. Um rótulo de arquivo vazio corresponde a qualquer
arquivo; um rótulo não vazio corresponde ao rótulo completo ou ao seu nome base. Um ponto de interrupção
condicional avalia sua expressão no quadro do topo. Erros de avaliação e
condições falsas pulam a parada; valores booleanos, números diferentes de zero e outros
resultados não vazios são tratados como verdadeiros.

O callback de parada é executado sincronamente enquanto a VM está pausada. Use
`GetStackTrace`, `GetLocals` e `GetChildren` para inspecionar o estado. `Evaluate` é
somente leitura e avalia no quadro selecionado; use `SetLocal` ou `SetChild` para
gravar um valor por meio de uma variável do depurador. Continue a execução ou escolha
`StepIn`, `StepOver` ou `StepOut` chamando `SetRunMode` a partir do callback.
Se o callback não escolher um modo, o modo atual permanece em vigor.

`RequestPause()` é uma solicitação cooperativa segura para threads que é observada em pontos
seguros da VM e relatada como `EDebugStopReason::Pause`. Ela não interrompe à força
um callback nativo. Chame `ResetPauseRequest()` antes de reutilizar um
depurador quando uma solicitação de pausa anterior ainda puder estar pendente. `SetDebugger`
não transfere propriedade: o depurador deve sobreviver à execução da VM e
a VM deve sobreviver a qualquer callback que a utilize. Anexar um depurador força o
backend de execução efetivo para `Vm` e invalida o cache JIT.

Para integração assíncrona com editores, use `VeroScriptDebugSession` ou os adaptadores DAP
descritos em [Ferramentas](../../../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/index.md) e [Depuração](../../../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md).

## Depurando uma Session existente

[Depurando uma Session existente](session-debugging.md). `SetDebugBridge`, `ISessionDebugBridge`, `SetDebugBridge(nullptr)`.

## Localização de diagnósticos

Os pontos de entrada da engine inicializam a localização do núcleo automaticamente. Eles preferem
`VERO_LOCALIZATION_DIR`, depois usam a ordem de busca de implantação descrita em
[Localização de diagnósticos](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md), e selecionam uma cultura a partir de
`VERO_LANG` ou do idioma da interface do sistema. Um host não precisa de uma chamada
extra de inicialização apenas para receber diagnósticos em inglês.

Para controle explícito de catálogo e idioma, use `VeroScript::Locale` diretamente:

```cpp
#include "VeroScriptLocale.h"

#include <iostream>
#include <string>

int main()
{
	std::string error;
	if (!VeroScript::Locale::LoadCatalogDirectory("localization", &error))
	{
		std::cerr << error << '\n';
		return 1;
	}

	if (!VeroScript::Locale::TrySetLanguageFromTag("zh-CN"))
	{
		return 2;
	}

	const std::string language = VeroScript::Locale::GetLanguageTag();
	std::cout << language << '\n';
	return 0;
}
```

`LoadCatalogDirectory` substitui a árvore de catálogo de todo o processo. Uma biblioteca ou
raiz da biblioteca padrão pode usar `MergeCatalogDirectory` para adicionar uma árvore irmã
`localization/`; IDs de mensagem existentes são preservados, a menos que a substituição seja
solicitada. Operações de idioma e catálogo do núcleo são seguras para threads, mas
`VeroScriptSession` em si não é internamente segura para threads. Hosts devem definir
quando alterações de idioma são permitidas para que processos compartilhados não reescrevam o
idioma de exibição no meio de uma solicitação. Consulte [Localização de diagnósticos](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md)
para IDs de mensagem, marcadores de posição e regras de fallback para inglês.

## Sessões de longa duração

`VeroScriptSession` destina-se a um editor, jogo ou ferramenta host que possui scripts em múltiplas execuções. Uma sessão pode:

- carregar, executar, recarregar e limpar módulos;
- registrar funções nativas, tipos de host, campos, propriedades, métodos, operadores e templates genéricos de tipos de host;
- instalar callbacks de saída, diagnóstico, interceptação de chamadas e mutação;
- selecionar execução VM, mixed ou JIT e configurar cache de bytecode;
- definir limites cooperativos de instruções/tempo, cancelamento e capacidades da biblioteca
  padrão;
- optar explicitamente por hot reload com preservação de estado.

Chamadas de sessão não são internamente sincronizadas. O host deve usar uma thread controladora para `Load`, `Run`, `Reload` e `Clear`, e solicitar recargas enquanto a execução estiver inativa.

Uma sessão típica de longa duração é:

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptSession.h"

#include <iostream>
#include <string>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::VeroScriptSession session(host);

	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	std::string configError;
	if (!session.ApplyConfig(config, &configError))
	{
		std::cerr << configError << '\n';
		return 1;
	}

	const VeroScript::FRunResult load = session.LoadFile("main.vs");
	if (!load.bSuccess)
	{
		return load.ExitCode;
	}

	const VeroScript::FRunResult run = session.Run();
	return run.ExitCode;
}
```

<a id="apply-config-result"></a>

`ApplyConfig` retorna `false` em uma configuração rejeitada e pode relatar o motivo por meio de `OutError`. Verifique-o antes de carregar ou executar. Rejeições de validação ocorrem antes que a configuração seja efetivada; exceções de alocação ou cópia de callback podem se propagar após alterações parciais, portanto não prometem reversão.

`IEngineHost` deve sobreviver à sessão e recebe callbacks de `print` e linhas de
diagnóstico. Conclua o registro de `RegisterNative`, `RegisterHostType` e
`RegisterHostMember` antes de `Load` para que o compilador possa resolver
declarações de host. O registro sobrevive a `Reload` e `Clear`; leia-o por meio de
`GetBindingCatalog`, ou exporte-o com `ExportBindingsToFile` para consumidores de IDE, LSP e
DAP.

A sessão também expõe `CompileFile`/`CommitCompiledFile`,
`ReloadCompiledModule`, `LoadPackage` e `ReloadPackage`. Eles permitem que editores,
carregadores de pacotes e sistemas de atualização a quente separem compilação de efetivação.
Verifique o campo `CanonicalSignedBytes` de um pacote antes de cruzar uma fronteira de confiança.

`BuildPackage`/`ReadPackage` e `LoadPackage`/`ReloadPackage` da Session operam em imagens do Core (`.vslib` ou uma imagem compilada bruta de aplicação). Um `.vsapp` ZIP padrão é um contêiner externo de aplicação; use o serviço Application e `LoadApplication`/`ReloadApplication` para esse formato. Não salve uma imagem bruta de aplicação do Core com sufixo `.vsapp` nem a trate como um contêiner padrão.

## Fronteira de bindings

Scripts só podem chamar funções ou membros de host que o host tenha registrado e o compilador possa resolver. Descrições de binding devem fornecer informações de parâmetros e retorno, junto com informações de tipo de host, elemento de contêiner ou chave/valor. Nomes duplicados, callbacks nulos e conflitos com built-ins são rejeitados.

Cópias por valor de structs de host exigem um callback de clonagem apropriado. Identificadores de objetos de host seguem as regras de tempo de vida e propriedade estabelecidas pelo registro do host. A API completa de bindings é definida pelos cabeçalhos públicos de `VeroScriptCpp`.

A superfície pública de chamadas e extensões também inclui:

- `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `ConstructObject`, `GetField`/`SetField` e acesso global;
- gravação de retorno (write-back) de argumentos `ref` mutáveis, sem write-back em caso de falha ou saída;
- `RetainCallable`/`InvokeCallable` para manter um valor de função de script além de um callback nativo;
- `SetInstanceCallInterceptor`, `SetMutationCallback` e `ApplyClassDefaults`;
- `RegisterGenericHostTypeTemplate`/`InstantiateGenericHostType`, aliases de tipo, serialização externa e enumeração de referências de objeto;
- `SetJitPolicy`, `SetJitCacheLimits`, `GetJitCacheStats`, `GetLastJitStats`: a reutilização requer uma fábrica selecionada, uma política efetiva não-VM e `FJitPolicy::bReuseSessionCode`. Invocações elegíveis de `Run`, `CallFunction`, `CallMethod` e chamáveis retidos compartilham um cache de geração e uma cota de compilação. Zero em `MaxCompileAttempts` ou `MaxCachedEntries` significa ilimitado, não desabilitado. Sessões persistentes e callbacks estáveis podem reutilizar código; catálogos nativos devem publicar uma revisão de runtime por meio de `IHostBindingCatalog::GetRevision()`. A execução nativa governada pode reutilizar código quando o backend fornecer todas as capacidades de governança necessárias; a Session preserva esse contexto de capacidade entre VMs. Alterações de configuração, política, backend, módulo ou binding invalidam o código retido; uma recarga com falha preserva o programa anterior. Os padrões são 8 MiB executáveis e 32 MiB de carga útil retida. `GetJitCacheStats` relata a contabilização consolidada da geração; `GetLastJitStats` descreve a invocação mais recente, não a memória de todo o processo.

`VeroScriptSession` não é internamente segura para threads. Use a thread criadora para chamadas comuns de sessão e destruição final. Callbacks de host podem ser executados em threads worker da VM, portanto sincronize o estado externo. Por padrão, `RetainCallable` define `bOwnerThreadOnly = true`: invocar o chamável retido em outra thread falha, mesmo que o host serialize o acesso. Para permitir invocação entre threads, passe explicitamente `false` como segundo argumento para `RetainCallable` e serialize externamente todo acesso à sessão, incluindo execução, configuração, recarga e destruição.

A limpeza de script também é uma operação ativa da Session: limpar ou substituir um programa, desabilitar hot reload, liberar um chamável retido e destruir a Session podem invocar destrutores de script e callbacks de host. Esses callbacks não devem reentrar em APIs que executam ou mutam a mesma Session. `RetainCallable` também rejeita novas raízes durante a limpeza. Agende trabalho adicional da Session após o retorno da limpeza; callbacks comuns de execução ainda podem reter valores chamáveis.

## Observabilidade do JIT nativo

`FJitStats::CostModelVmFallbacks` é o subconjunto de `Fallbacks` deliberadamente
deixado na VM porque um caminho compilado válido é previsto como mais lento. Isso não é
uma falha de compilação nem uma mudança semântica. `FJitStats::NativeTypedLoopExecutions`
conta invocações de kernels nativos de laço tipado, incluindo invocações que relatam uma
falha de runtime visível no código-fonte. Não é um contador de sucesso.
Ambos são observações referentes à execução mais recente; zero não prova que um destino
ou recurso esteja indisponível.

<a id="threads-and-hot-reload"></a>

## Threads e hot reload

O host é responsável por coordenar fronteiras de threads entre execução da VM, controle de sessão e callbacks nativos. Hot reload é opcional. Closures compatíveis, incluindo seu `this` capturado, podem migrar quando a identidade da função e os nomes e tipos de captura permanecerem compatíveis. Capturas adicionadas ou removidas, tipos de captura alterados, funções que não podem ser remapeadas, canais ativos e alterações incompatíveis de tipo são rejeitados. Identificadores de chamáveis retidos pelo host expiram quando sua geração de registro é substituída com sucesso; a limpeza preserva grafos compartilhados com globais vivas ou raízes de valor. Efeitos colaterais nativos permanecem fora da transação de estado do script.

Com hot reload com preservação de estado habilitado, globais, objetos e
identidades de contêiner compatíveis podem migrar; campos adicionados recebem padrões da linguagem. Uma
recarga compila, valida e migra antes de efetivar, e uma falha de inicialização
deixa o último módulo funcional disponível. Desabilitar hot reload ou chamar
`Clear` libera valores retidos normalmente, incluindo ciclos de referência. Hot
reload ignora o cache de bytecode para que `Reload` recompile o código-fonte atual.

Para a ABI C estável entre linguagens, consulte [SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md).
Para pontos de entrada em memória para navegador e WebAssembly, consulte [SDK WebAssembly/WASM](../../../../../../Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md).

## Cotas de bytes retidos

Zero em `MaxNativeBytes` ou `MaxRetainedPayloadBytes` não permite nenhum byte retido dessa categoria; esses limites de bytes diferem dos orçamentos de política em que zero significa ilimitado.

## Seleção explícita de backend JIT

Sem um ambiente de módulo instalado, o Core e o SDK C++ não selecionam automaticamente uma implementação concreta de JIT.
Use `LoadJitBackend` de `VeroScriptJitBackendLoader.h` para carregar um arquivo ou
diretório de backend e, em seguida, atribua a fábrica compartilhada a `FEngineConfig::JitBackendFactory`.
Sessões aceitam `SetJitBackendFactory` ou `SetJitBackendPath`. Um caminho vazio remove
o backend; um carregamento com falha preserva o backend e o cache atuais.

Sobrecargas de fluxo de `RunSource` / `RunFile` podem aceitar uma fábrica JIT seguida de uma fábrica VM; sobrecargas mais curtas não fornecem um interpretador. Use `FStreamEngineHost` com `FEngineConfig` para seleção baseada em caminho ou padrões do ambiente de módulo, seguindo [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection). `Vm` e as partes interpretadas de `Mixed` precisam de uma fábrica VM disponível; `Jit` explícito também precisa de uma fábrica JIT. Um host configurado pode resolvê-los a partir de seu ambiente de módulo ou receber fábricas explícitas. Depuração e hot reload com preservação de estado exigem uma VM adequada. Core AOT estático pode usar `Mixed` sem uma fábrica JIT dinâmica, mas a inicialização interpretada e o fallback ainda exigem uma VM.

Instalar uma ponte de depuração libera o código JIT retido da Session. Se a ponte posteriormente
não retornar nenhum depurador, chamadas subsequentes poderão compilar novamente com a fábrica selecionada.
Desconectar não cancela o script nem destrói a Session. Os layouts públicos do Core e do C++
mudaram; recompile consumidores nativos com SDKs correspondentes.

## Cancelamento cooperativo

Configure um `FExecutionControl` compartilhado por meio de `ApplyConfig` ou
`SetExecutionControl`. `Session::RequestCancel()` pode ser executado em uma thread de protocolo,
inclusive enquanto o proprietário substitui esse controle em um ponto ocioso. Ele cancela um
instantâneo compartilhado do controle atual; nulo é uma operação nula e o cancelamento não é transferido para um controle diferente. `GetExecutionControl()` é uma referência emprestada na thread proprietária.
O cancelamento é cooperativo e não pode interromper um callback nativo. Redefina o
token antes de reutilizá-lo. Aguarde chamadores de cancelamento e execução antes de
destruir a Session; desconectar um depurador continua sendo uma operação separada.

Sessões que compartilham o mesmo token `FExecutionControl` compartilham seu estado de
cancelamento. Conclua os chamadores de cancelamento anteriores antes de `Reset()` e reutilização,
para que uma solicitação antiga não possa cancelar a próxima execução que reutiliza o token.

## Memória gerenciada em um host C++

Inclua `VeroScriptMemory.h` para as funções `Memory::*` do Core.
`FEngineConfig::MemoryLimits` aplica-se tanto a `RunSource` quanto a
`RunFile` configurados. `MaxBufferBytes` limita a capacidade de um buffer próprio;
`MaxRetainedBytes` limita o orçamento compartilhado para regiões próprias e emprestadas.
O limite por região também se aplica ao comprimento de uma região externa.
Zero significa ilimitado para esses dois limites.

Uma Session possui um contexto de memória entre VMs de execução. Use
`GetMemoryContext()`, `SetMemoryLimits()` e `GetMemoryStats()` na
thread proprietária. Alterar limites exige execução ociosa; uma redução rejeitada
mantém os limites antigos intactos. Um limite de memória rejeitado em `ApplyConfig` também
mantém as demais configurações de execução intactas. Workers compartilham o orçamento e usam
seus próprios domínios de thread. Dentro de um callback nativo, use o
`FNativeCallContext::MemoryServices` emprestado para o contexto, verificações de trabalho,
catálogo de bindings e endereços de argumentos daquela execução. Não retenha esses serviços após
o callback. `Capabilities.bAllowMemoryAddress` governa o acesso a endereços;
um endereço bruto não mantém bytes vivos. Antes de expor um endereço por meio de um
callback nativo personalizado, verifique `MemoryAddressesAllowed()`; chamadas diretas do host às
funções de memória do Core continuam sendo responsabilidade do host.

`Clear` e recarga preservam o contexto. Hot reload compatível retém a identidade da
região; uma inicialização de substituição com falha restaura o programa antigo.
A destruição da Session executa a limpeza de script antes de fechar o domínio de acesso.
Não feche o contexto emprestado manualmente nem retenha sua referência após a
destruição da Session. Uma concessão adquirida retém bytes até
`Memory::ReleaseLease`, inclusive após a destruição da Session; a liberação é
segura para threads, mas o host deve concluir ou sincronizar o acesso nativo antes de
liberá-la. O proprietário de uma região externa e os dados do callback de liberação devem
sobreviver a todos os aliases de região e concessões, e seu callback não deve lançar exceções.

Consulte o exemplo `CppMinimal/memory.cpp` do SDK e a
[referência de memória](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md) do Core.
Operações de memória em tempo de execução e tipos de região não são suportados na saída AOT C++
independente; o emissor relata um erro. Uma importação não utilizada de `memory.vs` ou `core.vs`
continua suportada.

Passar `false` para `RetainCallable` não transfere o domínio de memória da Session.
Mesmo com acesso serializado externamente, operações de região ainda exigem a
thread proprietária da Session; um chamável que acessa uma região em outra thread falha
com `diag.memory_wrong_thread`. Workers de script usam seus próprios domínios de memória.

## Macros públicas de módulo

`Defines` e `PredefinedMacros` inicializam cada módulo independentemente. Engine e Session usam o carregador de módulos do núcleo: importações explícitas expõem macros `#export define`, e `export import` as encaminha (a grafia legada `#define_export` é rejeitada em tempo de compilação na 0.8.1). `#define` comum permanece privado; `ImplicitImportPaths` expõe apenas declarações. `SourceOverlays` segue as mesmas regras. Consulte a [referência do pré-processador](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/preprocessor.md).

Após editar uma dependência de macro, recarregue uma Session de arquivo com `Reload()` e execute-a novamente para concluir a inicialização, ou carregue o código-fonte atualizado com `LoadSource()`. Com hot reload habilitado, `Reload()` migra estado global compatível; `LoadSource()` substitui o módulo e redefine seu estado. A interface pública de macros altera o layout do bytecode: recompile arquivos `.vslib`/`.vsapp` implantados com este núcleo e recompile consumidores nativos com os SDKs Core e C++ correspondentes.

## Processamento de anotações em tempo de compilação

Configure Engine e Session com `FEngineConfig::AnnotationProcessing`; Session também expõe `SetAnnotationProcessing`/`GetAnnotationProcessing`. Congele o registro de processadores com `Freeze()` e mantenha-o imutável. Fábricas criam processadores independentes para cada preparação de declaração. Mantenha suas bibliotecas nativas e capturas de callback vivas. Configure `FCppCodegenBackend` por meio de `FCodegenOptions::AnnotationProcessing` para AOT C++.

Processadores são executados sincronamente na thread de compilação. Callbacks de preparação não devem executar nem mutar a mesma Session; essas operações reentrantes são rejeitadas. O cancelamento propaga a exceção `FAnalysisCancelled` do núcleo. Cancelamento ou falha de compilação preserva o programa ativo. `FRunResult::Diagnostics` retém Warning/Information/Hint e o fluxo de erro também os relata; diagnósticos não fatais não transformam sucesso em falha. Os resultados de `RunSource`/`RunFile` incluem diagnósticos de compilação e execução.

Use `ReadDependency` para entradas externas que afetam a geração. Acertos de cache ainda preparam declarações primeiro; identidade do processador, configuração, conteúdo gerado e dependências participam da chave de cache. Defina `Cacheable=false` para processadores cujos resultados não podem ser reproduzidos. Orçamentos personalizados também se aplicam a bibliotecas importadas que contêm declarações geradas. Consulte `VeroScriptAnnotationProcessing.h` e `VeroScriptProgramPreparation.h` do Core, e o consumidor compilável do SDK em `CppMinimal/main.cpp`.

## Integração de console do host

`IEngineHost` pode implementar `QueryConsole` e `ExecuteConsole` usando os tipos em `VeroScriptConsole.h`. Os padrões não relatam capacidades de terminal. `HasConsoleTextOutput`/`WriteConsoleText` optam por texto exato sem quebra de linha; `FlushConsoleText` conclui o texto pendente. `FStreamEngineHost` encaminha essas operações para seu fluxo subjacente. Hosts de callback devem sincronizar chamadas de workers e permanecer vivos durante a limpeza. A VM restaura estilo/visibilidade alterados nas fronteiras de execução. O estado do terminal é compartilhado: coordene sequências completas de cor/texto/cursor entre tarefas.

A interface de terminal adiciona métodos virtuais. Ao atualizar, recompile o host e as extensões nativas relacionadas usando bibliotecas dos SDKs Core/C++ da mesma compilação. Se estiver usando JIT, implante também o backend correspondente.

## Processamento geral de compilação

Engine e Session encaminham `FEngineConfig::CompileProcessing`; Session também fornece `SetCompileProcessing`/`GetCompileProcessing`. O AOT C++ usa `FCodegenOptions::CompileProcessing`. Congele o `FCompileProcessorRegistry` antes de compilar. Cada compilação possui suas instâncias de processador em `RawSource`, `ActiveSource`, `Types`, `Members` e `Bodies`; a emissão AOT preparada reutiliza a geração aceita. Callbacks são executados na thread de compilação e não podem reentrar na mesma Session.

Use `ReadDependency` para entradas de geração e `Cacheable=false` para processadores não determinísticos. Geração, dependências, definições de anotação, retenção de comentários e orçamentos entram na identidade do cache de bytecode; o processamento ainda é executado antes de um acerto de cache. Substituição com falha ou cancelada mantém o programa ativo da Session. `CompileProcessing` e o registro legado `AnnotationProcessing` compartilham transações e orçamentos do núcleo. Para hosts somente de anotações, aumentar o orçamento legado de operações/código-fonte também aumenta o padrão geral inalterado; um registro ou orçamento geral configurado explicitamente permanece autoritativo.

Nomes de anotação diferenciam maiúsculas e minúsculas por padrão. Para aceitar variantes de caixa ASCII, passe `false` como argumento final de `RegisterAnnotation` ou defina `FAnnotationDefinition::CaseSensitive=false` em `CompileProcessing.AnnotationDefinitions`. Session usa seu registro de bindings, um ambiente de módulo imutável usa seu catálogo publicado e o AOT C++ aceita o catálogo por meio de `FCodegenOptions::Bindings`. A política governa assinaturas de processadores e reflexão em tempo de execução; `annotation_info.matches_name()` e `annotation_definition_info.case_sensitive()` a expõem. A grafia de origem é preservada. Nomes de argumentos e chaves de metadados permanecem exatos. `@` é significativo para `matches_name()` e `find_annotations()`; `has_annotation()` também aceita nomes sem `@`. Registros sobrepostos sensíveis/insensíveis a maiúsculas e minúsculas são rejeitados, e alterações de política invalidam caches de bytecode. Essas consultas de reflexão exigem o runtime do Core (VM, Mixed ou JIT hospedado); o AOT C++ independente as rejeita.

`CommentRetention` controla comentários de código-fonte retidos; consultas de anotação/comentário em tempo de execução estão disponíveis por meio da VM. Recompile consumidores nativos e pacotes binários de script com bibliotecas Core/C++ correspondentes após essa alteração no formato de metadados de código-fonte. Consulte `VeroScriptCompileProcessing.h`, `VeroScriptSourceMetadata.h` e o exemplo `CppMinimal/main.cpp` do SDK.

Ao atualizar SDKs Core/C++, use um diretório de compilação limpo ou recompile todos os objetos nativos. Com MSVC localizado e Ninja no Windows, execute `chcp 65001` no Developer Command Prompt antes tanto da configuração do CMake quanto das compilações, para que o prefixo de inclusão detectado e a saída do compilador usem a mesma codificação. Caso contrário, alterações em cabeçalhos podem deixar de ser rastreadas pelo Ninja.

### Inspecionar declarações

<a id="declaration-inspection"></a>

Use `VeroScriptCompile::InspectFile(path, options)` para declarações e diagnósticos. Use `InspectSource(source, fileLabel, options, mode)` para código-fonte em memória, ou a sobrecarga de `InspectFile` que recebe um modo. Passe as mesmas opções de compilação e o mesmo ambiente de módulo do host. Importações, pré-processamento e extensões de compilação participam em ambos os modos.

`Declarations` é o padrão. Após verificar `bSuccess`, leia as declarações com `GetDeclarations()`. Selecione `EDeclarationInspectionMode::FullCompile` para verificar corpos de funções comuns e obter `CompiledModule` da mesma preparação.

Para reutilizar resultados de inspeção bem-sucedidos, defina `FCompileOptions::bTrackInputSnapshot`. Mantenha correspondentes as opções de compilação e qualquer plano de compilação aplicável. Verifique se o `InputSnapshot` opcional está presente e se `InputSnapshot->AreInputsCurrent()` retorna verdadeiro antes de reutilizar.

## Extensões de compilação em script

`FEngineConfig::ScriptCompileExtensions` configura scripts de compilador; Session expõe `SetScriptCompileExtensions`/`GetScriptCompileExtensions`. Configure `Roots`, `RegistrationEntry` opcional, `Configuration`, sobreposições de código-fonte e caminhos da biblioteca padrão antes de carregar. `import compiler "builder.vs";` no código-fonte é habilitado por padrão; `bAllowSourceImports=false` desabilita esse caminho de entrada. Implante o `compiler.vs` correspondente com o SDK.

Extensões são executadas em uma VM isolada na thread de compilação, preservando estado entre as fases. O código de negócio gerado é executado no backend selecionado. Bindings de negócio não ficam automaticamente disponíveis para extensões; forneça explicitamente `Bindings` exclusivos de compilador e mantenha-os vivos durante toda a compilação. Callbacks de compilador não devem executar nem mutar a mesma Session. Callbacks nativos vinculados permanecem sob autorização do host.

Um `ExecutionControl` nulo na extensão herda o token de runtime de Engine/Session. Na Session ele segue `SetExecutionControl`; um token fornecido explicitamente permanece independente, mesmo que inicialmente idêntico ao token de runtime. Setters afetam compilações/recargas subsequentes. Os limites de `MaxInstructions`, `TimeoutMilliseconds`, caminho e ponte da extensão são separados dos limites de execução de negócio; o cancelamento é cooperativo e não pode interromper callbacks nativos.

Identidade da extensão, configuração, códigos-fonte, resultados gerados e dependências declaradas participam da validação de cache. Leia entradas de geração por meio de serviços de dependência do compilador; bindings nativos adicionais desabilitam a reutilização, a menos que sejam declarados explicitamente como determinísticos com um `BindingConfiguration` estável. Uma compilação/recarga de extensão com falha preserva o programa ativo da Session. Recompile todos os consumidores nativos e pacotes binários de script com bibliotecas dos SDKs Core/C++ correspondentes após atualizar. O consumidor `CppMinimal` do SDK exercita caminhos de extensão de Session e AOT.

`GetScriptCompileExtensions` retorna as opções configuradas, preservando um controle herdado nulo. Ler opções, alterar campos não relacionados e defini-las novamente preserva a herança.

## Ambientes de módulo e extensões nativas

Defina `FEngineConfig::ModuleEnvironment` como um instantâneo imutável de `FModuleEnvironment::Create` antes de verificar, carregar ou executar. Engine e Session usam seu mapeamento de módulos, escopos de dependência, recursos, política de compilador e contratos nativos. Um módulo em memória mapeado pode ser passado para `CheckFile`/`RunFile`/`LoadFile` usando seu caminho canônico `veroscript-module:/...`. Importações são autorizadas pelo instantâneo; a instalação não importa declarações automaticamente.

Quando o ambiente fornece `Bindings`, `GetBindingCatalog`, a exportação de bindings e a visualização de depuração da Session expõem esse catálogo. Monte bindings combinados antes de publicar o ambiente, usando um registro de preparação (ou o registro base de `FNativeExtensionRegistry`) para preservar IDs de tipo. Session rejeita bindings locais conflitantes e registros subsequentes; `GetBindingRegistry` lança `std::logic_error` enquanto o ambiente publicado for proprietário do catálogo. Um ambiente sem catálogo ainda pode usar registros locais da Session.

Um ambiente não pode ser substituído enquanto uma Session tiver um programa carregado. Conclua a execução, chame `Clear`, depois aplique a nova configuração e carregue novamente. Uma configuração rejeitada pela validação preserva o programa e as configurações anteriores; uma falha de compilação preserva o programa ativo. Exceções de `ApplyConfig` seguem seu [contrato de resultado de configuração](#apply-config-result). Callbacks e objetos nativos que escaparam retêm o código de sua extensão; libere tarefas, identificadores de chamáveis e objetos antes de descarregar recursos do host. Carregue bibliotecas nativas por meio da API explícita `VeroScriptNativeExtensionLoader.h`; recompile consumidores e módulos nativos com o SDK Core/C++ correspondente e CRT compartilhado. Backends JIT mantêm seu protocolo de carregamento separado.

O caminho atual de compilação de ambiente usa a preparação do Core diretamente e não usa o cache persistente de bytecode de Session/Engine. O AOT de script puro suporta o instantâneo; programas que exigem contratos de pacote nativo em tempo de execução são rejeitados até que um adaptador de runtime de destino seja fornecido.

`GetModuleEnvironment` retém o instantâneo atual; o `ModuleEnvironment` emprestado da visualização de depuração expõe fontes em memória mapeadas e contratos de provedor. Sobreposições explícitas de código-fonte têm precedência. Elas descrevem entradas de compilação, não uma cópia congelada do código-fonte principal carregado; o host ainda publica revisões reais de `LoadSource`.

## Usar a biblioteca de host C++ compartilhado

<a id="shared-cpp-host"></a>

A biblioteca opcional `VeroScriptCppHost` está disponível para compilações Windows, Linux e macOS. Uma distribuição C++ para desktop compilada com `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON` inclui a biblioteca e o contrato de execução correspondente em seu componente `Runtime`. Para verificar seu pacote, procure `lib/cmake/VeroScriptCppHost/VeroScriptCppHostConfig.cmake` dentro desse componente. SDKs C++ para Android e iOS usam o layout estático.

Ao compilar a partir do código-fonte, habilite a mesma opção com o alvo de VM de bytecode disponível e, em seguida, instale os componentes `VeroScriptExecutionContract` e `VeroScriptCppHost` no mesmo prefixo. Defina o `CMAKE_PREFIX_PATH` do seu projeto host para o diretório `Runtime` extraído ou instalado, ou para o prefixo de instalação da sua compilação a partir do código-fonte. Substitua `my_host` pelo seu alvo existente. No Windows, torne o diretório `bin` do prefixo escolhido disponível para o host na inicialização para que ele possa carregar a DLL e suas dependências de runtime.

```cmake
find_package(VeroScriptCppHost CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCppHost)
```

Inclua `VeroScriptCppHost.h` e chame `CreateCppHostSession(host)` com seu `IEngineHost`. Verifique se o resultado é nulo, inclusive quando a identidade de ABI do SDK diferir. Na thread de criação, chame `Configure` antes de carregar código-fonte. A biblioteca fornece sua VM de bytecode vinculada como fallback quando você deixa a seleção de VM em aberto. Use `LoadSource`, `Run` e `CallFunction` por meio de `ICppHostSession`.

Uma extensão nativa independente pode vincular o alvo somente de cabeçalhos `VeroScript::VeroScriptExecutionContract`. Passe seu caminho e opções de registro como um `FCppHostExtension` para `CreateEnvironment` e use o ambiente resultante em sua configuração. Use a mesma compilação de SDK, modo de linguagem C++ e runtime no host, na biblioteca e nas extensões. Mantenha o `IEngineHost` e a biblioteca vivos durante o uso. Chame `Release()` na thread de criação e libere todos os valores, ambientes e serviços retornados antes de descarregar a biblioteca.

## APIs numéricas exatas

`SetNumericLimits`/`GetNumericLimits` na Session configuram `FNumericLimits`. `VeroScriptNumerics.h` fornece `FBigInteger`/`FRational` imutáveis e operações verificadas `Numerics::Try*` com `FNumericOperationContext` (`Limits`/`Work`). Zero escolhe padrões finitos; trabalho/cancelamento, erros e saídas de falha inalteradas permanecem explícitos. O AOT de código-fonte independente atualmente rejeita operações numéricas exatas do Core.

## Limpeza limitada após interrupção

<a id="bounded-interruption-cleanup"></a>

Um limite de instruções, tempo limite ou cancelamento encerra a execução comum. O Core executa blocos `finally` de escopos já entrados e destrutores de script necessários com uma reserva compartilhada separada de **16.384 instruções lógicas e 50 ms**. Chamadas síncronas aninhadas e VMs temporárias de limpeza compartilham essa reserva. O limite original esgotado ou token de cancelamento não rejeita imediatamente a limpeza; permissões existentes permanecem em vigor. A limpeza não pode iniciar tarefas, aguardar entrada de console nem substituir a falha original por `exit`.

O primeiro encerramento permanece o erro principal. Falhas secundárias aparecem em `FRunResult.Diagnostics` e `VeroScriptVm::GetCleanupDiagnostics()`. Após uma limpeza bem-sucedida, o host pode remover limites ou redefinir o token de cancelamento e chamar novamente. Alterações de negócio não são revertidas.

Limpeza incompleta, uma falha de limpeza não capturada ou esgotamento da reserva tornam verdadeiros `VeroScriptVm::RequiresReset()` e `VeroScriptSession::RequiresReset()`. Se a interrupção ocorrer dentro de um `finally` ou destrutor já em execução, a limpeza incompleta não é reproduzida e exige redefinição. Execuções adicionais e operações de estado retido falham com `diag.execution_state_reset_required`. Chame `Session.Clear()` e carregue um novo programa. `Clear` abandona a limpeza de script inacabada nesse estado inutilizável enquanto libera a propriedade nativa; ele não redefine o token de cancelamento do host. Descarte a VM independente e o estado retido do Core antes de reutilizar. O prazo é cooperativo e não pode interromper à força um callback bloqueante do host. VM, Mixed, JIT e caminhos AOT aplicáveis compartilham esse contrato do Core. Se uma recarga com falha deixar a restauração incompleta, ou se raízes externas impedirem `Clear()`, verifique `RequiresReset()` e `IsLoaded()` após `Clear` e recrie a Session quando ela não puder ser redefinida. Não retome a execução na instância inutilizável.

## Argumentos de seleção de backend da Session

`VeroScriptSession::SetVmBackendPath` / `SetJitBackendPath`

Esses setters da Session aceitam um arquivo/diretório compatível ou um ID de backend instalado quando o ambiente de módulo fornecido disponibiliza seu resolvedor. `auto` solicita candidatos do ambiente; para a VM, pode usar o fallback retido do produto. `none` ou uma string nativa vazia desabilita a seleção; `""` mapeia para essa solicitação vazia. Em uma nova sessão, omitir uma configuração de backend permite a seleção pelo ambiente; isso difere de limpar explicitamente essa configuração. Ao reconfigurar uma sessão existente, omitir a seleção de VM preserva seu domínio de execução. Uma seleção explícita com falha preserva o backend anterior. Defina na thread criadora ociosa; alterações de VM devem preceder a execução porque o domínio permanece congelado após `Clear`/recarga. A seleção de JIT permanece independente da política de execução VM/Mixed/JIT.

Regras unificadas de seleção automática, explícita e desabilitada estão documentadas em [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

`BytecodeVm::Configure(FEngineConfig&)` fornece `FallbackVmBackendFactory`; `VmBackendFactory` / `VmBackendPath` explícitos têm prioridade. Uma Session preserva o fallback do produto para que `SetVmBackendPath("auto")` possa restaurá-lo antes da execução.

## Execução persistente e conclusão de recarga

Funções comuns em uma Session persistente podem usar seu backend Mixed/JIT selecionado. Intervalos de inicialização retidos, depuração e limpeza limitada mantêm o caminho da VM. Operações nativas não suportadas ainda fazem fallback antes da entrada; regras de instruções, tempo, cancelamento, permissões e profundidade de chamada permanecem inalteradas.

Corpos de métodos interceptados suportados também usam negociação de capacidades do backend; chamadas aninhadas por meio de `Proceed` preservam interceptação, gravação de retorno de referências e controles de execução. Erros de interceptador sem localização fornecida pelo host usam o local da chamada; localizações explícitas e erros do corpo original são preservados.

Encaminhar diretamente o resultado original de `Proceed` preserva sua fronteira existente de cópia de retorno por valor, incluindo structs, tipos de valor nativos e arrays fixos. Um resultado substituído ou emprestado ainda recebe validação de tipo comum e cópia por valor. Métodos declarados para retornar uma referência preservam a semântica de referência.

Bindings nativos estáveis e callbacks podem reutilizar código de geração. `IHostBindingCatalog::GetRevision()` publica uma revisão de binding em tempo de execução; zero mantém catálogos personalizados com callbacks nativos inelegíveis. `FHostBindingRegistry` a atualiza automaticamente. Use `InvalidateRuntimeBindings()` quando alterações externas afetarem código de callback ou propriedade de tempo de vida. Dados mutáveis comuns lidos por um callback não precisam de revisão. Não mute um catálogo durante a execução. Setters de callback da Session invalidam o código retido; cada invocação recebe seus callbacks e serviços atuais.

`RetainMigratableValue(value, root, error)` junta explicitamente um grafo mantido pelo host ao grafo comum de migração global. Regras compatíveis de objetos, contêineres, aliases, ciclos e closures são compartilhadas. `root.Read()` retorna nulo enquanto a inicialização de substituição está pendente e retoma após uma efetivação bem-sucedida ou reversão concluída. Identificadores brutos copiados não devem ser acessados durante a preparação e não são realocados automaticamente. Raízes comuns ainda bloqueiam a substituição, raízes de geração ainda expiram e `Load`/`Clear` exigem que raízes migráveis sejam liberadas. A recarga de código-fonte exige `SetHotReloadEnabled(true)`; recargas transacionais de pacote/aplicação também usam esse serviço de migração.

Para recarga explícita de aplicação, chame `PrepareReloadApplication` na thread proprietária ociosa. Ele inicializa o candidato sem executar `main` e relata `Prepared` quando pronto. Chame `CommitReload` para publicá-lo ou `RollbackReload` para restaurar o programa anterior. Execução comum, leituras de valores retidos e alterações de configuração ficam suspensas até a conclusão.

A sobrecarga que recebe `FReloadMigration` mapeia nomes canônicos antigos para novos para tipos, globais e funções. Cada mapeamento é um-para-um. Inclua qualificação de módulo e assinaturas de sobrecarga quando presentes. `HostKeys` reindexa chaves de host retidas na mesma transação. Use identificadores separados do mesmo tipo registrado e protocolo de chave, e mantenha seus hashes estáveis durante a validação.

<a id="selective-root-retirement"></a>

Para desativar raízes específicas ao publicar uma substituição, chame `PrepareReloadApplication(app, migration, retire)` com um `std::vector<FValueRoot>` de raízes vivas retidas por `RetainMigratableValue` nessa Session. Até a conclusão, as leituras ficam suspensas. `CommitReload` invalida as raízes selecionadas, incluindo cópias do mesmo identificador. Após um `RollbackReload` bem-sucedido, as raízes podem ser lidas novamente com seus valores anteriores. As sobrecargas de um e dois argumentos migram todas as raízes elegíveis sem selecionar nenhuma para desativação. Se uma raiz separada retiver o mesmo valor, essa raiz ainda seguirá as regras comuns de migração.

Leia `GetReloadStatus()` na thread proprietária. `OperationId` é independente de `PreviousGeneration`, `CandidateGeneration`, `CurrentGeneration` e `CommittedGeneration`. A reversão restaura a geração ativa. Candidatos posteriores recebem novos números de geração. `Rejected` deixa o programa atual intacto; `Pending` significa preparado; `RolledBack` significa restauração concluída; `Applied` significa inicialização efetivada; `AppliedWithErrors` significa que a execução de negócio posterior ou a limpeza de valores em desativação falhou. `ResetRequired` concorda com `RequiresReset()` e proíbe execuções adicionais; recrie a Session se a reversão ou a limpeza não puderem ser concluídas. O instantâneo descreve a solicitação de recarga aceita mais recente. A reversão de script não desfaz efeitos colaterais nativos do host.

O código-fonte do Core, da incorporação C++ e de Application suporta caminhos UTF-8 em C++17 e C++20 por meio de `PathUtil::FromUtf8` / `ToUtf8`. Mantenha o suporte normal a `char8_t` habilitado. Recompile backends nativos e módulos com a implementação correspondente do Core mesmo quando as strings de versão do produto coincidirem.

### Validar uma recarga preparada

<a id="prepared-reload-validation"></a>

Use este fluxo de trabalho com um SDK de Session cujo `VeroScriptSession.h` declara `ValidatePreparedReload`. Após `PrepareReloadApplication` ser bem-sucedido, você pode passar um validador para `ValidatePreparedReload` na thread proprietária ociosa. Leia os metadados do candidato e sua geração com `FPreparedReloadView::GetModule()` e `GetGeneration()`. Use `VisitGlobal` para um valor global. Use um nome qualificado se um nome não qualificado for ambíguo. `VisitClassDefaults` avalia os inicializadores de campo e blocos de padrão, incluindo os de classes base, em um protótipo temporário desanexado sob as restrições de execução da recarga preparada.

A visualização e a referência de módulo são válidas durante o validador. Valores e referências de protótipo são válidos durante seus visitantes. Copie quaisquer dados simples necessários antes de retornar. Mantenha valores de script emprestados somente leitura e deixe-os com a Session. Um visitante de valor pode ler outras globais. Chame `VisitClassDefaults` após o retorno de qualquer visitante ativo.

Um validador bem-sucedido deixa o candidato em `Prepared` para `CommitReload` ou `RollbackReload` explícitos. Um retorno falso, uma exceção ou uma avaliação de protótipo com falha rejeita e reverte o candidato. Inspecione os diagnósticos e `GetReloadStatus()`. A reversão restaura a geração ativa e reabilita leituras para suas raízes de geração sobreviventes. A efetivação desativa raízes da geração antiga e consolida raízes migráveis. Recrie a Session se `RequiresReset()` for verdadeiro.

## Corrotinas conduzidas pelo host

<a id="host-driven-coroutines"></a>

Selecione um backend de VM que anuncie `VmCoroutineCapability` antes de habilitar corrotinas. Na thread proprietária da Session, chame `SetCoroutinesEnabled(true)` antes de carregar o programa. `StartCoroutine(name, arguments, handle)` executa uma função livre e aceita valores de argumento sem armazenamento de execução emprestado. Use `ResumeCoroutine(handle)` e `GetCoroutineState(handle)` na mesma thread. Use `CancelCoroutine(handle)` ou `CancelCoroutines()` para cancelar. Conclua corrotinas ativas antes de carregar ou recarregar outro programa.

Leia `FCoroutineResult.State` e `Execution`. `Yielded` pausa em `yield`. `Value.Read()` retorna nulo para um yield vazio e um ponteiro de valor para `yield false`. `Waiting` indica um `await` inacabado. Retomar enquanto a tarefa ainda está pendente retorna `Waiting`. `Completed`, `Cancelled` e `Failed` encerram a invocação.

O início captura os limites de execução e o token de cancelamento. As instruções acumulam entre retomadas, e o prazo continua decorrendo durante a suspensão. A interrupção usa [limpeza limitada](#bounded-interruption-cleanup). Se `RequiresReset()` retornar verdadeiro, siga o procedimento de redefinição antes de reutilizar a Session.

## Herança de classes de host e protótipos de objeto

`FHostBindingRegistry::SetTypeBase(derived, base, errorId)` registra herança entre duas classes de host registradas pelo mesmo provedor. Ele rejeita ciclos. Para permitir que uma classe de script derive de uma classe de host, habilite separadamente `SetTypeInheritable` nesse tipo de host. Configure o registro antes de compilar scripts que usam esses tipos.

`CreateObjectPrototype` inicializa armazenamento de campos desanexado e ignora a fábrica de subclasse do host. Use `ApplyClassDefaults` no protótipo quando blocos de padrão de classe forem necessários. Durante `CreateObjectStorage`, a fábrica de subclasse pode chamar `ConstructionReceiver->FillFromPrototype` por meio de seu contexto de callback. Use um prefixo de layout de campo compatível da mesma Session e geração de programa. A visualização do receptor é válida apenas durante o callback.

## Observando campos de contêiner e substituindo chaves de host

`ObserveContainerField(object, field, error)` relata mutações feitas por meio de aliases do contêiner compartilhado como mutações desse campo enquanto seu proprietário estiver vivo. Chame-o na thread proprietária ociosa da Session. Um contêiner compartilhado pode ter um proprietário de campo observado por vez. Arrays fixos mantêm semântica de valor.

`RemapHostKeyIdentity(current, replacement, error)` reindexa uma chave de host armazenada em contêineres persistentes. Exige uma Session carregada e ociosa sem corrotinas ativas nem reversão pendente. Preserve ambas as cargas úteis de chave durante a validação. Referências comuns ao objeto antigo não são afetadas. Use uma substituição com o mesmo tipo registrado e protocolo de chave. Uma colisão de chave rejeita a alteração antes da publicação.

## Chave de cache de bytecode (`CPP-01`) e opções de compilação incremental

- **Cache de bytecode de arquivo (`vs-env-vsbc-v2`)**: a chave de cache de arquivo do SDK C++ (`vs-env-vsbc-v2`) incorpora toda a política efetiva de compilação (definições, macros predefinidas, raízes de importação/stdlib, políticas de importação circular e de acesso ao projeto e extensões de compilação ativas), e seu sidecar `vs-env-proof-v1` registra `ver=3` (`CompileInputProofVersion = 3`; entradas legadas `ver=2` são invalidadas e recompiladas automaticamente). Quando a compilação produz avisos, a engine faz fallback para compilar a partir do código-fonte para que avisos nunca sejam perdidos silenciosamente entre execuções em cache (`CPP-01`).
- **Reutilização incremental e compilação paralela (`FCompileReuseSession` / `FCompileOptions`)**: `FCompileOptions` anexa `MaxParallelCompileThreads`, `IncrementalCacheDirectory` e `IncrementalCacheMaxBytes` (padrão 64 MiB) estritamente no final com valores padrão, preservando a inicialização agregada e a ABI C Interop `0x102`. Qualquer incompatibilidade de cache `VSIC v3`, shard legado `VSIC v1`/`v2`, corrupção, processador `Cacheable = false`, aviso ou diretório não gravável faz fallback silenciosamente para compilação em memória.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/embedding.md) · [de-DE](../de-DE/embedding.md) · [es-ES](../es-ES/embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](../it-IT/embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
