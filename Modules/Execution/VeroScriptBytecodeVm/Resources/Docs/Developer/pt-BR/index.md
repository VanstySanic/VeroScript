# Manutenção da VM de bytecode

O Core é responsável pelas operações da linguagem, valores, frames lógicos, governança, limpeza e contratos de despacho. Este módulo é responsável pelo interpretador completo em `Private/VeroScriptBytecodeVmExecution.cpp`, pela execução de membros e pelos diagnósticos. A biblioteca estática e o módulo dinâmico vinculam o `VeroScriptExecutionContract` (somente cabeçalhos), e não um segundo binário do Core. `BytecodeVm::CreateFactory` recebe serviços do Core proprietário real.

`FVmInvocation` recebe frames do Core já preparados. Preserve sua geração de domínio/contexto/programa, token de chamada e fronteira de frame; não prepare argumentos nem entre no frame duas vezes. Defina `bEntered` antes da primeira operação semântica. `NotEntered` só é válido enquanto nenhuma execução tiver iniciado. Continuações, instrumentação, governança e comportamento de limpeza/redefinição incompleta continuam sendo contratos do Core.

Cada contexto ativo possui uma instância; a reentrada síncrona usa sua instância ativa. O backend oficial suporta revinculação em estado ocioso no mesmo domínio/thread. Desvincule programas obsoletos antes da substituição e retenha a factory/módulo enquanto houver instâncias. A factory alocadora destrói suas instâncias; o descritor de consulta fornece a destruição da factory no módulo alocador.

O ponto de entrada dinâmico é `veroscript_vm_query`. Valide `CoreVersion` do produto, o tamanho do descritor, `BuildVmModuleAbi()`, ID/versão e capacidades antes de usar a factory. A codificação do produto é major:8/minor:8/patch:16; ela é distinta da codificação de versão da ABI C. A identidade de implementação gerada rastreia os arquivos-fonte do módulo. A correspondência de cabeçalhos públicos/compilador/STL/CRT/plataforma/layout é obrigatória mesmo quando as strings de versão do produto coincidem.

`VS_VEROSCRIPT_VM_VERSION` é a configuração numérica `major.minor.patch` de cache do CMake para o produto VM independente; seu padrão é `0.7.1`. Ela fornece `VEROSCRIPT_VM_VERSION` gerado, os descritores de versão de factory/módulo e a versão do pacote CMake instalado. Empacotadores completos passam a versão de negócio `Vm` registrada e rejeitam caches obsoletos ou artefatos incompatíveis. Mantenha essa versão do produto separada de `CoreVersion`, da ABI de serviço e das impressões digitais de implementação/cabeçalho; alterar a versão não torna binários incompatíveis utilizáveis.

O projeto CMake independente consome um `VeroScriptExecutionContract` instalado; a integração na raiz também fornece o Core real para testes. `VeroScriptVmBackendStaticTests` e o opcional `VeroScriptVmBackendDynamicTests` exercitam ambas as formas. `Resources/Tests/Contract.cpp` e `Package.py` cobrem o consumo de contrato/pacote. Alterações exigem verificar capacidades, fallback antes da entrada, reentrada, governança, limpeza/redefinição, tempos de vida dos proprietários e consumidores instalados. iOS/Web compilam montagem estática; resultados em desktop não comprovam validação em dispositivo/plataforma.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/pt-BR/vm-backends.md)

<!-- docs-navigation -->

---

[Desenvolvedor](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
