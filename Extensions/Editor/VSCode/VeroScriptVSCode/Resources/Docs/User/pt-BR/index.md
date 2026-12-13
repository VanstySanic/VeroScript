# VeroScript para VS Code

Em uma janela desktop confiável local do VS Code 1.148.0 sem pasta nem terminal abertos, **Run File** e **Check File** solicitam que você abra a pasta do script se o diretório de trabalho da tarefa diferir do seu diretório pessoal. Escolha **Open Script Folder**, reabra o script na nova janela e tente o comando novamente. Com um terminal já aberto, o VS Code decide se pode reutilizá-lo. Se o VS Code ainda recusar iniciar um novo terminal, abra a pasta do script e tente novamente. A anexação a domínio não usa terminal.

## Início rápido

Instale o VSIX local no VS Code desktop 1.106.0+. Extraia um Runtime correspondente para o extension host, execute **VeroScript: Select Runtime** e selecione a raiz contendo os três programas, `stdlib` e `localization`.

Quando o caminho do Runtime não está definido, a extensão usa a primeira instalação completa em PATH que informa a versão da extensão. Run, Check, LSP, Debug e o complemento GUI compartilham essa seleção. Um Runtime indisponível ou incompatível é relatado com seu caminho e versão detectada quando disponível. Use **Select Runtime** para escolher uma instalação correspondente; a configuração existente permanece em vigor até que a seleção seja bem-sucedida.

Salve um arquivo `.vs` e use **Run File**, **Check File** ou **Debug File**. Coloração básica e snippets funcionam sem Runtime. Sessões WSL/SSH/contêiner precisam de um Runtime dentro daquele host.

## Configurações do projeto

Um workspace confiável pode selecionar um servidor de linguagem stdio fornecido pelo host com `veroscript.lsp.executablePath`. O caminho do executável usa as regras de caminho compartilhadas abaixo. `veroscript.lsp.arguments` passa cada elemento do array como um argumento literal, incluindo espaços ou string vazia. Esse modo preserva os padrões de compilação do host para configurações que você deixar sem definir. Um caminho de executável vazio seleciona o servidor de linguagem do Runtime. Alterações no executável ou em seus argumentos reiniciam o servidor de linguagem. O servidor personalizado herda o ambiente do extension host e tem dez segundos para inicializar. Ao usar o servidor do Runtime, a extensão envia valores de timeout apenas para configurações definidas explicitamente por você. Um servidor personalizado recebe por padrão um orçamento de solicitação de 2000 ms e um orçamento de análise de 5000 ms, a menos que você os substitua.

Aceitar um preenchimento automático de namespace abre seus membros, incluindo namespaces aninhados, a menos que `editor.suggestOnTriggerCharacters` esteja desativado. O VeroScript define `editor.wordBasedSuggestions` como desativado por padrão; substitua-o nas configurações de `[veroscript]` para habilitar palavras textuais. Modelos integrados correspondem a prefixos digitados e usam verificações léxicas conservadoras: importações e pontos de entrada no escopo do arquivo, declarações em escopos de declaração suportados e loops em limites de instrução. Modelos são suprimidos em comentários, strings e expressões incompletas; snippets do usuário permanecem gerenciados pelo VS Code. Campos nativos de filtragem e ordenação são preservados, com o VS Code também correspondendo ao prefixo digitado.

Assinaturas no hover usam blocos de código VeroScript e separam sobrecargas, descrições e locais de definição. Detalhes resolvidos de preenchimento automático evitam assinaturas duplicadas e mantêm documentação, links e exemplos. As cores seguem o tema do VS Code; parâmetros ativos na ajuda de assinatura permanecem controlados pelo servidor nativo.

Configure `veroscript.importPaths`, `implicitImportPaths`, `defines`, `predefinedMacros` e `bindingCatalogPaths` nas configurações do VS Code. Caminhos relativos usam a raiz do workspace proprietário ou o diretório de origem. Configurações compartilhadas aceitam `workspaceFolder` e variáveis de ambiente; o `program` da tarefa também aceita o arquivo atual. Contextos de variáveis ausentes relatam erros.

Cada raiz, incluindo raízes aninhadas, detém um servidor de linguagem separado. Arquivos externos possuem contextos autônomos. Use **Show Output** para erros e **Restart Language Server** após substituir binários do Runtime.

Arquivos não salvos em diretórios configurados de import/stdlib e importações implícitas explícitas sincronizam-se com servidores referentes, com provedores do editor e diagnósticos pertencentes ao seu contexto original. O Runtime atualiza diagnósticos para o arquivo editado; um arquivo referente diferente atualiza seus diagnósticos quando reanalisado, por exemplo após editá-lo ou salvá-lo.

## Execução e depuração

Comandos de run/check oferecem salvar fontes abertas participantes antes de iniciar. Tarefas diretas obedecem a `task.saveBeforeRun`. Tarefas usam execução nativa de processo e retornam códigos de saída reais. Arrays e `env` da tarefa substituem valores herdados.

F5 inicia o DAP nativo da VM; use `stopOnEntry`, `args` e `input` conforme necessário. O Debug Console avalia expressões. Use Run File para execução sem depuração. A entrada padrão inicial é fornecida por meio de `input`; stdin interativa está disponível por meio de tarefas normais de execução.

A anexação no modo programa usa `program`, `host` e `port` para um host TCP DAP existente. Ela não exige Runtime local nem injeta configurações de inicialização, `cwd` ou `env`. Ela carrega um programa no host em vez de anexar a uma VM/PID em execução. Os caminhos devem ser válidos em ambos os lados. Pontos de interrupção de função/exceção/log/contagem de acertos, execução reversa, inlay hints e CodeLens não são suportados.

Use **VeroScript: Attach to Host** na Command Palette ou no menu Explorer de um arquivo `.vs`. Ele usa o script salvo selecionado/ativo ou oferece um seletor de arquivo e, em seguida, solicita endereço e porta (`127.0.0.1:4711` por padrão). Cancelar qualquer entrada não inicia sessão. Ele verifica fontes participantes não salvas e para na entrada. Informe endereços IPv6 sem colchetes. A geração de configuração por F5 e o preenchimento automático de `launch.json` também oferecem um modelo de anexação; salve uma configuração para arquivos de entrada fixos, argumentos ou opções explícitas de compilação.

Conecte-se a um endpoint TCP DAP compatível fornecido pela aplicação host. Use seus `bindingCatalogPaths`, importações, macros e versão da biblioteca padrão correspondentes para edição. Metadados de símbolos não tornam APIs do host executáveis em um Runtime local. Defina substituições explícitas de compilação em `launch.json` quando necessário e salve você mesmo dependências fora dos caminhos configurados de origem/importação. Endereços resolvem no extension host, incluindo sessões remotas. Use o depurador nativo para código nativo; este plugin depura scripts.

### Depuração de um programa de host preparado

Escolha **VeroScript: Launch Prepared Program** ou **VeroScript: Attach to Prepared Program** ao adicionar uma configuração a `launch.json`. Use `host`, `port`, `ownerId` e `programId` do endpoint DAP preparado. Copie ambos os IDs exatamente. Use `request: "launch"` com `launchMode: "prepared"` para iniciar a entrada preparada, ou `request: "attach"` com `attachMode: "program"` para depurar o programa selecionado.

O endpoint deve anunciar o recurso selecionado. Ele fornece o programa, entrada, argumentos, caminhos e configurações de execução. Essas configurações não precisam de Runtime local nem arquivo de entrada. Desconectar libera o depurador e deixa o programa do host sob controle do host.

### Anexação a domínio ativo

Use **VeroScript: Attach to Domain** ou o modelo de domínio de `launch.json`. Defina `request` como `attach` e `attachMode` como `domain`, com `host`/`port` e um `domainId` esperado opcional. Um `domainId` vazio/omitido usa o domínio do endpoint. Nenhum arquivo aberto ou Runtime local é obrigatório. Esse modo não salva, carrega nem reinicia scripts e rejeita `program`, substituições de compile/run e `debugServer`. Chamadas do host podem terminar e iniciar novamente em uma única conexão. Quando o host encerra a sessão de depuração, o plugin conclui a desconexão sem solicitar cancelamento do script.

O endpoint do host deve suportar anexação a domínio ativo; caso contrário, a conexão falha sem carregar um programa. O prazo inicial de conexão e inicialização é de 10 segundos. Verifique a identidade de host/domínio e as revisões de origem/vinculação na saída. As revisões são opacas: compare manualmente seus códigos-fonte e metadados de API, pois comparação automática e sincronização LSP não estão disponíveis. A desconexão deixa execução e cancelamento sob controle do host. A perda de conexão encerra a sessão de depuração sem reconexão automática. A anexação a domínio não pode assumir uma VM que já esteja executando código JIT.

Pausa, passo a passo, avaliação de expressões, pontos de interrupção condicionais e edição de variáveis dependem dos recursos suportados pelo host. Solicitações sem suporte relatam erro. Pontos de interrupção comuns permanecem disponíveis. Stop/disconnect encerra a conexão de depuração; solicite à aplicação host que cancele a execução do script quando necessário.

## Módulo JIT opcional

Runtime e backends JIT são distribuídos separadamente. `veroscript.run.jitBackendPath` fixa opcionalmente um arquivo ou diretório de biblioteca compatível para execuções normais. Deixá-lo vazio omite a substituição de caminho da CLI e herda a seleção do ambiente de módulos: uma escolha de backend não definida usa `auto` por padrão. Se o JIT estiver desativado ou não houver candidato automático utilizável, `mixed` usa VM e `jit` forçado falha antes da execução. Um `jitBackendPath` de tarefa substitui a configuração; vazio limpa-a. Caminhos relativos de módulo usam o diretório proprietário do workspace/origem, independentemente de `cwd`, e suportam variáveis de caminho de execução. Check, LSP e depuração local de VM não carregam esse módulo; launch/attach rejeitam `jitBackendPath`. Um domínio ativo usa a seleção de backend do seu host. Descoberta nativa de diretórios e verificações de ABI aplicam-se; `jitCapability` de LSP/DAP descreve o contrato de serviço do core, não um backend instalado.

## Tipos de memória e inspeção na depuração

Com um Runtime compatível, as ferramentas nativas fornecem preenchimento automático, hover e ajuda de assinatura para tipos `std::memory` e chamadas genéricas. A visualização Variables expande filhos de inspeção para buffers e views. Esses filhos são somente leitura e suas referências expiram após retomar ou avançar passo a passo. Metadados de memória do host são encaminhados inalterados; solicitações arbitrárias de leitura/gravação de memória e um editor de memória dedicado não são suportados.

## Ferramentas de linguagem atuais e fontes de módulo

Strings brutas `r"..."` podem abranger linhas; barras invertidas são literais e a primeira aspa seguinte fecha a string. Coloração e filtragem de modelos seguem essas regras sem Runtime. Alterações em bibliotecas `.vslib`, incluindo extensões em maiúsculas, são encaminhadas ao servidor de linguagem.

Quando o servidor anuncia um ambiente de módulo e seu método de fonte, a navegação abre documentos `veroscript-module:` como snapshots de código-fonte somente leitura. Caminhos nativos idênticos em workspaces diferentes permanecem separados. Se o servidor reiniciar ou seu snapshot de compilação mudar, navegue novamente a partir do arquivo de origem proprietário; visualizações antigas mantêm seu texto anterior. Essas visualizações fornecem exibição de código-fonte e coloração de sintaxe; elas não habilitam edição nem adicionam consultas de linguagem dentro do snapshot.

O servidor de linguagem do Runtime correspondente descobre o ambiente de pacotes instalado para cada script. Abra a pasta contendo `veroscript-project.json` e instale e habilite os pacotes declarados pelo projeto. Para analisar em relação a um ambiente selecionado explicitamente, defina `veroscript.lsp.environmentPath` para seu diretório. Alterações de pacotes atualizam a análise e o servidor de linguagem relata erros de pacote em **VeroScript: Show Output**. A análise lê o ambiente instalado e nunca instala pacotes. Processadores nativos específicos da aplicação e recursos de host DAP ainda dependem do host. `bindingCatalogPaths` fornece metadados adicionais de declaração.

Nomes de anotação seguem a definição do host ou a política `caseSensitive` do catálogo; apenas correspondência de nomes ASCII pode ignorar maiúsculas/minúsculas. O plugin preserva nomes canônicos e rótulos nativos de parâmetros de assinatura, enquanto nomes de argumentos permanecem sensíveis a maiúsculas e minúsculas. Atualizar um arquivo existente de `bindingCatalogPaths` recarrega seus metadados sem reiniciar o servidor. Organize Imports aplica as edições precisas do servidor e preserva comentários, strings brutas, ramos inativos e finais de linha existentes.

## Layout de chaves e hover de tipos

Dentro de uma declaração vazia ou bloco de controle, Enter move uma chave de abertura em linha para sua própria linha e indenta o cursor. Isso também funciona ao digitar `void a{}`. Chaves já em linhas separadas, comentários, strings e inicializadores ambíguos usam Enter comum. Indentação do VS Code, EOLs, desfazer e múltiplos cursores correspondentes são preservados; contextos mistos de cursor usam Enter comum. Sugestões, snippets e sugestões em linha mantêm suas vinculações de Enter. Desative `veroscript.bracesOnNewLine` para manter Enter comum em todo lugar. Esse comportamento local de edição não precisa de Runtime e não altera a política de formatação de documentos. O hover de tipos integrados combina a categoria localizada e o nome do tipo em um único título, preservando a descrição.

A opção vem ativada por padrão e pode ser alterada nas configurações de Usuário ou Workspace. Cabeçalhos continuados e linhas de inicializador de construtor usam Enter comum para preservar a indentação da declaração.

Arquivos VeroScript fornecem um ícone V compacto para temas claros e escuros nas abas e no Explorer. O tema de ícones de arquivo selecionado controla sua visibilidade e pode fornecer seu próprio ícone; a extensão não altera seu tema.

Tipos integrados primitivos e de contêiner (como `int` e `array`) usam o mesmo título compacto de tipo. A documentação de preenchimento automático renderiza descrições e metadados integrados como texto corrido; declarações reais mantêm blocos de código VeroScript. Aliases de origem, sobrecargas, links e exemplos são preservados.

Modelos integrados permanecem ocultos ao longo de diretivas de pré-processador e comentários de linha continuados com barra invertida, retomando após seu término. Comentários de linha continuados também mantêm a coloração de comentário e o comportamento comum de Enter.

Com ferramentas de linguagem compatíveis, o preenchimento automático no corpo de uma classe ou struct oferece implementações elegíveis de métodos virtuais herdados e membros de interface. Em um ponto de inserção em branco, `refactor.rewrite` oferece a ação de implementação correspondente. A extensão preserva assinaturas nativas, substituições genéricas, intervalos de inserção e corpos de snippet editáveis; o servidor filtra membros já implementados, finais e inacessíveis.

A navegação de reexportações também preserva alvos de dependência transitiva e abre a fonte de módulo somente leitura fornecida pelo servidor proprietário.

## Valores e edição de variáveis

Com um Runtime ou host compatível, o VS Code usa o `presentationHint.attributes` DAP de cada variável para exibir valores somente leitura, incluindo filhos imutáveis de inspeção de `variant`, payloads aninhados e resultados de watch. A extensão preserva essas dicas independentemente da capacidade de edição de variáveis da sessão. O depurador nativo impõe as gravações; uma dica omitida não é inferida pela extensão.

Tipos numéricos exatos como `std::bigint`, `std::rational` e `std::numeric::rounding_mode` mantêm seus nomes nativos nos resultados do serviço de linguagem. Valores do depurador permanecem strings nativas de exibição, sem conversão para números JavaScript. Use um Runtime correspondente e sua biblioteca padrão para as APIs disponíveis.

## Complemento GUI

Instale a [extensão VeroScript GUI](../../../../../VeroScriptGuiVSCode/Resources/Docs/User/pt-BR/index.md) opcional junto com esta extensão para edição de `.vswml`/`.vswcss` e tarefas nativas explícitas de check/compile/preview. Ela depende da API 1 de ferramentas desta extensão. Instale juntas compilações locais correspondentes. Runtime/provedores com suporte a GUI são separados; esta extensão continua gerenciando `.vs`, LSP e DAP.

Mantenha o diretório do Runtime extraído completo, incluindo o módulo interpretador `Vm/` distribuído e suas dependências. CLI, LSP e DAP usam a montagem padrão da VM do Runtime; selecionar `run.backend: "vm"` escolhe uma política de execução. Mova ou atualize juntos os arquivos correspondentes do Runtime e reinicie o servidor de linguagem.

Os comandos de run, check e debug detectam e solicitam salvar scripts de entrada modificados após expandir variáveis de caminho, independentemente do `languageId` atual do editor (`TOOL-05`).

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
