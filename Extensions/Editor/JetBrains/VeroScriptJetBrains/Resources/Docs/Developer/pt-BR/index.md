# Documentação do desenvolvedor — JetBrains

Responsabilidades compartilhadas entre editor/nativo e manutenção localizada são mantidas em [Integração comum com editores](../../../../../../../../Resources/Docs/Developer/pt-BR/editors.md).

Use `VeroScriptBundle` / `DynamicBundle` com recursos `.properties` localizados. Valide placeholders `MessageFormat` e apóstrofos com escape, incluindo substituição real de argumentos quando a execução for permitida.

Use JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 e IntelliJ Platform plugin 2.19.0. Compile contra Rider 2026.1.2 para a integração opcional de preenchimento automático do Rider. Tanto o IntelliJ IDEA quanto o Rider usam o mesmo arquivo compactado, com build mínimo `261.24374.151` e ramo superior `262.*`. Defina `VEROSCRIPT_TEST_RUNTIME` para as ferramentas extraídas atuais em testes nativos; quando não definido, os testes são explicitamente ignorados. O opcional `VEROSCRIPT_TEST_JIT_BACKEND` habilita testes reais de seleção de módulo. Verificações de estrutura do SDK e um ZIP empacotado não substituem a aceitação de UI do Rider.

```sh
./gradlew test verifyPluginProjectConfiguration verifyPluginStructure buildPlugin
./gradlew verifyPlugin
```

`gradlew.bat` (Windows) · `bash ./gradlew` (Linux) · `-PlocalIdePath=/absolute/path/to/Rider`

[Padrões](../../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

Regressões nativas cobrem preenchimento automático de namespace/membros `std::memory`, grafia de origem, hover, diagnósticos e delta de tokens semânticos inalterado. Testes DAP usam o transporte LSP4J do plugin para expandir buffers/views e watches, rejeitar gravações em campos de inspeção e verificar preservação de identidade com invalidação de referência após passo a passo. Números de metadados permanecem strings de protocolo; `variablesReference` é um identificador opaco, não um endereço de memória.

Para variáveis com contagem de filhos, solicite páginas DAP limitadas e encerre a expansão em uma resposta curta. Sem contagem, busque um snapshot completo e pagine localmente; uma resposta de 100 itens por si só não comprova suporte a paginação. Proteja tanto respostas assíncronas quanto callbacks de páginas em cache com a geração de pausa atual e o tempo de vida do nó. Testes de regressão cobrem listas vazias, 99/100/101/250 filhos, respostas curtas, snapshots retomados e um array real de 100 elementos do Runtime.

Tooltips passivos do depurador rastreiam apenas editores no projeto da sessão. Falhas de continue, step e pause aplicam-se apenas à geração do comando; falhas expiradas não afetam paradas mais recentes. Uma falha de pausa atual é relatada sem desconectar, enquanto perda de transporte ainda encerra a sessão de forma independente. Fixtures de protocolo e popup cobrem esses limites, incluindo ambas as ordens de chegada de uma resposta de falha de pausa e uma notificação de parada.

Regressões de aliases exportados cobrem `export using` e `export typedef` por meio de uma fachada de código-fonte, incluindo preenchimento automático, exclusão de aliases privados, hover e navegação para definição. CLI Run/Check também exercitam uma fachada que importa um `.vslib` compilado pelo mesmo Runtime. Esses são testes nativos de protocolo/processo, não aceitação de UI do Rider.

O analisador léxico local segue a palavra-chave `constexpr` do core. Variáveis DAP cujo `presentationHint.attributes` contém `readOnly` não oferecem modificador; outros atributos de apresentação não alteram a capacidade de gravação, e os recursos do host/domínio continuam governando a edição. Casos de regressão cobrem limites de palavras-chave e filhos de variáveis somente leitura, graváveis e anotados de outras formas.

## Extensões de compilação e fontes geradas

Os valores `column` de quadros `stackTrace` do DAP já usam UTF-16 com base 1, incluindo arquivos locais, snapshots com `sourceReference` positivo e domínios ativos. Quando o texto da linha do editor está disponível, o cliente apenas muda a base para zero, limita a posição àquela linha e evita dividir pares substitutos; não deve converter a partir de bytes UTF-8 novamente. Casos de regressão de coordenadas e controlador cobrem texto CJK, caracteres suplementares e CRLF.

Referências de fonte de depuração são resolvidas de forma assíncrona antes de apresentar quadros de pilha iniciais ou paginados. Armazene arquivos imutáveis somente leitura em cache por referência positiva dentro de uma conexão, inclusive quando um caminho local também é fornecido. Mantenha snapshots fora das operações de projeto e do LSP. Falhas de fonte preservam a parada; verificações de geração rejeitam paradas atrasadas e o descarte libera o cache. Regressões nativas cobrem importações de compilador de origem, preenchimento/hover/navegação gerados e entrada passo a passo em corpos gerados, além de macros públicas importadas. Ferramentas autônomas descobrem importações de compilador de origem; registros nativos de processamento e `ModuleEnvironment` são opções da API do host, não configurações JSON de inicialização do LSP. Solicitações de fonte com falha são removidas do cache para que carregamentos posteriores da pilha possam tentar novamente; referências duplicadas dentro de uma mesma página de pilha são buscadas uma única vez.

O plugin inicia um LSP autônomo com as raízes de projeto do Rider. Para alvos de navegação `veroscript-module:` negociados, ele solicita `veroscript/moduleSource` com a URI original na conexão proprietária. O cliente valida o snapshot antes de exibir um arquivo somente leitura e o exclui da sincronização de documentos. Alvos expirados exigem navegar novamente.

A correspondência de anotações permanece em Tooling/Core; o cliente preserva a grafia de origem e os rótulos do servidor. Regressões nativas cobrem a alteração da política `caseSensitive` de uma definição de catálogo sem reiniciar, anotações de compilador com maiúsculas/minúsculas mistas em LSP/DAP, preenchimento de `matches_name`/`case_sensitive` e rótulos de parâmetros de chamáveis. Uma fixture de protocolo de domínio também cobre um evento de parada que chega antes da resposta de anexação, incluindo disponibilidade de recursos e retomada subsequente.

## Apresentação do editor

O analisador léxico bruto do editor segue a continuação de comentário de linha do pré-processador usando limites imediatos de barra invertida-LF/CRLF; espaços horizontais à direita não continuam uma linha. Testes de regressão cobrem reinicialização de token, intervalos truncados, contagens lineares de leitura de caracteres, destaque GUI embutido e Enter em bloco vazio após comentários e diretivas concluídas. Regressões nativas de LSP cobrem cadeias aninhadas de chamáveis, genéricos, aliases, array/map e receptor implícito, incluindo sombreamento privado. Regressões DAP preservam inspeção somente leitura de variantes e filhos de watch enquanto mantêm variáveis locais não relacionadas editáveis.

O alvo de documentação usa o transporte LSP público de forma assíncrona, adapta apenas títulos Markdown reconhecidos e mantém assinaturas e descrições do servidor. O alvo de hover nativo é desativado para este descritor para evitar alvos duplicados. Carimbos de documento, validade de arquivo e estado do cliente rejeitam resultados obsoletos; o cancelamento é propagado. O renderizador Markdown da IDE fornece blocos de código com tema. Popups de valores de depuração permanecem separados. Apenas metadados localizados reconhecidos de tipos integrados anexados a categorias nativas de tipo são mesclados em todas as seções de resultado do servidor; aliases de origem e exemplos em blocos cercados mantêm seu conteúdo.

O delegado de Enter executa uma única substituição dentro do comando da IDE, preservando desfazer e usando a indentação do projeto. Verificações léxicas excluem comentários e strings; diretivas, cabeçalhos continuados, seleções, múltiplos cursores e análise além do primeiro 1 MiB, incluindo o sufixo da linha atual, recorrem ao Enter comum. A preferência de chaves do projeto não reinicia o LSP. Formatação completa/de intervalo e diagnósticos permanecem sob responsabilidade do servidor. Testes cobrem renderização, invalidação assíncrona de resultados, posicionamento do cursor, desfazer e diagnósticos nativos de funções incompletas a completas. A aceitação de UI do Rider permanece uma etapa separada.

## Configuração de contexto

Produtores de contexto aceitam arquivos locais salvos e normalizam seu modelo herdado
para Run/Check. Eles limpam campos exclusivos de anexação e, para Check, argumentos de script,
entrada e caminhos JIT, mantendo configurações compatíveis de diretório de trabalho/ambiente/compilador.
Check sempre passa `--backend=vm` sem alterar a preferência salva do backend de Run.
A validação de configuração propaga o cancelamento da IDE inalterado em vez de
exibi-lo como erro de configuração.

<a id="rider-platform-sdk"></a>

Quando `localIdePath` está ausente, ambos os projetos Rider resolvem o arquivo compactado SDK multi-SO com `rider(platformVersion) { useInstaller = false }`; um instalador de plataforma não é o SDK de desenvolvimento. `-PlocalIdePath=<directory>` seleciona uma IDE local existente em vez disso. Mantenha os requisitos fixados de Rider/ramo de build, dependência de plugin e JDK acima e qualifique cada SO alvo separadamente.

## Protocolo de host preparado

Os modos de configuração adicionais `preparedLaunch` e `preparedProgramAttach` preservam os valores e padrões legados de `run`/`check`/`attach`. Ambos usam propriedade de host TCP. Depois que initialize retorna explicitamente o recurso booleano correspondente, envie apenas `launchMode: "prepared"` ou `attachMode: "program"`, além dos valores exatos `ownerId` e `programId`. Não herde semântica do projeto, não resolva ferramentas locais nem salve documentos para esses alvos. Um recurso preparado ausente/falso/não booleano ou diferente rejeita a operação antes de qualquer solicitação ao alvo. Nenhum fallback para carregamento comum é permitido.

Analise os metadados nativos para ambas as respostas do alvo. `veroscriptHostId` deve corresponder ao proprietário solicitado, `veroscriptProgramId` deve corresponder ao programa, e um ID de domínio não vazio é obrigatório. Preserve revisões opacas. Operações controladas por recursos, paradas antecipadas, cancelamento e encerramento seguem sessões de domínio; a desconexão usa `terminateDebuggee=false` por padrão. Registre `veroscriptCoroutine` uma vez, consumindo notificações de atividade sem alterar a geração de pausa nem a seleção de quadros. Regressões de protocolo cobrem a matriz de recursos, falhas de identidade, argumentos restritos, cancelamento e comportamento legado. Fixtures brutas de protocolo não executam uma VM. Qualifique o plugin distribuído e o Runtime real separadamente; altere a linha de base de Runtime verificada apenas depois que o candidato formal correspondente for aprovado.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
