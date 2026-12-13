# Manutenção do backend

Consulte [Serviços JIT do Core e concorrência](../../../../../../../VeroScript/Resources/Docs/Developer/pt-BR/jit-and-concurrency.md#native-abi-version).

O Core é responsável pelo contrato de execução, pelos contratos públicos de JIT, pelos serviços de runtime, pela validação, pelo agendamento e pela contabilização de gerações. A IR concreta, o lowering, a emissão nativa, a execução portátil Linear e o armazenamento de executáveis pertencem a `Modules/Execution/VeroScriptAsmJit`, e não ao Core. `Private/JitSupport` implementa o cache genérico e o carregador de módulos. As impressões digitais dos cabeçalhos públicos e o handshake de compilador/STL/runtime/plataforma — e não apenas a versão do produto — determinam a compatibilidade binária do backend. O interpretador de bytecode pertence ao módulo independente `VeroScriptBytecodeVm`.

## Compilação e ABI

`VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` compila o Core sem o backend concreto. Defina como `ON`; `VEROSCRIPT_ENABLE_ASMJIT=ON` habilita a emissão nativa e `OFF` mantém a execução portátil Linear. Hosts compilados a partir do código-fonte vinculam `VeroScriptAsmJit` e injetam `CreateAsmJitBackendFactory()`. `VeroScriptAsmJitBackend` compila um módulo compartilhado separado sem uma cópia do Core. Alvos emissores importados exigem PIC compatível quando necessário, e seu proprietário distribui as dependências compartilhadas. O carregamento dinâmico no Windows exige `/MD` ou `/MDd`.

```cmake
target_link_libraries(MyHost PRIVATE VeroScriptAsmJit)
```

## Contratos de runtime

Mantenha distintos os estados de compilação `Ready / Unsupported / Deferred / Failed` e de invocação `NotEntered / Returned / ControlTransfer / Failed`. Apenas `NotEntered` permite a reexecução na VM. O Core valida propriedade, serviços e orçamentos antes da publicação. Executáveis retêm a propriedade de código/módulo; contextos de invocação, frames e valores são emprestados apenas enquanto estiverem ativos. Readquira as visualizações após chamadas aninhadas. Sinalizadores ativos de erro/controle/callback devem ser relidos em cada decisão de caminho rápido.

A elegibilidade para reutilização de código em Session, a execução governada, os limites de retenção e a contabilização são mantidos em [Session C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/Developer/pt-BR/session.md#session-jit-cache).

## Verificações de lançamento

O handshake POD `veroscript_jit_query` verifica a API, a impressão digital dos cabeçalhos públicos, o compilador/STL, o modo C++, o runtime e a plataforma antes de criar uma factory C++. Preserve o tempo de vida da biblioteca por meio de factories, workers e artefatos executáveis. Teste o Core sem backend, contratos personalizados injetados, bibliotecas incompatíveis, seleção explícita de arquivo/diretório, fallback sem reexecução, recuperação de recursos e invalidação do cache da Session. Empacote usando `package-veroscript-jit.py`; versões independentes de backend não flexibilizam a correspondência de ABI. Dispositivos e simuladores iOS proíbem carregamento dinâmico e emissão nativa; backends portáteis injetados estaticamente exigem validação própria.

O build Gradle do AAR Android lê `businesses.Jit` em [ReleaseVersions.json](../../../../../../../Resources/Tools/Packaging/ReleaseVersions.json). `-PveroscriptAsmJitVersion=<version>` seleciona uma versão explícita do produto AsmJit.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/pt-BR/jit-and-concurrency.md)

## Cotas de bytes retidos

Um valor zero em `MaxNativeBytes` ou `MaxRetainedPayloadBytes` não permite bytes retidos nessa categoria; esses limites de bytes diferem dos orçamentos de política ilimitados quando definidos como zero.

Os arquivos oficiais de backend são publicados em `Release/Modules/Execution/Jit/<target>/<version>/archives/`. Os módulos não possuem novos instaladores independentes. O payload funcional mantém as dependências de runtime e os avisos legais, excluindo documentação, exemplos, testes, benchmarks e símbolos. Mantenha a documentação-fonte em Resources/Docs e publique-a por meio da coleção integrada de documentação em Resources.

## Manutenção de dependências embutidas

O AsmJit pertence a este módulo. Mantenha o código-fonte em `ThirdParty/asmjit`, preserve a [licença](../../../../ThirdParty/asmjit/LICENSE.md) original e registre a revisão upstream em [VERSION.txt](../../../../ThirdParty/asmjit/VERSION.txt). Não mova o código-fonte embutido para Resources/Docs nem o copie para o Core. `VEROSCRIPT_ENABLE_ASMJIT=OFF` seleciona a implementação portátil de um backend compilado; `VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` omite este módulo de backend.

Ao atualizar a dependência, substitua a revisão embutida, preserve seus avisos e as licenças do banco de dados de geração de código, atualize VERSION.txt e a reprodução exata da licença em [o aviso do módulo](../../../Licenses/NOTICES.md), reconfigure e execute os testes de JIT e empacotamento. Preserve a compatibilidade de compilador/STL/runtime e valide tanto as configurações com emissão nativa quanto as portáteis. O componente de instalação do backend exporta LICENSE.md e VERSION.txt para `licenses/asmjit/`; verifique seus bytes em relação aos arquivos-fonte proprietários. O índice compartilhado de avisos é Resources/Licenses/README.md; os avisos de dependências pertencem ao módulo que as consome.

## Blocos escalares controlados e cobertura parcial de laços

Laços inteiros curtos e controlados podem usar um CFG nativo com blocos de operandos primitivos do Core. Cada instrução de bytecode ainda verifica e contabiliza limites, cancelamento e tempo limite; as contagens não são pré-cobradas em lotes. EnableScalarBlocks recusa verificações personalizadas de execução do host e observadores de mutação antes da entrada. Representações escalares sem suporte retomam os serviços normais na instrução atual sem verificações/contagens duplicadas nem reexecução da função. Laços complexos mantêm a seleção de custo da VM.

O operador `+=` em strings compatíveis em tipo participa da validação normal de CFG. Um laço de texto não otimizado não oculta outro laço com implementação nativa na mesma função. O modo Mixed controlado continua exigindo ativação explícita.

Expressões receptoras inteiras pequenas e lineares podem preferir o plano de chamada limitado do Core em vez de uma ponte de chamada nativa. Trata-se de uma escolha de custo após a compilação/validação normal do backend; falhas, observadores de mutação e governança de execução mantêm seus caminhos normais na VM. Corpos maiores, chamadas e laços continuam elegíveis para seus planos independentes de backend.

`bPreferVmForNestedExecution` aplica-se apenas a um chamador interpretador não governado; chamadas independentes do host e chamadores nativos mantêm sua entrada nativa.

Consulte [Serviços JIT do Core e concorrência — Validação](../../../../../../../VeroScript/Resources/Docs/Developer/pt-BR/jit-and-concurrency.md#construction-dispatch).

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
