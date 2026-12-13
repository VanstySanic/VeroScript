# Documentação técnica do núcleo do VeroScript

[Backends de VM substituíveis](vm-backends.md)

Este diretório documenta o núcleo da linguagem e sua implementação nativa. Ele se destina a mantenedores e autores de módulos. Não é um tutorial da linguagem nem um manual de usuário do runtime. Os cabeçalhos públicos e os testes definem o contrato suportado; este documento registra a arquitetura e as regras que devem permanecer visíveis quando a implementação muda.

## Pipeline

O núcleo é proprietário do front-end da linguagem, AST, diagnósticos, carregador de módulos, pré-processador, compilador semântico, bytecode, VM, geração de código, JIT, pacotes, reflexão, vinculações de host, serialização externa, concorrência, depuração, recarregamento a quente (*hot reload*) e seleção de locale. O pipeline normal é:

1. Resolver arquivos de código-fonte, sobreposições (*overlays*), importações e entradas de pacote.
2. Tokenizar e pré-processar preservando as localizações de código-fonte.
3. Analisar sintaticamente declarações, expressões, instruções, tipos e metadados no modelo público de AST.
4. Executar análise semântica, resolução de tipos, tratamento de sobrecargas e genéricos, verificações de propriedade/tempo de vida e verificações de visibilidade de módulos.
5. Emitir bytecode e metadados de depuração e, em seguida, vincular as informações de pacote/módulo.
6. Executar por meio da VM ou de um backend JIT selecionado por política.

Uma falha em qualquer estágio deve preservar diagnósticos estruturados e localizações de código-fonte; não deve produzir silenciosamente um programa diferente.

## Invariantes de runtime

`VeroScriptVm`, `FValue`, handles de objeto/contêiner, valores de função, valores de host e referências formam um único modelo de propriedade. Destruição, referências, eventos de mutação, serialização externa e chamáveis retidos devem preservar a identidade e o tempo de vida dos objetos. Um callback de mutação de contêiner observa uma mutação concluída; uma exceção lançada pelo callback não reverte a mutação.

Variáveis globais de script e campos estáticos de classe são isolados por worker nativo. Canais são o recurso explícito sincronizado entre workers. Registros de tarefas e IDs de tarefas são locais ao worker. Restrições de thread criadora em sessões e chamáveis retidos fazem parte do contrato de embarque.

## Backends de execução

Consulte [Arquitetura do núcleo e pipeline de compilação — Seleção de backend](architecture-and-pipeline.md#core-vm-ownership).

## Limites públicos e privados

`Public/` é a superfície de inclusão nativa suportada. `Private/` contém detalhes de implementação do compilador, analisador sintático, VM e JIT. Consumidores externos e adaptadores de linguagem devem usar cabeçalhos públicos. Um pequeno conjunto de alvos de embarque, ferramentas e implementação AOT na árvore de código-fonte recebe caminhos de inclusão privados explicitamente do CMake; essas são dependências amigas revisadas, não uma API instalada ou suportada, e a lista de permissões não deve crescer casualmente.

O SDK nativo em C++ é um contrato de biblioteca estática correspondente à compilação: os consumidores recompilam com exatamente os mesmos cabeçalhos, biblioteca, arquitetura, runtime e identidade de compilação. A compatibilidade de layout binário C++ entre compilações não é prometida. A ABI de processo estável é a superfície C11 `VeroScriptInterop`. Alterações em layouts C++ públicos, valores de enum, formatos de bytecode, registros de vinculação de host, identificadores de diagnóstico ou metadados de pacote ainda exigem revisão de compatibilidade.

## Localização e assets

O núcleo carrega catálogos de runtime e de ferramentas a partir da raiz compartilhada de assets de localização e usa nomes de diretório BCP 47 canônicos. A descoberta de locales é baseada em diretórios e catálogos; o número de locales não é uma constante de tempo de compilação. Identificadores de código-fonte, IDs de diagnóstico, chaves JSON, nomes de API, caminhos, valores de versão e amostras de código são tokens técnicos e não são localizados.

## Sessão, pacotes e vinculações de host

A superfície pública de sessão separa carregar código-fonte/arquivos/pacotes, compilar sem confirmar, confirmar um módulo compilado, executar, limpar e recarregar. O recarregamento baseado em arquivo preserva o caminho de origem de recarregamento; sobreposições de código-fonte não criam um caminho de recarregamento. O carregamento de pacotes valida o formato de aplicação/biblioteca antes que ele se torne o módulo carregado. O recarregamento a quente é opcional e preserva o estado que a implementação marca explicitamente como recarregável; um recarregamento que falhar restaura o estado de reversão pendente em vez de substituir o módulo funcional por um resultado parcial.

O registro de vinculações de host é preparado por meio do catálogo: funções nativas, tipos de host, templates e instanciações de tipos genéricos de host, membros, operadores, callbacks de clonagem, tipos herdáveis, enums com escopo e fábricas de subclasse são validados antes do uso. A reflexão enumera tipos carregados, campos, métodos de instância, funções livres, globais, enums e interfaces sem expor estruturas privadas do compilador.

O carregador de módulos também é um limite público de integração. Caminhos de importação, importações implícitas, raízes de busca da biblioteca padrão, sobreposições de código-fonte, definições `-D`, macros predefinidas, nomes de tipos de host, política de importação circular e política de acesso em todo o projeto são entradas explícitas. Configurações normalizadas do pré-processador contribuem para a impressão digital (*fingerprint*) do código-fonte. Adicionar uma raiz de biblioteca padrão pode mesclar uma árvore `localization/` irmã, para que uma biblioteca padrão empacotada e seus diagnósticos permaneçam uma única unidade de recurso em vez de dois caminhos não relacionados.

Os metadados de bytecode são mais do que instruções executáveis. O formato de módulo retém interfaces, enums com escopo, metadados de declaração, sinalizadores de parâmetro por referência, esquemas de captura de closure, regiões de exceção, intervalos de inicializadores globais, propriedade de pacote, declarações exportadas e módulos de template incorporados. Esses registros dão suporte à reflexão, recarregamento a quente, carregamento de pacotes sem código-fonte e ferramentas; uma otimização de geração de código não deve descartá-los quando o comportamento correspondente for observável.

## Páginas detalhadas

- [Arquitetura do núcleo e pipeline de compilação](architecture-and-pipeline.md)
- [Execução, estado e pacotes do núcleo](execution-and-state.md)
- [JIT e concorrência do núcleo](jit-and-concurrency.md)
- [Build e assets de runtime do núcleo](build-and-assets.md)

## Governança de execução e observabilidade do JIT

A VM expõe governança cooperativa de execução por meio de `FExecutionLimits`, `FExecutionControl` e `FScriptCapabilities`. Limites de instruções e de tempo real usam zero para execução ilimitada. O cancelamento é cooperativo: `RequestCancel` marca o objeto de controle compartilhado, mas não pode encerrar à força um callback nativo ou gerenciado que já esteja executando na thread do host.

A política de capacidades controla efeitos colaterais da biblioteca padrão, como operações de arquivo, ambiente, console e tarefas. Uma restrição ativa deve ser imposta pela VM em vez de ser contornada por código JIT. O backend solicitado é `Vm`, `Mixed` ou `Jit`; anexação de depurador, intervalos de inicialização retidos, limpeza limitada e governança de execução que exijam imposição pelo interpretador selecionam o caminho efetivo da VM.

A política de JIT e `FJitStats` são contratos públicos de observabilidade. As estatísticas distinguem atividade de compilação, cache, despacho, fallback/falha, orçamento, tipo de entrada e caminho rápido (*fast-path*). Uma compilação não suportada é uma decisão normal de fallback, não um diagnóstico de linguagem, a menos que a própria execução falhe.

## Atualizações do modelo do compilador

O modelo do analisador sintático/compilador agora preserva modificadores de tipo estático e membros de dados estáticos como globais de suporte pertencentes ao módulo. O acesso estático resolve através da hierarquia de tipos declarante e interfaces, enquanto instanciações genéricas recebem seu próprio armazenamento estático substituído. Restrições de tipo estático são regras semânticas impostas pelo compilador, não uma convenção do emissor.

A AST também retém metadados de captura de lambda, parâmetros de tipo genérico e restrições, aliases, anotações de declaração e intervalos de código-fonte necessários para diagnósticos e ferramentas. Qualquer caminho de rebaixamento (*lowering*) que consuma a AST deve preservar essas identidades e localizações de código-fonte; formas de captura ou genéricas não suportadas devem falhar explicitamente em vez de serem aproximadas.

## Fonte da verdade

Use `Public/`, a árvore de responsabilidades correspondente em `Private/`, o alvo CMake do núcleo, testes focados de runtime/compilador/VM/JIT e os assets implantados de biblioteca padrão e localização. Atualize este documento a cada alteração no comportamento semântico, política de execução, propriedade, ABI pública, formato de bytecode/pacote, diagnósticos ou carregamento de assets de runtime.

- [Recursos de localização e implantação](localization-and-resources.md)

- [Contrato de implementação de memória gerenciada](memory-runtime.md)

- [Processamento de compilação e metadados de código-fonte](compile-processing.md)
- [Extensões de compilação de script](script-compile-extensions.md)

- [Contrato de runtime de i18n de aplicações](i18n-runtime.md)

- [Ambientes de módulos e extensões nativas](module-environments.md)

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
