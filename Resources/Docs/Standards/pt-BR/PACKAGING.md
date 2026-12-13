# Padrões de empacotamento e distribuição

Escopo de aplicação: [desenvolvimento e contribuição do projeto VeroScript](README.md). Este padrão define a coleção oficial de lançamentos, builds candidatos e aceitação de publicação; ele não altera a licença nem a forma de empacotamento de projetos externos.

## Status do padrão e da implementação

Diretórios, categorias e novos formatos já estão implementados pelo registro unificado de produtos e scripts de lançamento; planejamento puro e regressões estáticas não substituem builds reais bem-sucedidos e validação de integridade de conteúdo; a aceitação de execução no destino e do ciclo de vida de instalação registra resultados reais separadamente, incluindo falhas e itens não executados. Apenas o novo contrato é aceito, sem compatibilidade, conversão, escrita dupla ou migração de formatos antigos; limpe artefatos antigos e reconstrua integralmente a partir do código-fonte.

A implementação deve sincronizar registro de produtos, resolução de versões, planejamento estático, produtores, conteúdo de instalação, manifestos, validação, transações de publicação, limpeza e CI. Formatos usam `schemaVersion` explícito, e novos leitores aceitam apenas o novo contrato; formatos antigos são rejeitados com segurança, sem ramos de compatibilidade. A versão do produto é independente da versão de formato e segue o registro de lançamentos. O ponto de entrada da implementação está em [Layout de lançamento](../../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/release-layout.md). O antigo `migrate-layout` não faz parte do novo fluxo.

## Diretórios e responsabilidades

A raiz oficial é `Release/` sob a raiz do código-fonte, sem depender do nome do diretório externo `Script` ou `VeroScript`. Após mover ou renomear o diretório de checkout, basta manter os caminhos relativos internos; caches de compilação são reconstruídos conforme suas dependências de caminho. Candidatos, caches de build e logs de aceitação ficam em diretórios temporários dedicados fora de `Release/`.

```text
Release/
  release-index.json
  indexes/<target>.json
  Runtime/<target>/<version>/
  CoreSDK/<target>/<version>/
  Interop/<target>/<version>/
  Resources/any/<version>/Resources/
  Modules/
    Execution/{Jit,Vm}/<target>/<version>/
    Network/{Json,Network,Http,WebSocket,P2P}/<target>/<version>/
    Network/Backend/{Boost,Curl,DataChannel}/<target>/<version>/
    Multimedia/{Platform,Graphics,Audio,Image,Font,Gui,Media,CEF,WebView,GuiMedia,GuiCEF,GuiWebView}/<target>/<version>/
    Multimedia/Backend/{Sdl3,Stb,FontBackend,RmlUi,MediaGStreamer,WebViewBackend}/<target>/<version>/
  Extensions/
    Language/{Cpp,CSharp,Python,JavaScript,TypeScript,Lua,Rust,VisualBasic,Java}/<target>/<version>/
    Editor/VSCode/{VSCode,GuiVSCode}/<target>/<version>/
    Editor/JetBrains/{JetBrains,GuiJetBrains}/<target>/<version>/
    Platform/Mobile/{Android,iOS}/<target>/<version>/
    Platform/WebAssembly/<target>/<version>/
```

`<business-route>` contém o caminho de categoria de negócio registrado e o nome do negócio; `<target>` representa o escopo de distribuição, podendo ser um alvo nativo/móvel, `any` ou `wasm32`, e não o host de build. `{A,B}` indica diretórios criados separadamente.

Cada diretório de versão de negócio cria apenas as categorias realmente necessárias, com manifesto e checksums na raiz do diretório de versão:

| Caminho | Finalidade |
| --- | --- |
| `archives/` | Arquivos de distribuição de execução para extração e implantação direta |
| `sdks/` | Arquivos SDK contendo interfaces de desenvolvimento, exportações de build e dependências necessárias |
| `packages/` | Pacotes de ecossistema como `.vspkg`, `.vsix`, ZIP de plugin, `.nupkg`, wheel, sdist, AAR |
| `installers/` | Instaladores de produtos suportados e seu formato de download selecionado |
| `symbols/` | Pacotes de símbolos do negócio correspondente, incluindo `.snupkg` |
| `Resources/` | Árvore solta de Assets, Docs, Scripts e Examples usada apenas pelo negócio Resources |
| `release-manifest.json`, `checksums.txt` | Manifesto e resumos daquele negócio, escopo e versão |

A categoria é determinada pela finalidade e papel no manifesto, nunca apenas pela extensão do arquivo. Pacotes de ecossistema não são mais envolvidos mecanicamente em outra camada ZIP com o mesmo conteúdo; SDKs que exigem cabeçalhos extras ou recursos de build podem permanecer como arquivos agrupados. Empacotamentos de download Unix preservam permissões de execução e links de biblioteca necessários; por padrão mantém-se apenas uma forma de download do instalador, publicando arquivo avulso e compactado simultaneamente apenas quando houver demanda independente de consumo. O caminho de instalação interno do instalador não muda automaticamente com a categoria do diretório de lançamento.

Runtime, CoreSDK, Interop e Resources ficam diretamente na raiz da coleção; Cpp, CSharp, Python, JavaScript, TypeScript, Lua, Rust, VisualBasic, Java, WebAssembly, os quatro produtos de editor e Android/iOS ficam em Extensions; backends de execução, rede e módulos multimídia ficam em Modules. O cliente gerenciador de pacotes é distribuído junto com Runtime/CoreSDK, sem criar negócio independente. O registro de negócios deve cobrir novos produtos, dependências, papéis, capacidades de destino e motivos de exclusão; a completude é avaliada conforme o destino e perfil de lançamento selecionados, sem exigir que toda plataforma inclua todos os negócios.

Nomes de diretórios são fixos: `archives`, `sdks`, `packages`, `installers`, `symbols`, `indexes` são todos no plural. `Modules`, `Extensions` e categorias como `Execution`, `Network`, `Multimedia`, `Language`, `Editor`, `Platform`, `Backend` mantêm a grafia do código-fonte, e IDs de negócio e nomes de pacotes permanecem estáveis.

## Escopo de destino e artefatos compartilhados

Artefatos nativos distinguem sistema operacional e arquitetura, como `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`. Outras arquiteturas registradas ainda precisam declarar os perfis de lançamento efetivamente suportados, não sendo permitido inferir disponibilidade completa apenas pelo registro. `android` é uma distribuição multi-ABI; `ios` inclui dispositivo real e simulador, e iPadOS usa o mesmo SDK; o WebAssembly SDK usa `wasm32`, enquanto seu instalador de host permanece no alvo do host.

`any` indica uma localização de distribuição compartilhada que não é dividida por um único destino nativo. Arquivos puramente independentes de plataforma e um mesmo pacote de ecossistema cobrindo múltiplos destinos podem usá-lo, mas devem declarar com precisão `supportedTargets`, ABI, TFM, dependências de execução e limitações. `any` não significa suporte a qualquer plataforma; AAR multi-ABI do Android e XCFramework do iOS continuam em suas respectivas plataformas.

Distribuições compartilhadas existem em cópia única por negócio e versão, reutilizadas por cada destino via referências de manifesto. Os quatro plugins de editor atuais, Resources neutro de plataforma, sdist Python limpo, distribuições de ecossistema de linguagens desktop (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, `Java`) e o pacote NuGet C# único cobrindo Android/iOS usam a localização compartilhada `any`; distribuições móveis de linguagem exceto `Rust` usam seus respectivos escopos móveis de sistema operacional (`android` ou `ios`). O SDK JS/WASM do WebAssembly é gerado uma vez e reutilizado; instaladores nativos não podem ser marcados como pacotes genéricos. Negócios híbridos podem possuir simultaneamente diretórios `any` e nativos; por exemplo, o sdist do Python fica em `any`, enquanto wheels são distribuídos por plataforma e ABI reais.

Mescle artefatos duplicados apenas quando negócio, versão, finalidade, escopo suportado, dependências, contrato ABI e resumo final do arquivo coincidirem. Nome ou extensão iguais não justificam deduplicação. Arquivos compartilhados formam primeiro bytes canônicos únicos segundo contrato explícito de geração, e só então geram manifesto, assinaturas e resumos; texto próprio usa UTF-8/LF, preservando exceções necessárias de BOM e batch. Binários, arquivos assinados, originais de terceiros e fixtures sensíveis a bytes nunca são reescritos mecanicamente. Distribuições oficiais não dependem de links simbólicos ou hard links entre diretórios para referenciar pacotes compartilhados.

Instaladores autônomos, wheels e SDKs offline continuam carregando as dependências de execução obrigatórias declaradas. A usabilidade independente dentro do arquivo tem prioridade sobre deduplicação em disco; não mova bibliotecas obrigatórias para um diretório Release vizinho assumindo que o usuário também baixou aquele diretório.

Escopos de suporte são registrados separadamente: `supportedTargets` descreve os destinos reais do conteúdo e `consumerTargets` descreve os destinos de lançamento autorizados a referenciá-lo; por exemplo, o SDK wasm32 pode ser referenciado por índices de lançamento de hosts nativos. Ao combinar negócios nativos e distribuições compartilhadas, preserve versões reais do ecossistema sem misturar versões incompatíveis.

## Versões independentes e dependências

Cada negócio e destino permite versionamento independente; `ReleaseVersions.json` fornece a configuração padrão, não uma versão única da coleção. Distribuições compartilhadas também têm versão explícita própria, e atualizações de plataforma não podem sobrescrever silenciosamente conteúdo compartilhado ainda referenciado por outros destinos. Índices fixam a versão efetivamente escolhida e o resumo do manifesto, sem resolução implícita de "latest". NuGet, wheel, sdist, plugins e binários mantêm suas versões reais; é proibido renomear arquivos ou falsificar tags de plataforma.

Versão nativa, versão de negócio, ABI pública, identidade de build e versão de formato de pacote são registradas separadamente. Cpp/Core, plugins complementares de GUI/plugin base e dependências de módulos são verificados por versão real, ABI, identidade de build ou resumo de biblioteca. Uma mesma identidade de pacote já publicada externamente nunca pode ser substituída silenciosamente por conteúdo diferente; reconstruções locais de candidatos não publicados devem atualizar resumos e refazer as aceitações afetadas, mantendo política clara de versionamento de produto.

Novas séries de formatos de dados do VeroScript que adotam `major.minor.patch` iniciam o número de patch em `1`. ABIs existentes e protocolos de serviço continuam seguindo suas próprias regras de versionamento.

Uma mesma identidade de pacote de ecossistema deve corresponder a conteúdo único; não coloque pacotes NuGet ou sdist diferentes com o mesmo ID/versão em múltiplos diretórios de plataforma diferenciando-os apenas pelo diretório. Diferenças multi-destino usam TFM, RID, ABI ou tags de plataforma do próprio ecossistema; quando não puderem ser mesclados, defina identidades de distribuição distintas sem quebrar contratos de ID e versão existentes.

Antes de selar um manifesto compartilhado `any` ou `wasm32`, reúna todos os artefatos compartilhados. Quando o conteúdo de uma combinação gerenciada de negócio, escopo e versão mudar, use uma nova versão de negócio. Isso também se aplica à adição/remoção de símbolos opcionais e alterações no escopo suportado declarado.

Para artefatos locais ainda não distribuídos, após limpar explicitamente a saída local anterior, é possível reconstruir de forma limpa sob a versão registrada. Entradas locais não distribuídas de `Resources/any` também podem ser substituídas no local via `--rebuild-local-resources`, usando um candidato completo exclusivo de Resources e atualizando todos os índices que o referenciam na mesma transação, verificando depois os novos resumos e revalidando os itens de aceitação afetados. Pacotes já distribuídos aos usuários mantêm seu conteúdo original sob aquela versão.

Manifestos `any`/`wasm32` não registram a versão nativa do host de publicação. O contexto de versão nativa do C# é registrado na entrada de negócio do índice de cada destino, enquanto a identidade do pacote compartilhado é determinada por seu próprio conteúdo e contrato.

## Índices, manifestos e referências

`release-index.json` usa versão de formato **1** com produto `VeroScript Release Set`; `indexes/<target>.json` usa versão **5** e o `release-manifest.json` de negócio usa versão **3**. Manifestos candidatos temporários usam versão **2** com produto `VeroScript Release Candidate`. `checksums.txt` é gerado por negócio, escopo e versão. `manifests[]` de um negócio no índice registra item por item escopo, versão real, caminho relativo e SHA-256; categorias e papéis de artefatos vêm do registro unificado de produtos.

O `release-index.json` raiz é a entrada da coleção, registrando versão de layout/formato, identificador de geração e caminho relativo + SHA-256 de cada `indexes/<target>.json`, sem declarar que todos os negócios compartilham uma única versão de produto. Índices de destino registram independentemente a seleção atual daquele destino; índices comuns gerenciam distribuições compartilhadas.

Um mesmo negócio em um índice de destino pode referenciar múltiplos manifestos de negócio — por exemplo, o manifesto de wheel do destino e o manifesto `any` de sdist do Python. Cada referência deve incluir `target`, `version`, caminho relativo do manifesto e SHA-256 explícitos; não mantenha a premissa antiga de "um negócio corresponde apenas a um manifesto do mesmo destino". Negócios e destinos distintos podem escolher versões independentemente; componentes compartilhados e nativos combinados para o mesmo negócio no mesmo índice de destino devem manter consistência de versão de ecossistema/produto e passar juntos nas verificações de compatibilidade e integridade.

O manifesto de negócio deve registrar negócio, escopo de distribuição, versão real, identidade de build/código-fonte, `supportedTargets`, dependências, papéis e inventário completo de arquivos. Cada arquivo contém pelo menos caminho relativo categorizado, tamanho e SHA-256; artefatos nativos registram SO, arquitetura, ABI, SO/API mínimo, toolchain e fatias incluídas, e pacotes de ecossistema adicionam seletores necessários como ABI Python ou TFM. `checksums.txt` é gerado a partir do mesmo inventário. Seleção de destino, caminhos de arquivo, metadados de ecossistema e identidade binária devem ser consistentes.

Todos os caminhos são resolvidos em relação à sua raiz especificada: arquivos no manifesto em relação à raiz da versão do negócio, e caminhos de manifesto no índice em relação à raiz de Release. Rejeite travessia de caminho, caminhos absolutos, escape de links, aliases de maiúsculas/minúsculas ou nomes reservados, entradas duplicadas, arquivos desconhecidos e ciclos de referência. Referências entre escopos só podem apontar para manifestos gerenciados que suportem aquele destino; a validação completa de lançamento cobre todo o fechamento de dependências e referências sem inferir conteúdo pelo nome do diretório.

O inventário cobre artefatos reais e recursos soltos, excluindo o próprio manifesto e `checksums.txt` para evitar autorreferência de resumo; índices superiores fixam resumos de manifestos e a entrada raiz fixa resumos de índices. Arquivos soltos e arquivos compactados também devem registrar ou validar por formato o tipo de arquivo, permissões de execução e links relativos seguros de biblioteca; não compare apenas conteúdo de arquivos comuns perdendo executabilidade. A verificação de resumos não substitui a identidade do publicador nem a política real de assinatura.

Os índices devem distinguir componentes selecionados publicados de um lançamento completo da plataforma. Registre o conjunto de negócios exigido pelo perfil, itens ausentes, `partial` e itens não aceitos; o sucesso de um único componente não certifica a plataforma inteira. Destinos sem artefatos oficiais não podem forjar um índice de sucesso; suas lacunas de build/aceitação permanecem no relatório de candidatos.

## Conteúdo funcional e pacotes de código-fonte

Runtime, SDKs, Extensions, Modules e instaladores contêm por padrão apenas funcionalidade, recursos de execução, metadados e avisos legais, sem incluir READMEs, manuais, tutoriais, exemplos, testes, benchmarks ou histórico. Resources centraliza a documentação integrada User e recursos relacionados; Standards destina-se apenas a desenvolvimento e contribuição, fornecido via documentação All, sem entrar em User ou pacotes funcionais. Preserve licenças, NOTICE, localização necessária, ícones, gramáticas, snippets e dados de execução. Ferramentas de geração de ícones em tempo de desenvolvimento como Node.js/Sharp não se tornam dependências de execução do Runtime/SDK.

`extension/readme.md` na raiz do VSIX do VS Code pertence aos metadados da página de detalhes da extensão. Esse arquivo de apresentação específico pode acompanhar o pacote, devendo coincidir com o texto canônico do README do módulo e apontar para recursos internos do pacote ou guias online. Outros READMEs, manuais e diretórios Developer/Tutorials continuam fora dos pacotes funcionais.

Nenhum módulo sob `Modules`, incluindo Jit e módulos futuros, gera instalador de produto independente; símbolos de depuração ficam na distribuição separada de símbolos do respectivo negócio. Instaladores não oferecem opções para instalar documentação/exemplos; o assistente paginado fixo e as regras de propriedade continuam vigentes; cancelamento e desinstalação de associações de arquivo, ícones e PATH opcionais limpam apenas configurações pertencentes àquela instalação.

O sdist é uma exceção explícita como distribuição de código-fonte compilável: deve conter o mínimo de código-fonte, cabeçalhos, scripts de build, metadados e avisos legais necessários para compilar a partir de um diretório extraído independente, sem carregar notas ou exemplos irrelevantes para o build. O empacotamento deve excluir e verificar `.cxx`, `.gradle`, `.externalNativeBuild`, caches CMake, arquivos objeto, artefatos compilados e caminhos da máquina local; não dependa apenas do `.gitignore` nem de um workspace local eventualmente limpo. Verifique os membros reais do arquivo e, quando necessário, recompile um consumidor a partir do pacote de código-fonte isolado.

Instalação de módulo, habilitação de pacote e seleção de backend de execução/provedor de serviço são operações distintas. A configuração do host segue a regra unificada omitido/`auto`/`none`/seleção explícita; `auto` pode escolher automaticamente entre candidatos compatíveis instalados e habilitados. Publicação ou instalação deve preservar a configuração de backend e opções desabilitadas do host, sem injetar silenciosamente Jit/provedores opcionais no conteúdo base de Runtime/CoreSDK.

Ícones têm como origem o diretório oficial Assets e o inventário automático de recursos; novos arquivos entram no controle de versão e nas entradas de CI, sem fixar contagens históricas de arquivos. Recursos binários ou brutos como SVG/PNG/ICO/ICNS são verificados item por item contra os arquivos de origem; ícones referenciados na instalação devem residir em caminhos estáveis do conteúdo do produto. Após alterar ícones incorporados, recompile o executável ou instalador que os referencia; não substitua um ICO externo em vez de recompilar o EXE; associações de arquivo, atualização e desinstalação seguem o contrato de propriedade do instalador.

A validação de código-fonte também verifica quadro a quadro os ícones incorporados nos executáveis Windows CLI, Runtime, launcher, LSP, DAP e instalador, exigindo aprovação também em builds reutilizados. O PNG de produto declarado pelo VS Code é verificado diretamente contra o recurso oficial.

## Android, iOS e SDKs de módulo

O SDK principal do Android integra Core/Interop, adaptação comum Mobile, JNI, AAR, biblioteca padrão, recursos obrigatórios e licenças; o SDK principal do iOS integra a adaptação estática correspondente e XCFramework. A camada comum Mobile não exige um produto separado instalado pelo usuário. O SDK principal não inclui automaticamente todos os módulos opcionais por causa disso.

`Modules/<category-route>/<business>/<android|ios>/<version>/sdks/` é a distribuição nativa CMake opcional de desenvolvimento daquele módulo, não é outro SDK principal Android/iOS nem equivale a um `.vspkg` desktop. Preserve cabeçalhos necessários, exportações CMake e o fechamento de dependências declarado, registrando separadamente dependências internas e externas para evitar conflitos ou vinculação duplicada no mesmo aplicativo. Não remova APIs C++ ou suporte de desenvolvimento de módulo que precisem ser fornecidos separadamente apenas porque existe um AAR principal.

Um lançamento móvel completo deve cobrir os contratos de adaptação de plataforma, CoreSDK, Cpp, Interop, Vm, CSharp, Python e os módulos opcionais ou distribuições móveis de linguagem selecionados (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, onde pacotes móveis não-Rust usam seus respectivos escopos `android`/`ios`). Aplicativos comuns consomem o SDK principal e os módulos realmente necessários, sem precisar baixar todas as distribuições de desenvolvimento. Atualmente Android inclui `arm64-v8a`/`x86_64`; iOS inclui `device-arm64`, `simulator-arm64`, `simulator-x86_64`. Valide binários reais e vinculação de consumidor fatia por fatia; a mesma CPU não significa o mesmo SO ou ABI de dispositivo/simulador. O iOS exclui JIT nativo indisponível e não simula suporte por renomeação.

Pacotes multi-destino C# são selecionados conforme TFM, bibliotecas nativas e recursos reais; Python é selecionado conforme a matriz CPython declarada e fatias móveis. Use .NET, Xcode, NDK e dependências de destino compatíveis; registre separadamente a versão de compilação do SDK e a versão mínima executável do sistema.

## Cross-build e aceitação

O pipeline deve distinguir pré-verificação de código-fonte/configuração, build real, montagem de candidato, validação estática, aceitação de execução no destino, publicação e revisão final. Destinos que suportam compilação cruzada devem gerar artefatos reais de destino; ausência de ambiente nativo de execução não impede compilar. Pacotes compilados com sucesso e aprovados na validação de integridade podem ser incluídos em Release — inclusive pacotes ainda não aceitos ou com falha na aceitação de execução — mas devem manter status explícito de aceitação, nunca equiparando sucesso de build a aceitação aprovada.

Host de build e identidade de destino são registrados separadamente. Cross-builds usam compilador de destino, sysroot, cabeçalhos e dependências completas; geradores que precisam executar usam a versão do host de build. Programas nativos, C# AOT, wheels Python, instaladores e bibliotecas de terceiros têm suporte confirmado separadamente, não apenas trocando RuntimeIdentifier, nome de arquivo ou tag. Windows/macOS/Linux ARM64 não compartilham resultados de aceitação com ARM64 móvel.

Registros de aceitação distinguem `passed`, `failed`, `not-run` e `not-applicable`, explicando motivo, ambiente de execução, toolchain, configuração e resumo de evidências. Cross-compilação/linkagem, simulador, dispositivo real, desktop gráfico, ciclo de vida de instalação, assinatura/notarização, C# AOT/trimming e aplicativos Python são contabilizados separadamente. Build real e verificações de pacote, arquitetura, origem, dependências, manifesto e SHA-256 são pré-requisitos obrigatórios antes da distribuição; lacunas de aceitação de execução ou dispositivo não bloqueiam mais a distribuição conjunta de artefatos já compilados. Verificações não executadas, falhadas, não assinadas ou sem toolchain nunca podem ser marcadas como aprovadas. `qualification` de um negócio no índice registra verificações na versão 1 e vincula caminhos e resumos de `manifests[]`; qualquer alteração de conteúdo invalida registros antigos. `complete` no índice de destino indica apenas inventário completo de artefatos obrigatórios, enquanto `qualificationStatus` resume o status de aceitação; `qualified` só é `true` quando o inventário está completo e todas as verificações obrigatórias foram aprovadas. Registros ausentes são `not-recorded`, nunca inferidos como sucesso.

Instaladores macOS usam `.dmg` contendo um `.app` padrão com ICNS oficial, `Info.plist` e conteúdo executável; instaladores Linux usam `.tar.gz` preservando permissões de execução; Windows usa `.exe`. O formato de arquivos compactados de SDK é independente da forma do instalador. Conclua assinatura de código antes de empacotar a imagem de disco e validar; assinatura ad-hoc não equivale a Developer ID nem notarização. Auditar DMG em hosts não-macOS requer a ferramenta de build 7-Zip (`VEROSCRIPT_7ZIP` ou PATH), sem adicionar dependência de execução ao produto.

O ponto de entrada de empacotamento cruzado desktop é `Resources/Tools/Packaging/package-veroscript-desktop-cross.py`. Strings de ABI são avaliadas pelo compilador de destino sobre expressões dos cabeçalhos oficiais, nunca copiadas do host. Quando não for possível executar o destino, catálogos neutros de declarações só podem ser reutilizados se as fontes de declaração forem idênticas arquivo a arquivo e pelo menos duas plataformas nativas exportarem catálogos idênticos; destinos de 32 bits devem exportar seu próprio catálogo. Ferramentas de destino executáveis ou emuladores podem ser integrados via `--target-tool`, mas consultas de catálogo não equivalem à aceitação completa de execução. A ferramenta de empacotamento do instalador no host permite build cruzado, verificação de resumos e empacotamento; a instalação real continua exigindo correspondência de plataforma e arquitetura.

Assinatura, notarização e demais pós-processamentos que alterem bytes de arquivo devem ser concluídos antes de registrar os resumos finais de distribuição e vincular evidências de aceitação; o inventário interno de conteúdo continua validado independentemente. Nunca reutilize resumos pré-assinatura para certificar arquivos assinados. Após a publicação, reverifique o diretório final, arquivos compactados, caminhos referenciados e conteúdo incorporado; qualquer alteração de byte invalida a evidência correspondente.

## Publicação, cancelamento e limpeza

Toda publicação e limpeza compartilham o bloqueio da coleção. Valide primeiro candidato, escopo suportado, fechamento de referências e origem; prepare arquivos, manifestos e índices em área de staging gerenciada; confirme em transação recuperável o conteúdo de negócios, índices de destino e entrada raiz, confirmando a entrada raiz por último. Em caso de falha, restaure o conteúdo e as referências modificados nesta operação. Leitores usam bloqueio da coleção ou reverificação de geração/resumo, tentando novamente em caso de inconsistência durante atualização, sem alegar troca atômica única de toda a coleção.

O cancelamento deve interromper processos filhos de build e serviços de transferência da tarefa atual, sem publicar candidatos incompletos nem sobrescrever artefatos oficiais existentes; preserve diagnósticos necessários e restaure configurações temporárias de ambiente. Antes de reiniciar, reverifique código-fonte, configuração, toolchain e resumo do candidato; aceitações expiradas não podem ser reutilizadas.

A limpeza baseia-se no fechamento de referências de todos os índices de destino e dependências de manifestos. Por padrão, versões antigas sem referência não são mantidas, mas versões ainda referenciadas por outras plataformas, Cpp ou plugins complementares de GUI devem ser preservadas. Pacotes compartilhados só podem ser limpos após o desaparecimento da última referência; interrompa ao encontrar arquivos desconhecidos, não gerenciados ou falhas de validação de caminho, sem adivinhar propriedade por idade ou nome de arquivo. Limpe apenas diretórios temporários dedicados validados, nunca excluindo código-fonte, arquivos de usuário ou diretórios de dependências externas.

Ao limpar formatos antigos, verifique primeiro propriedade, escopo de proteção de código-fonte, processos ocupantes e toolchains reutilizáveis, e só então remova artefatos antigos de Release e candidatos/caches sem utilidade. Preserve diagnósticos necessários, não mantenha cópias de recuperação de pacotes antigos e não continue resolvendo dependências de índices antigos para sustentar a coleção antiga. Depois, a partir de uma área de staging limpa, execute build completo, aceitação e publicação segundo as novas regras, usando o registro de lançamentos para a versão do produto. Versões válidas ainda referenciadas dentro da coleção no novo formato continuam protegidas pelo fechamento de referências; isso não constitui compatibilidade com padrões antigos.

## Critérios de implementação

A nova implementação deve fornecer: planejamento puro compartilhando regras com produtores reais; referências de pacotes compartilhados e seleção de versões; validação de categorias e metadados de ecossistema; testes de dependências entre escopos, bloqueios, rollback transacional e limpeza por referência; rejeição de pacotes de código-fonte contaminados e formatos antigos; capacidades e registros de aceitação por destino; verificação de reconstrução limpa e recuperação de falhas. Enquanto produtores e validadores não atenderem a esses requisitos, não publique novos artefatos nem certifique o novo layout com saídas do planejamento antigo.

Ao atualizar apenas padrões, não inicie compilação, geração de instaladores nem empacotamento de lançamento. Sincronize todos os idiomas registrados, navegação e notas de implementação atuais, e execute as verificações de documentação abaixo; elas realizam apenas checagens temporárias de integração e não publicam artefatos em Release:

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```
