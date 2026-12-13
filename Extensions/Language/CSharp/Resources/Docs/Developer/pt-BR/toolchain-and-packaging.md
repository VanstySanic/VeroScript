# Toolchain C# e contrato de pacotes

## Limites estritos das ferramentas

Quando um ponto de entrada está presente, o Transpilador C# rebaixa o ponto de entrada selecionado pelo compilador C#, e não por uma heurística de nome de classe. Ele aceita apenas um `static void Main()` ou `static int Main()` sem parâmetros declarado em um tipo estático; pontos de entrada ambíguos, com argumentos ou em contêineres de instância falham com `VSCT2001`. O BindGen rejeita indexadores C# porque o Binding Catalog v1 não possui rebaixamento para indexação de host. Nenhuma das ferramentas omite silenciosamente uma entrada ou membro não suportado, e a geração só confirma sua saída após a validação ser bem-sucedida.

## Frameworks e SDKs

`VeroScriptCSharp` tem como alvo `net8.0` e `net9.0`, usa a versão 12.0 da linguagem C#,
gera documentação XML e habilita a validação de API de pacote. O pacote de runtime é
`VeroScript.CSharp`. O CMake verifica o SDK .NET instalado antes de compilar e executa os
testes gerenciados para ambos os frameworks de destino.

Os projetos de frontend, Transpilador e BindGen C# também têm como alvo `net8.0` e `net9.0`.
Suas ferramentas de tempo de compilação exigem um SDK .NET 9.0 ou mais recente na toolchain
CMake atual. Esse é um pré-requisito de compilação das ferramentas e não deve ser confundido
com os frameworks de destino suportados pelo pacote de runtime. Ferramentas de linha de comando
empacotadas usam roll-forward de runtime `Major` quando o runtime .NET 8 ou 9 solicitado não
está instalado, permitindo que sejam executadas em um runtime principal mais recente suportado.

## Conteúdo do pacote

O `.nupkg` de runtime contém os assemblies gerenciados net8.0/net9.0, a documentação XML da API, os targets de integração buildTransitive e a licença. Os símbolos de depuração são distribuídos separadamente em `.snupkg`. Os arquivos-fonte README.md, API.md e MOBILE.md não são empacotados; obtenha os guias de uso na documentação separada de Resources. O runtime nativo Interop continua sendo uma entrada de implantação do host. O CMake instala as saídas gerenciadas específicas de framework e os pacotes NuGet gerados na área de pacotes do SDK.

## Pacotes de código-fonte C# AOT

`VeroScriptCSharpAot` expõe tanto uma única unidade de compilação C# gerada quanto um
`FCSharpAotSourceBundle` determinístico. Um bundle contém arquivos-fonte relativos para o
suporte de runtime, o programa rebaixado e o ponto de entrada, juntamente com um projeto de SDK
e `ManifestJson` legível por máquina. `BuildCSharpSourceBundle` empacota C# já emitido sem
reescrever o código-fonte gerado.

Os pontos de entrada de código-fonte, arquivo e programa verificado aceitam os mesmos controles
do carregador: caminhos de importação, caminhos de importação implícita, `Defines`, política de
importação circular e política de acesso em todo o projeto. As sobrecargas sensíveis a opções
carregam adicionalmente o catálogo do host e as configurações de geração de código. Uma falha no
carregamento, na verificação semântica, na etapa de rebaixamento ou na construção do bundle deve
retornar falha sem deixar um bundle parcial pronto para compilação. Caminhos relativos e campos
de manifesto fazem parte do contrato de saída, não são texto de apresentação e nunca devem ser
localizados.

## Verificações de registro gerado

O empacotamento do BindGen inclui geração de catálogo, testes de compilação e runtime do
registro gerado, testes de importação de catálogo em C++ e verificação de pacotes. Uma
alteração no código-fonte C# gerado ou no formato do catálogo permanece incompleta até que
todos os consumidores do registro gerado continuem compilando e executando.

## Transpilação de código-fonte

`VeroScript.CSharpTranspiler` e `VeroScript.CSharpTranspiler.Tool` fornecem conversão estrita
de C# para VeroScript. O modo de projeto resolve todos os arquivos-fonte como uma única
compilação Roslyn, emite importações semânticas entre arquivos, mapas de origem e um manifesto
determinístico, e confirma o conjunto de saída atomicamente. Os arquivos-fonte gerados são
compilados por padrão pelo validador real do VeroScript.

## Avisos de dependência de ferramentas

As saídas do frontend C#, da CLI do BindGen e da CLI do Transpilador retêm os avisos originais do Roslyn em `licenses/`; o NuGet do frontend e ambos os pacotes de ferramentas .NET também os incluem. Eles complementam o aviso MIT do projeto. Ao alterar a versão do Roslyn, atualize as [fontes de avisos](../../../Licenses/README.md) e preserve os arquivos completos `Roslyn-LICENSE.txt` e `Roslyn-ThirdPartyNotices.rtf`, incluindo a codificação RTF. A verificação de pacotes os compara com os avisos de origem. Não localize textos de licença upstream.

## Aridade genérica de contêineres padrão

Consulte [Frontend C# — Aridade genérica de contêineres padrão](../../User/pt-BR/frontend.md#container-mapping-arity).

## Rebaixamento de inteiros e limites numéricos

O Transpilador preserva por padrão adição, subtração, multiplicação, negação, incrementos, atribuições compostas e conversões integrais não verificadas com envolvimento (wraparound) na largura resolvida. Contagens de deslocamento são mascaradas para 31 ou 63. Atribuições compostas avaliam o destino e seu valor anterior uma única vez antes do operando direito; propriedades automáticas são emitidas como campos. Divisão e resto inteiros lançam exceções de script capturáveis para divisores zero e estouro de mínimo com sinal dividido por -1. Constantes `double` de valor inteiro mantêm tipo de ponto flutuante. Testes de paridade de execução CLR/VeroScript cobrem esses limites.

Consulte [Transpilador C# — Rebaixamento de inteiros e limites numéricos](../../User/pt-BR/transpiler.md#numeric-and-console-boundaries).

O portão do pacote da ferramenta instala o Transpilador e o utiliza para gerar código-fonte, validá-lo com o compilador real e executá-lo. Ele verifica divisão/resto sem sinal, envolvimento com sinal, comportamento de texto booleano e quebra de linha, divisão por zero capturável e rejeição de constantes de string verificadas não suportadas mesmo quando a validação está desabilitada.

As conversões de ponto flutuante para inteiro no C# AOT truncam em direção a zero e verificam o valor binário contra o intervalo de destino antes do cast. Elas preservam valores inteiros de 64 bits representáveis sem arredondamento decimal. Destinos sem sinal rejeitam entradas negativas, incluindo frações negativas; NaN, infinito e valores fora do intervalo falham. Verificações de regressão cobrem limites inteiros em execução gerenciada e NativeAOT.

Consulte [C# AOT — Escolhendo entre C# AOT ou o SDK C#](../../User/pt-BR/aot.md#aot-floating-conversions).

O transpilador C# aplica promoções de operando do Roslyn antes de comparações mistas entre inteiros e ponto flutuante, preservando o arredondamento de `float` do C# antes da comparação no núcleo.

Ramificações condicionais numéricas aplicam as conversões implícitas selecionadas pelo Roslyn, preservando larguras de inteiros e arredondamento de `float`; apenas a ramificação selecionada é avaliada. Conversões não constantes de inteiro de 64 bits para `float` também são rejeitadas dentro de ramificações condicionais.

Consulte [Runtime C# e adaptador Interop — Descarte de callables retidos](runtime-and-interop.md#managed-marshalling-maintenance).

[Android e iOS / MAUI](../../User/pt-BR/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

O empacotamento com suporte móvel usa esse mesmo projeto e identidade de pacote: `VeroScriptIncludeMobile=true` inclui os alvos desktop .NET 8/9 e ambos os alvos Android/iOS .NET 10 com o SDK nativo verificado.

Quando implementações não utilizadas importadas por meio de `core.vs` são removidas, chamadas de bytecode resolvidas retêm dependências executáveis, corpos genéricos retêm suas dependências de símbolos livres e dependências de tipo são coletadas de declarações e expressões AST com escopo, com nomes de tipos públicos resolvidos por meio da tabela de aliases do Core. Chamadas como `std::sqrt`, `std::algorithm::sort` e tipos como `std::delegate` retêm suas implementações necessárias. Nomes locais, nomes de membros de instância e conteúdos comuns de string não são tratados como referências de funções globais.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](../de-DE/toolchain-and-packaging.md) · [es-ES](../es-ES/toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](../it-IT/toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
