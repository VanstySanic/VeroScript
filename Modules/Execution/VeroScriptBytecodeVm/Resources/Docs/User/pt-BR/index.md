# Bytecode VM

`VeroScriptBytecodeVm` é o interpretador de bytecode com ID de backend `vs-bytecode` e nome de distribuição `vs-bytecode-vm`. Selecionar um interpretador é independente da escolha da política de execução `Vm`, `Mixed` ou `Jit`. Um host Core bruto/C++ não possui interpretador implícito.

## Usar o Runtime instalado

Mantenha o Runtime completo correspondente, incluindo `Vm/`. A seleção automática usa primeiro os candidatos habilitados do ambiente instalado selecionado; o interpretador incluído atua como fallback do produto quando não existe nenhum candidato automático de VM utilizável. A seleção explícita ou a desativação têm prioridade e não são substituídas por esse fallback. Os comandos abaixo selecionam o ID incluído ou um diretório descompactado compatível. Instale um `.vspkg` no ambiente escolhido antes de selecionar seu ID de backend. A instalação por si só não substitui um domínio de execução congelado; IDs personalizados exigem suporte a pacotes e o ambiente selecionado.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

## Incorporar o SDK estático

Em um alvo CMake existente de host chamado `app`, localize ambos os pacotes SDK correspondentes e vincule ambos os alvos. Em seguida, configure explicitamente cada VM bruta antes da execução. Vincular a biblioteca por si só não a seleciona. Hosts C++ Session/Engine configuram `FEngineConfig` ou usam a API de seleção explícita correspondente.

```cmake
find_package(VeroScript 0.7.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include <sstream>

std::ostringstream output;
VeroScript::VeroScriptVm vm(output);
VeroScript::BytecodeVm::Configure(vm);
```

## Seleção e compatibilidade

Um domínio congela seu interpretador quando a execução é confirmada; `Clear()` da Session e recarregamentos preservam essa escolha. Falhas na configuração preservam a seleção anterior. Use uma nova Session para alterar um interpretador congelado. A compilação que executa processadores de script também precisa de uma VM explícita; análise e compilação comuns sem esses processadores não precisam. Alinhe cabeçalhos do SDK, Core, compilador/runtime, arquitetura e identidade do backend; strings de versão coincidentes por si só não garantem compatibilidade binária. Produtos estáticos Mobile/Web fornecem sua própria montagem explícita em vez de carregar uma biblioteca desktop.

[C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md) · [CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md)

As regras unificadas de seleção automática, explícita e desativada estão documentadas em [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

`BytecodeVm::Configure(FEngineConfig&)` define os campos de fallback do produto. A sobrecarga de Session usa `SetFallbackVmBackendFactory`, preservando escolhas explícitas e candidatos do ambiente. Em contraste, `Configure(vm)` em uma `VeroScriptVm` bruta chama diretamente `SetVmBackendFactory`; a VM de baixo nível não resolve candidatos instalados por conta própria. Essa distinção também se aplica ao exemplo do SDK estático acima.

<!-- docs-navigation -->

---

[Usuário](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
