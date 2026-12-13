# Documentação técnica do VeroScript Interop

`VeroScriptInterop` é a ABI de processo C11 estável usada por hosts que não são em C++. Este documento destina-se a mantenedores de bindings. O cabeçalho da ABI, a implementação, os testes e os bindings gerados para consumidores são a referência autoritativa; este documento não deve inventar abstrações de linguagens gerenciadas que não existam no contrato C.

## Superfície da ABI

O cabeçalho público define contextos opacos de sessão, valor, invocável (callable), contexto de chamada, buffer, pacote, interceptação, tipo genérico de host e serialização. Ele também define visualizações (views) de string e bytes, valores de status e enumeração, opções de sessão, sobreposições de código-fonte, configuração de runtime, política/estatísticas de JIT, assinaturas nativas, descrições de tipos de host, eventos de mutação e callbacks visitantes. A capacidade de cache JIT de sessão expõe uma chave de política, limites de recursos retidos e estatísticas cumulativas do contexto de cache. Passe as estruturas completas atuais.

As funções exportadas cobrem consultas de runtime/versão/capacidade, buffers, catálogos de localidade, criação e destruição de sessão, configuração, carregamento de código-fonte/arquivo, execução, valores, chamadas, pacotes, bindings de host, interceptadores, mutação, reflexão e serialização. Os nomes exportados, layouts, convenção de chamada, valores de enumeração e significados de status fazem parte da ABI, não são mera prosa.

## Propriedade e visualizações (views)

Identificadores (handles) opacos possuem regras explícitas de criação, empréstimo, retenção e destruição. Uma visualização (view) não detém propriedade. Uma visualização de string ou de bytes retornada não deve sobreviver ao objeto que a possui, e um buffer deve ser copiado antes que o proprietário seja liberado. Contextos de callback são válidos apenas durante a chamada de callback documentada. Os bindings devem tornar essas restrições visíveis em vez de depender de uma suposição de coletor de lixo ou contagem de referências que a ABI C não garante.

## Callbacks e threads

Os resultados de callbacks são retornados por meio do contrato de status de callback da ABI. Exceções em callbacks, falhas de conversão e dados de usuário inválidos devem ser reportados sem vazar recursos nativos. Callbacks de host podem ser chamados a partir de workers de script; portanto, o estado pertencente ao host exige sua própria sincronização. Restrições da thread criadora e regras de reentrância de callbacks devem permanecer alinhadas com o núcleo e com cada adaptador de linguagem.

## Versionamento

`vs_interop_get_abi_version()` informa o contrato da ABI. A versão semântica do runtime, os bits de capacidade, os metadados de pacote e a versão da ABI são valores distintos. Não coloque um marcador numérico de pré-lançamento na prosa de versão voltada ao usuário nem trate um número de ABI como a versão do produto. Campos e funções aditivos exigem uma decisão de compatibilidade; alterações de layout ou enumeração exigem revisão de ABI e atualizações nos consumidores.

Para um Interop SDK desktop compilado a partir do código-fonte atual, a auditoria de lançamento verifica ambas as exportações de versão CMake em `lib/cmake/VeroScriptInterop/`. `VeroScriptInterop_VERSION` em `VeroScriptInteropConfig.cmake` e `PACKAGE_VERSION` em `VeroScriptInteropConfigVersion.cmake` devem corresponder à versão do produto Interop selecionada para o lançamento.

## Localização

As funções de localidade selecionam e enumeram diretórios de catálogos BCP 47 canônicos. A descoberta de localidades não deve presumir uma quantidade fixa de idiomas. Chaves de catálogo, nomes de funções exportadas, códigos de status, valores de ABI, IDs de diagnóstico e strings de versão nunca são traduzidos.

## Detalhes de sessão, valores e callbacks

As APIs de sessão distinguem operações da thread proprietária, operações de sessão ociosa e operações permitidas durante uma execução. Carregamento, limpeza, reflexão, gerenciamento de pacotes, configuração e alterações de bindings são rejeitados quando suas pré-condições não são atendidas. `vs_interop_session_copy_last_error()` é o fallback para erros em nível de operação; diagnósticos estruturados são lidos por meio das APIs de contagem de diagnósticos, argumentos de diagnóstico e diagnóstico formatado.

A superfície de valores inclui valores escalares, strings, enums, objetos de host, arrays, mapas, mapas ordenados, conjuntos, filas, pilhas, deques e canais. Callbacks de enumeração recebem visualizações emprestadas. A capacidade de um canal é configurada antes do primeiro uso; fechar o canal acorda operações bloqueadas, e falhas de envio/recebimento retornam um status mais um buffer UTF-8 gerenciado opcional de erro. Transferências aninhadas de capacidades e conversões de tipo inválidas são erros do mecanismo em vez de coerções bem-sucedidas.

Os auxiliares de contexto de callback fornecem o caminho suportado para retornar um erro a partir de funções nativas de host, fábricas de tipos genéricos de host, interceptadores de instância e callbacks externos de serialização/desserialização. Um callback não deve destruir ou limpar sua sessão proprietária de forma reentrante, a menos que a implementação reporte explicitamente a operação como um erro do mecanismo. Dados de usuário de callbacks, payloads de objetos de host e raízes gerenciadas devem sobreviver a toda entrada possível de callback.

## Páginas detalhadas

- [ABI e tempo de vida do Interop](abi-and-lifetime.md)
- [Valores, callbacks e pacotes do Interop](values-and-callbacks.md)

## Fonte de verdade

Use `Public/VeroScriptInterop.h`, a implementação privada e os testes, a configuração de pacote CMake e os adaptadores C# e Python que consomem a ABI. Atualize este documento a cada alteração de propriedade, layout, callback, threading, status, localidade, capacidade ou versionamento.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
