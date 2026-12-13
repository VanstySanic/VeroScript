# Documentação técnica do VeroScript C#

Este diretório contém a documentação para desenvolvedores compartilhada pelo grupo de linguagem C#.
Ela está vinculada ao código-fonte C#, ao cabeçalho Interop, aos alvos CMake e aos
testes gerenciados. Não é um tutorial para usuários finais nem uma duplicata da documentação
XML da API pública.

## Propriedade dos módulos

O grupo inclui estes módulos:

- `VeroScriptCSharp` é a superfície de runtime .NET 8/9 compatível com NativeAOT. Ela
  expõe sessões, valores, pacotes, callbacks, vinculações do host, contêineres,
  reflexão e serialização externa sobre `VeroScriptInterop`. Também mantém os perfis
  opcionais de importação Android/iOS, a integração MAUI e as verificações móveis.
- `VeroScriptCSharpAot` fornece a superfície do emissor de código-fonte C# voltado a
  NativeAOT e depende diretamente do núcleo da linguagem.
- `VeroScriptCSharpBindGen` lê declarações C# suportadas e emite metadados de Binding
  Catalog além de código gerado voltado ao registro.
- `VeroScriptCSharpFrontend` fornece o modelo semântico compartilhado de declarações para
  as ferramentas C# em tempo de compilação.
- `VeroScriptCSharpTranspiler` converte semântica C# suportada para VeroScript.

O adaptador gerenciado deve usar a ABI C estável. Ele não deve incluir cabeçalhos privados
de C++ nem reproduzir o comportamento do compilador ou do runtime em código gerenciado.

## Regras de ABI e ciclo de vida

Os identificadores Interop são objetos opacos de propriedade. Cada concessão (lease), buffer,
pacote, callable, registro de callback e operação de sessão deve seguir as regras de ciclo de
vida declaradas por `VeroScriptInterop.h` e espelhadas pelos wrappers gerenciados.
Não exponha um ponteiro, uma string emprestada nem um contexto de callback além de seu
ciclo de vida documentado. Operações de descarte devem ser determinísticas e seguras na
thread exigida pelo contrato subjacente.

A camada C# é responsável pelo marshaling de valores UTF-8/UTF-16, buffers nativos,
códigos de status, diagnósticos e exceções de callback sem alterar seu significado. Um
wrapper pode melhorar a ergonomia gerenciada, mas não deve transformar um erro de ABI em
sucesso nem descartar silenciosamente uma operação com falha.

## Fronteira entre frontend e gerador

O frontend analisa declarações sem executar código do usuário. O BindGen consome o modelo
do frontend e emite metadados; ele não cria thunks nativos de invocação. Assinaturas não
suportadas, padrões de propriedade, argumentos padrão e formas de herança devem falhar com
diagnósticos de código-fonte antes que a saída gerada seja substituída.

A superfície AOT é um caminho separado de rebaixamento (lowering). Sua linguagem aceita e
seu contrato de saída devem ser documentados a partir de seu emissor e de seus testes, e não
inferidos do wrapper de runtime.

## Regras de compatibilidade

A superfície pública C# é regida pelo contrato de API verificado e pelos testes de
verificação de pacotes. Alterações em tipos públicos, layouts de marshaling, valores de
enumeração, convenções de chamada de callback, metadados de pacote ou frameworks de destino
exigem uma revisão de compatibilidade correspondente. Valores de versão, identificadores de
ABI, chaves JSON, opções de CLI e identificadores C# são tokens técnicos e nunca devem ser
traduzidos.

## Detalhes do runtime gerenciado

`VeroScriptRuntime` é o portão de compatibilidade em nível de processo. Ele expõe a versão
de ABI relatada, a versão semântica do runtime, a plataforma do host, os bits de capacidade,
o idioma atual, o JSON de idiomas disponíveis e as operações de carregamento e mesclagem de
catálogos. `EnsureCompatible()` deve ser executado antes do uso de uma sessão; a versão do
pacote e a versão da ABI são contratos diferentes e não devem ser comparados como um único valor.

`VeroScriptSession` é proprietária do identificador nativo da sessão e das raízes gerenciadas
de callbacks e objetos do host associadas a ela. Valores podem ser identificadores proprietários
ou visualizações emprestadas. Valores emprestados são válidos apenas dentro de seu escopo de
empréstimo e não devem ser armazenados, descartados ou passados a uma operação após o término
do escopo. A enumeração de contêineres captura exceções de callback e as relata após o retorno
da enumeração nativa; uma exceção gerenciada não deve cruzar sem verificação a fronteira de um
callback não gerenciado.

`VeroScriptCallable` registra sua thread criadora quando o modo de thread proprietária é usado.
O descarte durante uma invocação ativa é adiado até que a invocação libere o identificador
nativo. Essa é uma garantia de ciclo de vida, não permissão para invocar a partir de outra
thread um callable restrito à thread criadora. `VeroScriptPackage` é proprietário de um
identificador nativo de pacote, expõe metadados e bytes canônicos assinados e rastreia se o
módulo compilado ainda está disponível para carregamento na sessão.

## Detalhes de vinculações e código gerado

As vinculações gerenciadas do host preservam documentação de declarações, anotações,
parâmetros de tipo, metadados de parâmetros, tipos subjacentes de enumeração, sinalizadores
de métodos const/mutáveis, operadores, protocolos de clonagem/igualdade/hash, fábricas de
subclasse e callbacks de tipos genéricos do host. O modelo de registro gerado consiste em
metadados mais callbacks; ele não transforma por si só um catálogo em uma tabela nativa de
ponteiros de função.

## Páginas detalhadas

- [Runtime C# e Interop](runtime-and-interop.md)
- [Vinculações, pacotes e compatibilidade em C#](bindings-and-packages.md)
- [Toolchain C# e contrato de pacotes](toolchain-and-packaging.md)

## Contrato de execução gerenciada

`VeroScriptConfiguration` transporta sobreposições de código-fonte, configurações de
importação e cache, profundidade de chamada, `MaxInstructions`, `TimeoutMilliseconds`,
habilitação de controle de execução, política de capacidades, capacidades de script permitidas
e `VeroScriptExecutionBackend`. Limites zero de instruções e tempo limite significam execução
ilimitada. `RequestCancellation` é o ponto de entrada de cancelamento cooperativo e é a única
operação de sessão projetada para ser chamada de uma thread não proprietária; a sessão nativa
deve permanecer ativa até o seu retorno.

`VeroScriptJitPolicy` e `GetLastJitStats` expõem a política de compilação adaptativa e o
instantâneo da execução mais recente. Chamadas elegíveis de funções comuns reutilizam código
compilado entre estados novos da VM por padrão. `SetJitCacheLimits` e `GetJitCacheStats`
expõem recursos retidos com limites e estatísticas cumulativas de contexto quando
`SessionJitCache` é anunciado. Entradas JIT não suportadas recorrem à VM. Um depurador
anexado força a execução na VM. A inicialização retida também usa a VM, enquanto chamadas
elegíveis podem reutilizar código dentro da mesma geração.

A superfície gerenciada também expõe canais por meio de `VeroScriptValue`, callables retidos,
interceptação de chamadas de instância, callbacks de mutação, fábricas de tipos genéricos do
host, serializadores externos, enumeração de referências, JSON de reflexão e JSON de
vinculação. Esses wrappers preservam as regras de escopo de callback e de propriedade do
Interop; eles não tornam seguro reter ou invocar em threads arbitrárias valores emprestados ou
callables restritos à thread criadora.

## Fonte da verdade

Use os arquivos em `VeroScriptCSharp/`, os projetos do frontend e do BindGen, o cabeçalho
público do Interop, a configuração do CMake e os testes gerenciados como fonte da verdade.
Atualize esta documentação na mesma alteração de qualquer mudança de ABI, propriedade,
threading, código gerado ou contrato de pacote.

O empacotamento com suporte móvel usa esse mesmo projeto e identidade de pacote:
`VeroScriptIncludeMobile=true` inclui os alvos desktop .NET 8/9 e ambos os alvos Android/iOS
.NET 10 com o SDK nativo verificado.

[CSharp em Android e iOS](mobile.md)

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
