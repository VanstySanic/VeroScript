# Documentação técnica de C++ do VeroScript

Este diretório documenta os módulos C++ como material de desenvolvedor vinculado ao código-fonte. Ele
descreve contratos implementados pelos cabeçalhos públicos, alvos CMake,
testes e artefatos gerados. Ele não é um guia do usuário e não deve reformular
nomes de API, opções de linha de comando, chaves JSON, diagnósticos ou exemplos de código em forma
traduzida.

## Propriedade dos módulos

O grupo C++ contém cinco módulos:

- `VeroScriptCpp` é a superfície de alto nível de incorporação e sessão C++ sobre o
  núcleo da linguagem.
- `VeroScriptCppAot` emite um programa VeroScript verificado pela compilação como um pacote de
  código-fonte C++. O pacote mantém uma única unidade de tradução para que a instanciação de
  templates, a vinculação interna e a ordem de inicialização permaneçam explícitas.
- `VeroScriptCppFrontend` analisa o subconjunto C++17 suportado na AST estável
  consumida pelas ferramentas de código-fonte.
- `VeroScriptCppBindGen` converte declarações C++ representáveis em um
  Binding Catalog. O catálogo são metadados; ele não é um thunk de invocação
  nativa.
- `VeroScriptCppTranspiler` rebaixa o subconjunto C++17 suportado que preserva semântica
  para código-fonte VeroScript e valida a saída gerada com o compilador
  real.

O núcleo neutro em linguagem é `VeroScript/`. Os módulos C++ podem depender do
núcleo, mas o núcleo não deve depender de ferramentas C++. O frontend é compartilhado por
BindGen e Transpiler; esses consumidores aplicam políticas semânticas diferentes após a
análise.

## Fronteira semântica

As ferramentas C++ aceitam intencionalmente um subconjunto delimitado em vez de fingir que
são um compilador C++ geral. Construções não suportadas de propriedade, vinculação, ponteiro,
template, pré-processador e fluxo de controle devem produzir diagnósticos. Uma alteração
que aproxime silenciosamente uma dessas construções é uma regressão de ABI ou de correção de
código-fonte.

O frontend preserva nomes qualificados, aliases, atributos, intervalos de
declaração, construtores, destrutores, declarações `friend`, templates de parâmetros de tipo
e definições fora da classe no mesmo arquivo quando a AST puder representá-los.
O BindGen pode preservar metadados estruturados que o Transpiler deve rejeitar quando
o VeroScript não tiver construção de código-fonte equivalente. Essas são políticas separadas e
não devem ser mescladas por conveniência.

## Regras de saída e transação

Ferramentas de múltiplas entradas analisam e mesclam o conjunto completo de entradas antes de substituir
qualquer saída. Catálogos, referências de API, mapas de código-fonte e manifestos devem ser substituídos
atomicamente como um único resultado lógico. Nomes base duplicados recebem desambiguação determinística
derivada do caminho. Uma falha de análise, mesclagem, validação ou compilação final do
VeroScript não deve deixar uma árvore de saída parcial.

Referências de API geradas são artefatos de documentação. Elas nunca devem ser
compiladas como código-fonte de implementação, e o Binding Catalog JSON permanece a
entrada legível por máquina para ferramentas de compilador e IDE.

## Concorrência e contratos de host

Hosts de incorporação e AOT devem manter o estado de callback vivo durante toda a execução e
devem sincronizar o estado que puder ser alcançado por threads worker. Variáveis globais de script
e campos estáticos de classe são isolados por worker nativo; `channel<T>` é o
recurso explícito sincronizado entre workers. Callbacks nativos, interceptadores,
observadores de mutação e símbolos alcançáveis de host AOT podem ser executados concorrentemente.

## Contrato de engine e sessão

`VeroScriptEngine` fornece pontos de entrada sem estado `CheckSource`, `CheckFile`, `RunSource`
e `RunFile`. Verificações e execuções de arquivo podem usar um cache de bytecode;
rótulos de código-fonte, fluxos de entrada/saída/erro, política de importação circular e
política de acesso em todo o projeto são entradas explícitas.

`VeroScriptSession` é a superfície com estado. Configuração, fluxos de entrada,
registro nativo/de host, carregamento, compilação, efetivação, recarga, limpeza
e operações que alteram a execução são rejeitados enquanto uma execução estiver em andamento.
`LoadFile` estabelece o caminho de recarga baseado em arquivo; módulos somente de código-fonte não podem
ser recarregados por caminho. `Reload`, `ReloadCompiledModule` e `ReloadPackage` preparam
e validam uma substituição antes de efetivá-la. O tipo de pacote e o formato do ponto de entrada
devem corresponder, e um pacote de recarga também deve corresponder ao tipo de módulo carregado.

`Run(ERunMode::Eval)` executa a inicialização do módulo sem chamar `main`.
Globais entre chamadas persistem apenas com `SetHotReloadEnabled(true)`;
`Clear()` remove o estado carregado, as estatísticas JIT da última invocação e o código JIT
reutilizável da sessão. `SetJitPolicy` aplica-se à execução subsequente. Invocações elegíveis de sessão podem reutilizar código compilado em VMs novas, enquanto
`SetJitCacheLimits` e `GetJitCacheStats` expõem recursos retidos limitados e
compilação cumulativa para a geração/configuração atual. Chamadas de host, interceptadores de instância,
callbacks de mutação, acesso a campos/globais, construção de objetos, retenção/invocação
de chamáveis, serialização externa e reflexão são operações de sessão separadas
e devem manter suas regras documentadas de ociosidade e tempo de vida.

## Saídas públicas de AOT C++ e ferramentas

A API AOT retorna uma única string `.cpp` gerada ou um
`FCppAotSourceBundle` contendo arquivos-fonte relativos e um manifesto. O BindGen
retorna um catálogo mesclado, referências de API opcionais e manifestos de projeto.
O Transpiler retorna código-fonte gerado e mapas de código-fonte, enquanto o modo de projeto
retorna adicionalmente um registro de arquivo por entrada e um manifesto. O gravador de saída compartilhado
é atômico; arquivos de saída não são substituídos após uma falha de análise, mesclagem,
rebaixamento, validação ou colisão de caminhos.

A AST do frontend registra intervalos de código-fonte, atributos de declaração, aliases,
templates, vinculação C, qualificadores de armazenamento/semânticos, corpos e definições fora da
classe. `FTypeMapOptions` controla explicitamente ponteiros brutos de host, referências rvalue,
tipos de host conhecidos, tipos enum conhecidos, parâmetros de tipo conhecidos e
aliases conhecidos.

## Páginas detalhadas

- [Arquitetura do grupo C++](architecture.md)
- [Incorporação e sessão C++](session.md)
- [Frontend C++, BindGen e Transpiler](frontend-and-tools.md)
- [Emissor AOT C++](aot.md)
- [Contrato de compilação e testes em C++](build-and-tests.md)

## Governança de execução e observabilidade da sessão

`VeroScriptSession` expõe `SetExecutionLimits`, `SetExecutionControl`,
`RequestCancel` e `SetCapabilities`, além do `EExecutionBackend` solicitado.
Os limites usam zero para campos ilimitados, o cancelamento é cooperativo
e as restrições de capacidade são impostas pelo caminho da VM para que o código JIT
não possa contorná-las. `SetJitPolicy` e `GetLastJitStats` expõem o
contrato de compilação adaptativa sem transformar estatísticas em um valor de versão.
A reutilização de invocações elegíveis segue a geração e a configuração de execução atuais.

A superfície de chamada da sessão inclui chamadas de função livre e de instância, invocação de
construtor, acesso a campos/globais, retenção/invocação de chamáveis, enumeração de reflexão,
serialização externa e `CallMethodBypassingInterceptor`.
Esse desvio afeta apenas a entrada selecionada; chamadas aninhadas feitas pelo corpo ainda
seguem o despacho de interceptador. `RequestCancel` pode ser emitido enquanto uma execução estiver
ativa, mas o estado de callback do host continua sendo responsabilidade de sincronização do host.

## Fonte da verdade

Os cabeçalhos públicos em `Public/`, a implementação na árvore `Private*` de cada módulo,
o arquivo CMake do módulo e os testes focados são a fonte da verdade.
Este documento deve ser atualizado na mesma alteração que qualquer contrato público,
formato de saída, regra de subconjunto suportado, regra de propriedade ou garantia de
concorrência. Identificadores, caminhos, nomes de alvo, diagnósticos e valores de versão são
copiados exatamente do código-fonte e nunca são localizados.

## Reutilização JIT de sessão

A elegibilidade para reutilização de código da sessão, execução governada, limites de retenção e contabilização são mantidos em [Sessão C++](session.md#session-jit-cache).

## Cotas de bytes retidos

Zero em `MaxNativeBytes` ou `MaxRetainedPayloadBytes` não permite nenhum byte retido dessa categoria; esses limites de bytes diferem dos orçamentos de política em que zero significa ilimitado.

## Cancelamento e entrega ao host

Consulte [Incorporação e sessão C++ — Cancelamento e entrega ao host](session.md#session-control-and-streams).

Sessões que compartilham o mesmo token `FExecutionControl` compartilham seu estado de
cancelamento. Conclua os chamadores de cancelamento anteriores antes de `Reset()` e reutilização,
para que uma solicitação antiga não possa cancelar a próxima execução que reutiliza o token.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
