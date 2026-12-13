# VeroScript — JetBrains

## Instalação

Instale o ZIP do plugin em Settings → Plugins → Install Plugin from Disk. Use o mesmo ZIP para IntelliJ IDEA ou Rider de 2026.1.2 até o ramo 2026.2. A IDE deve fornecer suporte a LSP da IntelliJ Platform. Para edição, Run, Check e depuração local, extraia um Runtime correspondente e selecione sua raiz em Settings → Languages & Frameworks → VeroScript. A raiz contém `veroscript`, `veroscript-lsp`, `veroscript-dap`, `stdlib/` e `localization/`. O Runtime pessoal do projeto substitui o padrão do aplicativo; quando ambos estão vazios, a descoberta usa `PATH`. A coloração básica funciona sem Runtime. Reinicie o servidor de linguagem após substituir seus binários.

A descoberta automática ignora instalações mais antigas ou incompletas em `PATH` e usa o primeiro Runtime completo com a versão exigida. Um Runtime selecionado explicitamente permanece configurado. Se sua versão for incompatível, abra as configurações do VeroScript para escolher uma instalação correspondente.

Preserve o Runtime extraído completo, incluindo `Vm/` e suas bibliotecas nativas,
ao atualizá-lo ou movê-lo. As ferramentas fornecem a VM padrão sem configurações adicionais da IDE.

## Configurações

Opções semânticas do projeto aceitam um objeto JSON validado. Os campos suportados são `importPaths`, `implicitImportPaths`, `stdlibPath` ou `stdlibSearchPaths`, `bindingCatalogPaths`, `defines`, `predefinedMacros`, `allowCircularImports`, `allowProjectWideAccess`, `lspTraceAnalysis`, `lspRequestTimeoutMs`, `lspAnalysisTimeoutMs`, `maxCompletionItems`, `maxWorkspaceSymbolResults`, `maxReferenceResults`, `maxWorkspaceFiles` e `maxWorkspaceFileBytes`. Catálogos de vinculação descrevem símbolos; o host deve registrar callbacks executáveis. A semântica compartilhada é armazenada em `.idea/veroscript.xml`; caminhos de Runtime são pessoais. O idioma das ferramentas usa uma tag BCP 47; vazio segue o idioma da IDE. Os recursos de interface cobrem todos os idiomas da documentação.

## Edição

Quando um comentário `//` termina em barra invertida imediatamente antes de LF ou CRLF, a linha física seguinte continua sendo um comentário. O destaque local e o Enter em bloco vazio seguem a mesma regra, incluindo VS embutido em marcação GUI. Espaços ou tabulações após a barra invertida impedem a continuação.

O hover separa a categoria do símbolo do seu nome; tipos integrados primitivos e de contêiner têm um único título de categoria. Aliases de tipo definidos no código-fonte mantêm sua categoria e declaração. Assinaturas, sobrecargas, documentação, exemplos e locais de definição continuam vindo do Runtime e preservam seu conteúdo.

**Move opening braces of empty blocks to a new line on Enter** está habilitado por padrão nas configurações do VeroScript. Com o cursor dentro de uma declaração vazia ou bloco de controle na mesma linha, Enter move a chave de abertura para sua própria linha e posiciona o cursor em uma linha indentada dentro do bloco. Comentários, strings, seleções, múltiplos cursores e cabeçalhos ambíguos ou continuados usam Enter comum. Essa configuração não reinicia o LSP; formatação completa/de intervalo continua usando o estilo do servidor.

Diagnósticos permanecem resultados do Runtime. `void t(){}` é uma função completa válida; `void t` está incompleta e exige `()`. Diagnósticos de edição são mantidos e desaparecem quando o servidor aceita o código-fonte concluído.

Abra o projeto na sua IDE e selecione o Runtime correspondente. Seu servidor de linguagem descobre pacotes de projeto instalados, incluindo dependências GUI. A navegação para uma fonte de pacote virtual abre um snapshot somente leitura. Se o pacote mudar ou o servidor de linguagem reiniciar, navegue novamente a partir do código-fonte do projeto.

## Caminhos

Caminhos de projeto usam a raiz do projeto. O diretório de trabalho usa essa raiz; caminhos de programa, entrada e substituições de execução, incluindo JIT, usam o diretório de trabalho resolvido. Caminhos de projeto herdados mantêm sua base original. `$PROJECT_DIR$` sempre identifica a raiz do projeto. Opções de execução omitidas herdam as configurações do projeto; listas explícitas, incluindo listas vazias, substituem-nas na inicialização. Substituições de execução não alteram as configurações do LSP.

## Run e Check

Clique com o botão direito em um arquivo `.vs` salvo ou crie uma VeroScript Run Configuration. Qualquer código-fonte pode ser uma entrada, incluindo instruções de nível superior sem `main`. O modo `run` executa; `check` compila sem argumentos de programa; `attach` conecta usando Debug. Argumentos usam aspas padrão da IDE (`""` é um argumento vazio); ambiente é um objeto JSON de strings. Entrada normal é transmitida como bytes; entrada de depuração é texto UTF-8 preparado. Operações locais salvam documentos primeiro. Current File usa a configuração própria da barra de ferramentas do Rider; habilite `run.current.file.item.in.run.configurations.combobox` no Registry se estiver oculto.

Ações de contexto aceitam arquivos locais salvos e selecionam Run/Check independentemente de um
modelo de anexação. Check limpa argumentos de script, entrada e caminhos JIT herdados;
opções compatíveis de diretório de trabalho, ambiente e compilador permanecem.

Com a herança do ambiente pai desativada no Linux ou macOS, defina um `XDG_CACHE_HOME` ou `HOME` absoluto no ambiente da configuração se o Runtime precisar de um diretório de cache de pacotes.

## Depuração local e JIT

Run comum oferece `vm`, `mixed` e `jit`. O campo de arquivo/diretório JIT fixa opcionalmente um módulo compatível. Deixá-lo vazio omite a substituição de caminho da CLI e herda a seleção do ambiente de módulos: uma escolha de backend não definida usa `auto` por padrão. Se o JIT estiver desativado ou não houver candidato automático utilizável, `mixed` usa VM e `jit` forçado falha antes da execução. Check e Debug local não usam módulo JIT; attach exige um caminho de módulo vazio. Debug sempre usa VM. A pausa na entrada é `inherit`/`true`/`false`; profundidade 0 mantém os padrões. O orçamento de inicialização é de 1 a 3600 segundos, padrão 30. Debug suporta pontos de interrupção de linha/condicionais, pausa, passo a passo, pilha/escopos, variáveis paginadas, avaliação e atribuição. Quadros expiram ao retomar. O hover automático avalia apenas caminhos de nome; use avaliação explícita para outras expressões. Edições de pontos de interrupção no modo programa durante a execução aguardam a próxima pausa.

Variáveis são exibidas em lotes de no máximo 100 filhos. A expansão também funciona com hosts que fornecem listas completas sem contagem de filhos. Continuar a execução invalida páginas pendentes.

Variáveis marcadas como somente leitura pelo depurador não oferecem edição. A edição de outras variáveis continua dependendo dos recursos do host e do contexto de depuração.

## Anexação a programa

A anexação a programa conecta-se a um host TCP DAP, não a um PID arbitrário nem a uma VM já em execução. Inicie um host com `veroscript --debug --dap-port=4711 script.vs`; selecione attach/program, endereço e porta. Um programa vazio herda a entrada do host. Deixe diretório de trabalho, entrada e ambiente vazios; o host escolhe backend e profundidade. Apenas substituições semânticas explícitas são enviadas. Argumentos não vazios substituem; a opção de substituir vazio limpa os argumentos do host. Algumas listas semânticas vazias herdam os padrões do host e não podem limpá-los.

A anexação a programa e a domínio aparam espaços em branco ao redor do host e rejeitam espaços em branco internos ou caracteres de controle.

## Anexação a domínio

A anexação a domínio seleciona attach/domain e um ID de domínio esperado opcional. Nenhum Runtime local ou arquivo atual é obrigatório. Deixe as substituições de inicialização vazias: ambiente `{}`, entrada `inherit`, profundidade 0, backend `mixed` e herança do ambiente pai habilitada. O endpoint deve anunciar `veroscriptSupportsDomainAttach`; endpoints sem suporte falham sem carregar um programa. Essa conexão abrange chamadas sucessivas do host. Recursos do host governam pausa, passo a passo, avaliação, condições e atribuição. Identidade/revisões aparecem no console; revisões são opacas, sem comparação de código-fonte nem sincronização automática de LSP. Caminhos físicos de código-fonte devem ser acessíveis localmente; mapeamento de caminhos não é fornecido. Referências de fonte do adaptador são exibidas como snapshots somente leitura. O orçamento de conexão TCP é de 5 segundos e o de inicialização é de 10 segundos; a anexação a domínio usa o orçamento de inicialização. A desconexão envia `terminateDebuggee=false`; cancelamento e propriedade do processo permanecem com o host. A perda de conexão encerra a sessão sem reconexão.

## Solução de problemas

Use o status do serviço de linguagem, o console de depuração e os logs da IDE para diagnosticar falhas. Instale juntas ferramentas de Runtime correspondentes. Use um projeto local no IntelliJ IDEA ou Rider com ferramentas de Runtime correspondentes. Verificações de compatibilidade do plugin, testes nativos de transporte do Runtime e depuração de host de aplicação são verificações separadas. Desenvolvimento Remoto e inicialização do WSL a partir do Windows exigem validação separada.

```json
{"importPaths":["src"],"defines":["FEATURE=1"],"bindingCatalogPaths":["bindings/catalog.json"]}
```

[LSP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/lsp.md)

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md)

## Memória gerenciada

Com ferramentas de Runtime atuais correspondentes, o preenchimento automático, o hover e a coloração semântica de `std::memory` vêm do LSP. Em uma sessão de depuração pausada, expanda um buffer ou view em Variables ou Watches para inspecionar `[byte_length]`, `[object_id]` do buffer e endereços disponíveis. Entradas de inspeção são somente leitura; endereços são observações temporárias. O plugin não fornece leituras ou gravações arbitrárias de memória. Referências de variáveis expiram ao retomar; expanda novamente na parada atual.

[std::memory](../../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md)

## Extensões de compilação e fontes geradas

As ferramentas atuais suportam macros públicas (`#define_export`, `export import`) e extensões de compilação de origem (`import compiler "extension.vs";`). Use ferramentas CLI/LSP/DAP correspondentes e os mesmos caminhos de importação. Métodos gerados e módulos virtuais com um `sourceReference` DAP abrem como snapshots de depuração somente leitura. Esses snapshots não são fontes do projeto: Run, Check, pontos de interrupção e sincronização LSP são desativados para eles. Uma falha na recuperação de fonte é relatada sem encerrar a sessão pausada. Registros nativos de processamento do host e ambientes de módulo permanecem configuração do host; o plugin não os expõe como campos JSON semânticos adicionais.

## Depuração de host preparado

Selecione `preparedLaunch` ou `preparedProgramAttach` e use **Debug**. Informe o endereço/porta DAP do host e os valores exatos de `ownerId` e `programId` fornecidos pelo host. Esses IDs opacos são preservados, incluindo espaços ao redor. Nenhum Runtime local ou arquivo de código-fonte é obrigatório. Mantenha o modo de anexação `program`, o ID de domínio vazio e as substituições de execução nos padrões: programa, argumentos, diretório de trabalho, entrada e caminho JIT vazios; ambiente/semântica `{}`; entrada `inherit`, profundidade 0, backend `mixed` e herança do ambiente pai habilitada. O host escolhe código-fonte, entrada, importações, ambiente e configurações de execução.

O endpoint deve anunciar explicitamente o recurso booleano correspondente: `veroscriptSupportsPreparedLaunch: true` ou `veroscriptSupportsPreparedProgramAttach: true`. Outro recurso não autoriza a operação. Falta de suporte ou divergência de identidade falha sem recorrer ao carregamento comum de programa. Cancelamento e desconexão mantêm o host e o programa preparado (`terminateDebuggee=false`); a perda de conexão encerra a sessão da IDE sem reconexão. Recursos de operação do host e manipulação de fontes seguem a anexação a domínio. Notificações de atividade de corrotina não movem o quadro selecionado nem substituem eventos comuns de parada/continuação.

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
