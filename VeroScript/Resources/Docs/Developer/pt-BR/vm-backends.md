# Backends de VM substituíveis

<a id="vm-provider-assembly"></a>

O Core é proprietário dos programas, valores, quadros lógicos, operações de linguagem, governança e despacho. O interpretador completo de bytecode pertence a `VeroScriptBytecodeVm` em `Modules/Execution/VeroScriptBytecodeVm`. Seu ID de backend é `vs-bytecode`; seu nome de pacote é `vs-bytecode-vm`. O Core puro não seleciona implicitamente nem uma VM nem um JIT. O Runtime monta explicitamente a biblioteca dinâmica oficial em `Vm/`; produtos estáticos Interop, Web e móveis injetam explicitamente sua VM.

## Montagem estática

```cmake
find_package(VeroScript 0.7.1 CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptBytecodeVm.h"
#include "VeroScriptVm.h"

auto factory = VeroScript::BytecodeVm::CreateFactory(VeroScript::GetVmHostServices());
VeroScript::VeroScriptVm vm(output);
std::string error;
if (!vm.SetVmBackendFactory(factory, error))
{
	throw std::runtime_error(error);
}
```

## Montagem dinâmica

```cpp
if (!vm.SetVmBackendPath("./Vm", error))
{
	throw std::runtime_error(error);
}
```

```text
veroscript --vm-backend vs-bytecode app.vs
veroscript --vm-backend ./custom-vm app.vs
veroscript --vm-backend ./Vm/VeroScriptVmBytecode.dll app.vs
```

A seleção pertence a um domínio de execução e congela quando a execução do script é confirmada. `Session.Clear()` não a descongela. Cada contexto ativo tem uma instância separada; reentrada síncrona usa a mesma instância ativa. O backend oficial pode reutilizar uma instância totalmente ociosa no mesmo domínio e na mesma thread. Uma configuração com falha preserva a escolha anterior; uma falha antes da entrada permanece corrigível.

Processadores de compilação de script também exigem uma escolha explícita de execução: `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` ou `.VmBackendPath`. Análise sintática, compilação comum e análise que não executam processadores não precisam de VM. Workers e contextos isolados de encerramento herdam a seleção e as regras de governança existentes.

## Build independente e SDK

O contrato de execução é somente cabeçalho (*header-only*) e não vincula nenhum binário do Core. Os backends chamam operações de linguagem por meio de serviços fornecidos por seu proprietário real do Core. Hosts vinculam o Core mais uma VM estática, ou vinculam o Core e carregam uma VM dinâmica. Um SDK combinado pode conter ambos; vincular por si só não realiza registro.

```text
cmake --install <build> --component VeroScriptExecutionContract --prefix <sdk>
cmake --install <build> --component VeroScriptBytecodeVmSdk --prefix <sdk>
cmake -S Modules/Execution/VeroScriptBytecodeVm -B <vm-build> -DCMAKE_PREFIX_PATH=<sdk>
```

## Restrições de execução e publicação

`EExecutionBackend::Vm`/`Mixed`/`Jit` continua sendo uma política separada. Nenhum JIT é selecionado por padrão. A ausência de VM/capacidade relata um erro sem preparar argumentos duas vezes nem ocultar o fallback. Limites, cancelamento, permissões e limpeza limitada compartilhada mantêm a semântica do Core. Limpeza incompleta ou estado inválido de backend exige reinicialização da Session. A versão do produto é 0.7.1; os binários também devem corresponder às impressões digitais de cabeçalhos públicos, compilador, STL, CRT, plataforma e layouts. O Windows usa configurações `/MD` correspondentes; iOS/Web usam montagem estática. Testes de desktop não substituem a validação de cadeia de ferramentas/dispositivos móveis.

A distribuição independente fornece um arquivo ZIP/tar portátil e um `.vspkg` instalável com seu manifesto na raiz do arquivo. Instale este último com `veroscript install ./vs-bytecode-vm-0.7.1-<target>.vspkg --path=<project>`. A instalação registra o serviço `vm` e o ID `vs-bytecode`; ela não altera um domínio de execução existente. Uma extração portátil pode ser selecionada diretamente por arquivo ou diretório.

## Compilação sem uma VM

```cmake
find_package(VeroScript 0.7.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript)
```

```cpp
#include "VeroScriptCompile.h"

auto compiled = VeroScript::VeroScriptCompile::CompileSource(
	"int answer(){return 42;}", "answer.vs");
// compiled.bSuccess / compiled.Error / compiled.Module
```

GUI e outros hosts do SDK C++ passam sua VM selecionada por meio de `FEngineConfig`; scripts de marcação usam `Gui::FMarkupScriptOptions::Engine`. Adaptadores preservam essa escolha; o SDK C++ bruto não seleciona um backend implicitamente. Testes independentes de módulo no repositório podem fornecer explicitamente `-DVEROSCRIPT_TEST_VM_LIBRARY=<matching dynamic backend file>`.
