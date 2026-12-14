# Backend JIT opcional

## Seleção e compatibilidade

O AsmJit é um backend JIT opcional, distribuído separadamente do Runtime. Escolha a política de execução de forma independente do backend. A [referência de backend da CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md#cli-backend-policy) define escolhas herdadas do projeto, `auto`, `none`, IDs/caminhos explícitos e comportamento de fallback. Este guia aborda o pacote AsmJit, a compatibilidade nativa e o carregamento manual.

Com um JIT compatível instalado e habilitado em `MyProject`, os comandos abaixo utilizam a escolha herdada e solicitam explicitamente a seleção automática, respectivamente:

```text
veroscript --path ./MyProject --backend=jit ./MyProject/main.vs
veroscript --path ./MyProject --jit-backend=auto --backend=mixed ./MyProject/main.vs
```

Para implantação manual a partir de um arquivo portátil, baixe o arquivo funcional em `Release/Modules/Execution/Jit/<target>/<version>/archives/` e extraia-o separadamente do Runtime. Não há instalador independente. Escolha explicitamente a biblioteca ou o diretório extraído. Uma string de versão idêntica por si só não comprova compatibilidade: use um backend compatível com o Core, a arquitetura, o compilador, a biblioteca padrão e a configuração de runtime do host. Um backend portátil selecionado pode otimizar sem emitir código de máquina nativo.

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
veroscript --jit-backend="/path/to/backend-library" --backend=jit main.vs
```

## Caminhos e substituição

Estas regras do carregador de arquivo/diretório aplicam-se a caminhos explícitos, separadamente da seleção automática ou por ID do ambiente de módulos. Um arquivo de biblioteca fixa um único módulo. Um diretório pesquisa sua raiz e até dois níveis filhos em ordem lexical UTF-8 de caminhos; o primeiro candidato compatível e utilizável vence. No Windows, os nomes começam com `VeroScriptJit`; no Linux/macOS, começam com `libVeroScriptJit`. São aceitos no máximo 4096 candidatos. Entradas filhas ilegíveis são ignoradas. Caminhos relativos usam o diretório de trabalho atual. O carregador de caminhos não pesquisa variáveis de ambiente, o registro nem locais padrão implícitos. Altere a seleção apenas em estado ocioso; falhas preservam a seleção anterior. Um caminho vazio nas APIs de incorporação desativa o backend.

## APIs de incorporação

C++ usa `SetJitBackendPath`; C usa `vs_interop_session_set_jit_backend` e `vs_interop_session_get_jit_backend_info`; C# usa `SetJitBackend` e `GetJitBackendInfo`; Python usa `set_jit_backend` e `get_jit_backend_info`. Escolha a política de execução separadamente. O módulo permanece carregado enquanto factories, instâncias, workers ou artefatos executáveis retidos precisarem dele.

O nome oficial do pacote e o prefixo dos arquivos de lançamento são `vs-asmjit` (por exemplo, `vs-asmjit-0.8.1-win-x64.zip`). O ID do backend de serviço usado para seleção por nome continua sendo `asmjit`.

<a id="jit-execution-diagnostics"></a>

## Inspecionar a execução JIT

Antes da execução em um host C++, defina `Diagnostics.MaxFunctions` com um valor positivo e aplique a política com `SetJitPolicy`. Defina também `MaxSites` para coletar resultados limitados de laços tipados e chamadas diretas. Após a execução, leia `VeroScriptSession::GetLastJitDiagnostics()` ou `VeroScriptVm::GetJitDiagnostics()` para uma VM gerenciada diretamente. `MaxFunctions` tem padrão zero. Se `DroppedRecords` for diferente de zero, trate o instantâneo como parcial.

## Execução nativa controlada e AOT estático

<a id="controlled-native-execution"></a>

Limites de execução, cancelamento, permissões, frames e valores continuam sob responsabilidade do Core. Funções sem suporte ou não instrumentadas fazem fallback antes da entrada; erros nunca reexecutam uma função. O JIT Mixed controlado requer ativação explícita via `FJitPolicy::bEnableControlledMixed` (ABI C `enable_controlled_mixed`, C# `EnableControlledMixed`, Python `enable_controlled_mixed`); a linha de base nativa inicial por passo pode ser mais lenta que a VM. O modo Jit explícito é independente dessa política. `ControlledNativeExecutions` / `AotExecutions` contabilizam entradas nativas reais.

Consulte [Incorporação móvel experimental — Execução nativa controlada e AOT estático](../../../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md#mobile-jit-selection).

As regras unificadas de seleção automática, explícita e desativada estão documentadas em [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

## Otimizações de hotspot do AsmJit na versão 0.6.1 (`JIT-01`)

Em alvos com AsmJit habilitado, a versão 0.6.1 estende o caminho rápido de despacho polimórfico dinâmico para argumentos escalares locais (`int`, `uint`, `int64`, `uint64`, `float`, `double`), introduz um cache direto de método de transformação indexado por tipo em tempo de execução (`FDirectI32TransformMethodCache`) e otimiza sequências indiretas de leitura-modificação-escrita (RMW) em arrays que compartilham o mesmo índice para eliminar verificações redundantes de limites/tipo e reduções de módulo. Essas otimizações aplicam-se estritamente ao backend AsmJit, preservando 100% de paridade semântica entre VM, Mixed e JIT.

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
