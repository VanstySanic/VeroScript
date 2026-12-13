# Regras de testes e extensão de tooling

Esta página registra as regras de compatibilidade para estender a camada de tooling.

## Cobertura de recursos e protocolos

Todo recurso público precisa de um teste em nível de resultado. Um recurso que cruza um limite LSP ou DAP também precisa de cobertura de serialização e transporte. A superfície atual de testes LSP inclui enquadramento, correlação JSON-RPC, entrada malformada, inicialização, notificações de ciclo de vida, sincronização incremental, versões de documento, cancelamento, diagnósticos, configuração, conclusão, implementações geradas de sobrecarga e de membros de interface, hover, navegação, símbolos, tokens semânticos, ajuda de assinatura, referências, destaques, renomeação, formatação, símbolos do espaço de trabalho, desligamento, saída e erros de método não suportado. A cobertura de conclusão inclui classificação por correspondência textual, `sortText` e a regra conservadora de `preselect`. A cobertura de tokens semânticos inclui intervalos de fallback do analisador léxico, recuperação de buffer incompleto, palavras de tipos primitivos como `keyword` e palavras de tipos de contêiner como `type`. Os testes de conclusão também cobrem o agrupamento de sobrecargas pelo nome visível e a geração de esqueletos de métodos compiláveis. Os testes de tipos integrados também cobrem hover localizado, ausência de definição no código-fonte e recusa de renomeação.

A cobertura de conclusão qualificada também deve provar que a folha `Label` e `InsertText` permanecem como contrato de inserção, que `LabelDescription` é serializado como `labelDetails.description` e que `$valencePresentation` opcional possui intervalos de exibição UTF-16 corretos sem alterar a filtragem ou a ordenação.

A cobertura de segmentos de namespace deve verificar separadamente que a conclusão em expressão/instrução anexa `::` somente quando o intervalo de substituição não tem um separador logo em seguida, e que destinos `using namespace` inserem apenas o nome folha.

Os testes de espaço de trabalho cobrem sobreposições, análise de arquivos importados, caminhos de importação, definições e macros predefinidas, importações circulares, acesso em todo o projeto, catálogos de vinculação ordenados, definições duplicadas de catálogo, recarregamento de catálogo e limpeza de diagnósticos obsoletos. Os testes de localização verificam a paridade de chaves de catálogo e marcadores de posição, o comportamento de fallback, identificadores estáveis de diagnóstico, texto de exibição localizado de tipos integrados e a preservação de identificadores não traduzíveis de protocolo e de linguagem. A cobertura de localização também verifica descrições de conclusão geradas e títulos de `refactor.rewrite`, incluindo seus marcadores de posição de assinatura.

Os testes devem descobrir os diretórios de catálogo disponíveis em tempo de execução. Eles não devem presumir um número fixo de localidades.

## Limite de extensão

Adicione a semântica da linguagem ao núcleo primeiro. O tooling deve consumir apenas APIs públicas de código-fonte, AST, diagnóstico, metadados de módulo e depurador. Uma consulta de tooling não deve contornar esse limite para inspecionar estado privado do compilador ou da VM.

Para um novo recurso, atualize estes contratos em conjunto:

1. tipos públicos de resultado e opção, incluindo código-fonte, intervalo, versão e semântica de falha;
2. o serviço direto e seu comportamento no espaço de trabalho;
3. serialização de protocolo e anúncio de capacidades, somente quando o comportamento for seguro e completo;
4. localização apenas para prosa genuinamente voltada ao usuário; e
5. testes focados de recursos, localização e transporte.

A superfície de capacidades LSP deve corresponder aos manipuladores seguros reais. Operações não suportadas não devem ser descritas como disponíveis, e um manipulador não deve fabricar uma edição ou localização. O servidor atual anuncia resolução de conclusão, definição de tipo, implementação, intervalos de seleção, links de documento, tokens semânticos completos e delta, além de formatação de documento, de intervalo e ao digitar. Seus tipos de ação de código anunciados são `source.formatDocument`, `source.organizeImports` e `refactor.rewrite`; `organizeImports` aparece quando importações duplicadas exatas podem ser removidas com segurança, enquanto ações de reescrita geram implementações elegíveis de métodos herdados ou de interface em uma posição de cursor em branco dentro de um corpo de tipo. A formatação de intervalo expande uma seleção para linhas físicas completas e retorna o intervalo de substituição real.

## Comportamento de falha e recuperação

Documentos malformados, entrada incompleta, requisições inválidas, cancelamento, definições duplicadas de catálogo, localidades não suportadas e estado obsoleto do espaço de trabalho são estados esperados. A recuperação deve manter o host responsivo sem fabricar declarações, intervalos, diagnósticos ou edições.

Um resultado de recurso vazio é diferente de uma falha de protocolo ou de transporte. Um diagnóstico de linguagem é diferente de um erro de enquadramento ou de uma requisição JSON-RPC inválida. Preserve essas distinções através do serviço direto, do adaptador e do host.

Quando uma versão de documento não for mais recente que a versão rastreada, ignore a alteração. Quando um documento ficar limpo, publique uma lista de diagnósticos vazia. Quando um arquivo importado desaparecer de um novo resultado de análise, limpe seus diagnósticos anteriores. Estes são requisitos de corretude.

## Lista de verificação de revisão

Antes de publicar uma alteração de tooling, confirme:

- cabeçalhos públicos e implementações concordam sobre formatos de resultado e opção;
- todos os intervalos de código-fonte e edições usam os contratos de coordenadas compartilhados;
- identidade de documento, tempo de vida de sobreposição e verificações de versão são preservados;
- diagnósticos importados e limpeza de resultados obsoletos estão cobertos;
- cada capacidade anunciada tem um manipulador real e teste;
- mensagens localizadas têm cobertura e marcadores de posição inalterados;
- classificação de conclusão e `sortText` do LSP concordam, enquanto `preselect` nunca é forçado para correspondências empatadas ou fracas;
- o texto de hover de tipos integrados tem chaves de catálogo em todas as localidades, enquanto seu identificador de tipo, definição ausente e recusa de renomeação permanecem invariantes;
- legendas de tokens semânticos e intervalos de recuperação léxica estão documentados e testados;
- tokens de protocolo, identificadores, caminhos e fragmentos de código-fonte permanecem exatos; e
- as páginas correspondentes de Tooling e LSP voltadas ao usuário descrevem o contrato.

## Cobertura de depuração e DAP

Os testes de depuração devem cobrir carregamento de código-fonte e de arquivos, sobreposições, pontos de interrupção condicionais, motivos de parada na entrada e em passos, saída padrão versus saída de erro e a independência entre sucesso e código de saída do script. Eles também devem cobrir variáveis locais, filhos, avaliação de expressões, escritas em locais/filhos, limites de profundidade de chamada, snapshots de política de JIT e a regra de que a anexação de um depurador seleciona `Vm`.

Os testes de pontos de interrupção devem cobrir locais de pausa em declarações/inicializadores multilinha, mapas de linha do pré-processador, falhas inativas e fora do intervalo, importações que compartilham o mesmo nome base e ausência de custo de orçamento de instruções para marcadores de pausa do compilador.

Os testes do adaptador DAP devem validar o ciclo de vida de initialize, launch/attach, breakpoint, configuration-done, stopped, output, exited, terminated e disconnect. Métodos de requisição que só são válidos a partir de um callback stopped devem ser testados a partir desse callback. Durante uma execução local, um disconnect retoma a execução se ela estiver pausada. Quando a execução termina, `ConfigurationDone` limpa a sessão antes de retornar. Ponteiros de vinculação ativa e dados de catálogo serializados exigem testes separados em processo e fora de processo. Eles também devem cobrir pontos de interrupção pendentes pré-lançamento, IDs DAP estáveis, linhas verificadas realocadas, mensagens localizadas de não verificado e eventos `breakpoint` pós-carregamento com `reason: "changed"`.

Novos adaptadores de protocolo devem consumir `VeroScriptDebugSession` e `VeroScriptDapAdapter` em vez de duplicar compilação, inspeção da VM, resolução de pontos de interrupção ou lógica de tempo de vida de valores. Os testes de transporte devem verificar separadamente JSON/enquadramento e não devem alterar o contrato em processo no formato DAP. A cobertura TCP exercita adicionalmente vinculação IPv4, `Port == 0` e `OnListening`, `MaxSessions` sequencial, mapeamento de encerramento limpo e comportamento de desconexão do cliente. A cobertura de requisições DAP inclui metadados de inicialização, seleção de localidade, argumentos de script, raízes da biblioteca padrão, diretório de trabalho, ambiente com escopo, entrada inicial e validação de limites de coleção.

<!-- docs-navigation -->

---

[Documentação de desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/testing-and-extension.md) · [de-DE](../de-DE/testing-and-extension.md) · [es-ES](../es-ES/testing-and-extension.md) · [fr-FR](../fr-FR/testing-and-extension.md) · [it-IT](../it-IT/testing-and-extension.md) · [ja-JP](../ja-JP/testing-and-extension.md) · [ko-KR](../ko-KR/testing-and-extension.md) · [pt-BR](testing-and-extension.md) · [ru-RU](../ru-RU/testing-and-extension.md) · [zh-CN](../zh-CN/testing-and-extension.md) · [zh-TW](../zh-TW/testing-and-extension.md)
