# Contrato de implementação de memória gerenciada

O núcleo é proprietário dos serviços de memória em `Public/VeroScriptMemory.h` e `Private/Memory/`. O rebaixamento do compilador fica em `Private/Compiler/VeroScriptCompilerMemory.cpp`, e o despacho de execução em `Private/ExecutionSupport/VeroScriptVmMemory.cpp`. `stdlib/memory.vs` é uma entrada de módulo, não uma segunda implementação. Os adaptadores devem compartilhar esses serviços e não devem criar registros independentes de identidade nem enfraquecer as verificações de propriedade.

## Invariantes e verificação

Valide a procedência confiável do handle antes de acessar um payload. A identidade do objeto usa informações fracas de propriedade e não deve prolongar o tempo de vida nem confundir um endereço reutilizado com o objeto antigo. Regiões mantêm um proprietário compartilhado; descritores de visualização incluem deslocamento, comprimento, geração e tipo somente leitura. `FMemoryContext` é proprietário de um domínio de acesso; contextos de worker compartilham a contabilização de cota e têm threads proprietárias distintas. Um chamável retido permitido em outra thread ainda não pode transferir esse domínio.

Toda operação, incluindo um intervalo de comprimento zero, valida domínio, geração, limites e permissão de escrita. O crescimento próprio contabiliza ambas as alocações antes de confirmar. Operações em massa verificam governança a cada 64 KiB e cobram ceil(bytes/64); escritas escalares verificam antes de tocar nos bytes. Concessões (*leases*) impedem alterações estruturais e acesso conflitante a bytes. Callbacks de liberação executam fora dos locks do núcleo, uma única vez, e não devem lançar exceções.

## Integração com host e limites

Use `VeroScriptMemory.h` com um `FMemoryContext` persistente, ou o `GetMemoryContext()` de uma Session C++. A ABI C usa `vs_interop_memory_*` com exatamente uma Session ou contexto de chamada ativo. O `vs_interop_buffer` existente permanece um buffer separado para resultados de serialização.

O registro externo transfere a responsabilidade de liberação somente em caso de sucesso. Todo alias compartilha a invalidação. Concessões de leitura/escrita excluem acesso conflitante e alteração estrutural com `Busy`. Libere o token opaco exatamente uma vez após a conclusão do trabalho nativo; a liberação funciona em qualquer thread e após a destruição da Session. O callback externo final é executado fora dos locks do núcleo e não deve lançar exceções. Um ponteiro obtido sem uma concessão é apenas uma observação imediata.

`MaxBufferBytes` limita cada capacidade/comprimento externo; `MaxRetainedBytes` contabiliza toda a capacidade própria mais bytes emprestados, incluindo as alocações antiga e nova durante o crescimento. Zero significa ilimitado. `OwnedBytes`, `BorrowedBytes` e `PeakOwnedBytes` excluem metadados de VM/objeto. `Run`, `Clear` e recarregamento não redefinem a contabilização retida. Contextos de worker compartilham o orçamento, mas têm domínios de acesso separados. Regiões não podem passar por capturas de tarefas, argumentos, retornos ou canais.

C#: `session.Memory`, `SetMemoryLimits`, `using var lease = memory.AcquireLease(bytes, true)`. Python: `session.memory`, `set_memory_limits`, `with memory.acquire_lease(bytes, write=True) as lease`; libere memoryviews exportadas antes de fechar a concessão. Ambas as vinculações fixam buffers externos até a liberação final da região/concessão. Callbacks nativos consultam os alvos originais ref/const-ref por meio de `vs_interop_memory_call_argument_address`, C# `context.GetArgumentAddress` ou Python `current_memory().argument_address`. Cópias de marshaling por valor retornam `Unsupported`.

## Backends e depuração

VM e Mixed são suportados. O AsmJit rejeita funções sensíveis a endereço ou funções membro de memória do núcleo antes da entrada e usa o fallback existente da VM; builtins reais de memória usam serviços do núcleo. A governança de execução mantém sua política existente da VM. O AOT independente C++/C#/Python rejeita uso real de memória; uma importação não utilizada de memory/core é permitida. Bytecode e pacotes armazenam operações, nunca ponteiros nativos, tokens de concessão ou registros de identidade. Snapshots padrão de objeto rejeitam handles de região aninhados; persista snapshots explícitos de bytes ou use um serializador explícito.

A depuração pausada exibe metadados de memória do núcleo. `variablesReference` do DAP permanece um identificador de protocolo; `readMemory`/`writeMemory` arbitrários não são habilitados. Runners Android JNI e iOS reutilizam o Core e desabilitam endereços nativos por padrão. Sessions diretas em C#/Python exigem configuração explícita de cota e capacidades do host. Wasm usa IDs/comprimentos/limites bigint e regiões pertencentes à instância; callbacks de concessão reconstroem visualizações de memória linear após o crescimento do heap. Cotas de região de host Wasm são distintas das cotas de Session de script (16 MiB por região / 32 MiB retidos por padrão).

Mantenha `memory.json` nos diretórios de locale do Core, com IDs estáveis e conjuntos de chaves iguais. Teste armazenamento próprio/externo, identidade, expiração de visualização, limites, concessões ocupadas, propriedade de callback, liberação entre threads, encerramento de Session, recarregamento, snapshots, restrições de worker e rejeição de backend. Execute os testes de memória do Core/Cpp/Interop, contratos de memória das vinculações, testes de implantação de locale e verificações de documentação. Testes Web devem cobrir crescimento de heap e exclusão de entrada interativa; a aceitação em dispositivos móveis permanece separada.


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory-runtime.md) · [de-DE](../de-DE/memory-runtime.md) · [es-ES](../es-ES/memory-runtime.md) · [fr-FR](../fr-FR/memory-runtime.md) · [it-IT](../it-IT/memory-runtime.md) · [ja-JP](../ja-JP/memory-runtime.md) · [ko-KR](../ko-KR/memory-runtime.md) · [pt-BR](memory-runtime.md) · [ru-RU](../ru-RU/memory-runtime.md) · [zh-CN](../zh-CN/memory-runtime.md) · [zh-TW](../zh-TW/memory-runtime.md)
