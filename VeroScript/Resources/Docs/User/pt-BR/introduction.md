# Introdução ao VeroScript

VeroScript é uma linguagem de script multiplataforma projetada para uso embarcado. Ela utiliza uma sintaxe familiar no estilo C++, mas possui seu próprio sistema de tipos, sistema de módulos e runtime. Os arquivos de código-fonte usam a extensão `.vs`.

O Runtime Nativo e os SDKs têm como alvo Windows, Linux e macOS. Hosts de navegador e JavaScript usam o [SDK WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md); Android e iOS usam os [adaptadores móveis experimentais](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md). Os componentes disponíveis, backends de execução e pacotes dependem do alvo e da versão do produto; consulte [Instalação e distribuição](../../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md) e o guia do SDK relevante para os requisitos de implantação.

VeroScript é útil quando parte da lógica de uma aplicação deve ser desenvolvida, verificada, executada e recarregada de forma independente do programa host. Exemplos típicos incluem lógica de jogos, ferramentas de editor, tarefas de automação e extensões de aplicações.

VeroScript não é um subconjunto de C++, nem é um interpretador capaz de executar código-fonte C++ arbitrário. Sua sintaxe e seu modelo de objetos são influenciados por C++, mas a linguagem define sua própria semântica de tipos, modelo de memória e recursos de runtime.

## Modelo de execução

Um script geralmente segue este caminho do código-fonte até a execução:

```text
.vs source file
  -> preprocessing
  -> lexical and syntactic analysis
  -> semantic analysis and compilation
  -> bytecode
  -> execution by the VeroScript VM
```

O pré-processador oferece suporte a compilação condicional, macros semelhantes a objetos e semelhantes a funções, conversão em string (*stringification*), concatenação de tokens e inclusão de arquivos. O compilador realiza verificação de tipos, resolução de sobrecargas, instanciação de genéricos, verificações de herança e outras análises semânticas. Os módulos são organizados com `import` e `export`; o carregador de módulos resolve caminhos de módulo, importações implícitas, dependências de pacotes e ciclos de importação.

A execução regular é baseada na máquina virtual e usa o backend misto (`mixed`) por padrão. Em plataformas compatíveis, um backend de execução mais rápido pode ser usado e a VM permanece disponível como fallback. O VeroScript também pode gerar caches de bytecode para reduzir o trabalho de compilação em inicializações posteriores.

Consulte [Ferramenta de linha de comando — Seleção de backend](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md#cli-backend-policy).

O desempenho depende da carga de trabalho e do backend. Meça uma execução representativa no estilo release, mantenha a entrada e o backend fixos e permita o aquecimento normal antes de tirar conclusões. Caches de compilação reduzem o custo de compilação na inicialização; eles não alteram o custo do trabalho real do script.

## Escopo da linguagem

A tabela abaixo fornece uma visão geral rápida da linguagem. A sintaxe e as regras detalhadas pertencem à referência da linguagem correspondente.

| Área | Principais recursos |
| --- | --- |
| Valores primitivos | Inteiros, valores de ponto flutuante, booleanos, strings, strings largas (*wide strings*), enums e `nullptr` |
| Estruturas de dados | Arrays, mapas, conjuntos, filas, pilhas, deques, filas de prioridade e canais |
| Sistema de tipos | `struct`, `class`, `interface`, namespaces, aliases de tipo e controle de acesso |
| Orientação a objetos | Herança, interfaces, métodos virtuais, sobrescritas, membros estáticos, construtores e destrutores |
| Genéricos e sobrecargas | Tipos e funções genéricas, restrições `where`, `requires` e `concept`, parâmetros padrão de tipo/valor e sobrecarga de funções, métodos e operadores |
| Funções | Argumentos padrão, argumentos variádicos, parâmetros por referência, retornos por referência, aliases de referência, valores de função, lambdas e capturas por referência |
| Fluxo de controle | Condições, laços, `foreach`, `switch`, saltos, rótulos e instruções de retorno |
| Biblioteca padrão | Strings, caminhos, matemática, formatação, arquivos, entrada/saída e concorrência |

Use `struct` para dados com semântica de valor e `class` para dados com identidade e tempo de vida compartilhados. Interfaces, herança, despacho virtual e genéricos são os principais mecanismos para construir abstrações reutilizáveis em scripts.

## Executando um script

Use a ferramenta de linha de comando para executar um script diretamente:

```powershell
veroscript hello.vs
```

Os comandos comuns incluem:

```powershell
# Verificar sem executar
veroscript --check hello.vs

# Iniciar modo de depuração
veroscript --debug hello.vs

# Empacotar como aplicação executável
veroscript --emit-package app.vsapp hello.vs
```

Um script deve fornecer um ponto de entrada `main`. O ponto de entrada pode retornar `int` ou `void`. `int main` é recomendado porque seu valor de retorno se torna o código de saída do processo; `void main` continua suportado e é tratado como saída bem-sucedida. As duas formas comuns são:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

```VeroScript
int main(string[] args)
{
	print(len(args));
	return 0;
}
```

Os argumentos de linha de comando ficam disponíveis por meio de `args`; o próprio caminho do script não é incluído em `args`.

O VeroScript utiliza três formatos de arquivo comuns: `.vsapp` é um pacote de aplicação executável, `.vslib` é um pacote de biblioteca importado por outros scripts e `.vsbc` é um arquivo de cache de bytecode. Um pacote de biblioteca não pode ser executado diretamente como aplicação.

## Embarcando em um host C++

Um dos principais casos de uso do VeroScript é embarcá-lo em uma aplicação C++. O host pode carregar ou compilar scripts, chamar funções, métodos e construtores de script, e expor funcionalidades do host para os scripts. As vinculações disponíveis incluem funções nativas, tipos do host, campos, métodos, operadores, tipos genéricos e aliases de tipo.

`VeroScriptEngine` fornece pontos de entrada de alto nível para verificar e executar scripts. `VeroScriptSession` destina-se a integrações que precisam de controle mais fino sobre módulos, vinculações e estado de runtime. O host também pode receber callbacks de diagnóstico, saída e depuração, além de inspecionar ou modificar tipos, campos e variáveis globais de script.

Hosts que não são em C++ podem usar a ABI C11/C++17 `VeroScriptInterop`. Ela fornece chamadas entre linguagens, vinculações de host, pacotes, JSON de reflexão, serialização e callbacks por meio de handles opacos de sessão e valor, sem exigir layouts de objetos C++. Integrações de navegador e WebAssembly usam o SDK separado `VeroScriptWebAssembly`, que fornece um wrapper TypeScript, descoberta de catálogos de idioma, verificação/execução de código-fonte em memória e arquivos importados virtuais.

O recarregamento a quente (*hot reload*) é opcional e fica desabilitado por padrão. Globais, objetos, contêineres e closures compatíveis podem migrar, incluindo `this` capturado, quando a identidade da função e os nomes e tipos das capturas permanecem compatíveis. Canais ativos, alterações incompatíveis de tipo e layouts de captura alterados são rejeitados. Efeitos colaterais nativos do host permanecem fora da transação de estado do script.

## Ferramentas e AOT

As ferramentas de linguagem compartilham as bases de pré-processamento e análise semântica do compilador. Elas podem fornecer diagnósticos, estrutura de documento, tokens semânticos, navegação, informações de hover, autocompletar, ajuda de assinatura, busca de referências, renomeação e formatação. O depurador usa DAP e executa por meio do caminho da VM.

Para implantações que não precisam de carregamento dinâmico, o backend AOT pode gerar código-fonte C++17 e passar o resultado para um compilador nativo. A execução AOT e por VM são escolhas de implantação diferentes; a mais adequada depende dos requisitos de compilação, distribuição e depuração da aplicação host.

## Notas de versão

Este documento descreve os recursos públicos atuais do VeroScript. Scripts, caches de bytecode, pacotes e vinculações de host devem usar versões compatíveis.

O VeroScript mantém deliberadamente sua própria fronteira de runtime. A versão atual não fornece semântica de ponteiros de script; cláusulas finais `requires (...)`, declarações `concept`, atalhos `template<Concept T>` (dentro do escopo v1 documentado), `__VA_OPT__` para macros variádicas, capturas por referência, retornos por referência e reflexão em tempo de execução são recursos públicos sujeitos às próprias regras de tipo e tempo de vida do VeroScript. Interfaces gráficas de usuário ficam fora do runtime principal.

Comece pela [página inicial da documentação](../../../../../Resources/Docs/User/pt-BR/index.md). Consulte [Fundamentos da linguagem](language-basics/index.md) para sintaxe e semântica, [Referência da biblioteca padrão](standard-library/index.md) para APIs da biblioteca e [Cadeia de ferramentas](../../../../../Resources/Docs/User/pt-BR/toolchain/index.md) para linha de comando, depuração, AOT, integração com host, WebAssembly/WASM e SDKs de Interop.

<a id="backend-selection"></a>

## Seleção de backend de serviço

Quando um host ou CLI fornece um ambiente de módulos instalado ou implantado, um backend omitido herda `services.<service>.backend` desse ambiente. Sem nenhuma escolha configurada, `auto` tenta os candidatos habilitados em ordem crescente de ID de backend e escolhe a primeira fábrica compatível que puder ser criada. IDs explícitos, fábricas e solicitações de arquivo/diretório têm precedência; uma falha não seleciona outro ID. IDs identificam backends de serviço, como `asmjit`; nomes de instalação identificam pacotes, como `vs-asmjit`.

`auto` substitui explicitamente um padrão de ambiente. `none` desabilita um serviço; um valor de backend vazio armazenado explicitamente também significa desabilitado. Um valor omitido é diferente de um valor armazenado vazio. A VM montada de um produto atua como fallback somente quando a seleção automática de pacotes não encontra um interpretador utilizável. A ausência de JIT opcional mantém `Mixed` na VM; JIT forçado exige um backend compatível disponível. Um serviço obrigatório relata falha se nenhum candidato funcionar.

A seleção é executada durante a criação e a preparação da fábrica, nunca durante a execução da lógica de negócio. Ela não repete operações após um erro em tempo de execução. Os domínios de interpretador permanecem fixos após o início da execução. Cotas, cancelamento, limpeza limitada, depuração e recarregamento a quente mantêm suas regras de execução existentes. Fábricas e instâncias retêm seus proprietários de módulo/ambiente.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/introduction.md) · [de-DE](../de-DE/introduction.md) · [es-ES](../es-ES/introduction.md) · [fr-FR](../fr-FR/introduction.md) · [it-IT](../it-IT/introduction.md) · [ja-JP](../ja-JP/introduction.md) · [ko-KR](../ko-KR/introduction.md) · [pt-BR](introduction.md) · [ru-RU](../ru-RU/introduction.md) · [zh-CN](../zh-CN/introduction.md) · [zh-TW](../zh-TW/introduction.md)
