# Contrato de compilação e testes em C++

## Alvos

O grupo C++ é compilado por meio dos alvos de módulo `VeroScriptCpp`,
`VeroScriptCppAot`, `VeroScriptCppFrontend`, `VeroScriptCppBindGen` e
`VeroScriptCppTranspiler`. Cada alvo de biblioteca exclui seus arquivos-fonte de testes focados;
os testes vinculam o alvo público que exercitam.

## Categorias de teste

Os testes cobrem compilação de cabeçalhos públicos, integração de engine/sessão, integração
JIT, saída de código-fonte e pacote AOT, análise/mesclagem/mapeamento de tipos do frontend,
geração de catálogo/referência do BindGen e geração de código-fonte/mapa do Transpiler.
Quando uma alteração modifica um resultado público, artefato gerado, diagnóstico ou
regra de subconjunto suportado, a categoria correspondente deve ser estendida em vez de
depender de um único teste ponta a ponta.

## Fronteira de instalação

Cabeçalhos públicos e bibliotecas geradas são entradas de instalação. Arquivos README e
referências de API geradas são artefatos de documentação, não cabeçalhos de
implementação. Um caminho da árvore de compilação não deve ser exigido por um consumidor instalado.

O pacote C++ distribuído de forma independente fornece
`VeroScriptCppConfig.cmake` em seu módulo obrigatório `Runtime`. Os consumidores adicionam
tanto a raiz do Core SDK correspondente quanto o diretório `Runtime` do pacote C++ a
`CMAKE_PREFIX_PATH`, chamam `find_package(VeroScriptCpp <version> EXACT CONFIG
REQUIRED)` e vinculam `VeroScript::VeroScriptCpp`. Os componentes opcionais `Tools` e `Aot`
expõem seus alvos importados apenas quando seus módulos irmãos estão
instalados.

O pacote C++ registra a identidade SHA-256 da biblioteca Core da mesma
compilação de lançamento. A configuração falha se um Core SDK da mesma versão de outra
compilação for misturado com ele. O pipeline de lançamento deve compilar e executar
`Extensions/Language/Cpp/VeroScriptCpp/Resources/Examples/CppMinimal` usando apenas caminhos de pacote preparados antes de criar o
arquivo compactado ou o instalador; caminhos de inclusão/biblioteca do repositório não são permitidos.

## Portão de integração de memória

`VeroScriptCppMemoryIntegrationTests` cobre cotas configuradas da Engine, chamadas sucessivas
de Session, serviços nativos de memória, identidade de hot reload e reversão de cota,
limpeza de script antes do fechamento do domínio e liberação de concessão após a destruição da Session.
`CppMinimal/memory.cpp` é o consumidor Runtime instalado. Execute ambos junto com
`VeroScriptMemoryTests`, testes de Session/depuração/JIT e testes de rejeição AOT ao
alterar o contrato de memória. O argumento de backend opcional exercita um módulo JIT
real. Consulte [regras de memória do host](../../User/pt-BR/embedding.md).

## Portões de regressão de limpeza e AOT

`VeroScriptCppSessionDebugTests` cobre reentrada de callback de limpeza durante limpeza, substituição, desativação de hot reload, liberação de chamável e destruição, incluindo rejeição de novas raízes retidas e reutilização após a limpeza. `VeroScriptCppJitContractTests` verifica a invalidação de cache para registro nativo estruturado. Execute `VeroScriptCppAotHelloTests` com `VEROSCRIPT_AOT_REQUIRE_NATIVE=1` como portão de lançamento: ele compila e executa o C++ gerado, compara resultados da VM e verifica efeitos colaterais de incremento/decremento, tempos de vida, larguras escalares genéricas e falhas de estouro. `VeroScriptCppAotEmitTests` também verifica a rejeição explícita de incremento/decremento não suportado em tipos de usuário, incluindo especializações genéricas.

## Portão de integração de macros de módulo

`VeroScriptCppEngineIntegrationTests` cobre sementes de macro do host, sobreposições, visibilidade explícita/reexportada/implícita, caches de código-fonte e arquivo, invalidação de dependências, hot reload, preservação de dependências com falha, diagnósticos de importação física e interfaces de macro de biblioteca removidas. `VeroScriptCppAotHelloTests` compara o código nativo gerado com a VM para macros variádicas públicas e expansão no chamador. `CppMinimal/main.cpp` consome os metadados de macro exportados por meio de cabeçalhos do SDK preparados. Execute esses testes quando o pré-processamento de módulos ou as interfaces de bytecode mudarem.

## Portão de integração de anotações

`VeroScriptCppAnnotationTests` verifica validação/execução da Engine, carregamento de código-fonte/arquivo e hot reload na Session, diagnósticos não fatais, caches de dependências e processadores não armazenáveis em cache em VM/Mixed/JIT real. Ele também verifica a rejeição de reentrada de callback durante carregamento de código-fonte/arquivo, compilação separada e recarga, além da preservação de estado e reutilização após cancelamento. `VeroScriptCppAotEmitTests` garante que um orçamento de geração aumentado sobreviva sem uma segunda preparação padrão. O `VeroScriptCppAotHelloTests` nativo compara corpos virtuais gerados, corpos genéricos separados e escopos de declaração/implementação. O consumidor do SDK verifica cabeçalhos instalados, registro de processadores e APIs de Session/AOT.

## Transpilação de projeto e transações de arquivo

`VeroScriptCppTranspilerTests` verifica fronteiras finais de módulo, escopo de implementação, despacho virtual, padrões e diagnósticos de arquivo original. `VeroScriptCppTranspilerNativeTests` compila e executa o pipeline de projeto C++ → VeroScript → C++. `VeroScriptCppFrontendTests` cobre rejeição explícita de sintaxe não suportada, caminhos normalizados, identidades de hard link e proteção contra colisões antes das gravações. Análise em lote, proteção de entrada da CLI e transações de saída compartilham `FFilePathSet`; identidades físicas indisponíveis mantêm as verificações de alias anteriores.

## Portões de integração de host de terminal

`VeroScriptCppConsoleTests` verifica capacidades de terminal, saída de texto exata e agrupamento de `print`, negação de permissão, falhas de callback do host, restauração de estilo/cursor após erros de runtime e esgotamento de instruções, chamadas repetidas de Session e fluxos de saída simples em VM, Mixed e um backend JIT real. Comparações nativo/VM em `VeroScriptCppAotHelloTests` verificam a ordem de avaliação dos argumentos de cor e cursor, incluindo efeitos colaterais antes da falha de validação. O `CppMinimal/main.cpp` do SDK preparado verifica a interface pública do host e a restauração após a execução. Execute esses portões quando o contrato de terminal mudar.

O portão nativo também verifica pontos de entrada com e sem argumentos de linha de comando: falhas de adaptador, exceções padrão e não padrão e fluxos de diagnóstico com falha devem retornar falha e concluir a limpeza.

Os portões de worker também verificam que exceções padrão e não padrão durante a construção da guarda de terminal falham a tarefa e que a restauração do terminal é concluída antes que a conclusão da tarefa seja relatada.

## Portões de avaliação e referência AOT

Comparações nativo/VM em `VeroScriptCppAotHelloTests` cobrem ordem e conversões de argumentos para chamadas comuns, genéricas, de extensão e de construtor, instantâneos de valor, parâmetros `ref`, operadores de curto-circuito, atribuição composta e inicialização de chamáveis globais. Valores de função são avaliados após os argumentos, correspondendo à VM; receptores de instância são avaliados primeiro. Referências indexadas devem permanecer válidas quando argumentos posteriores aumentarem ou revincularem um contêiner, e a conversão de índice inválida deve falhar antes dos efeitos colaterais de argumentos subsequentes. Expressões escalares puras permanecem diretas; argumentos de valor capturados são movidos para chamadas para evitar uma cópia extra.

Testes de regressão de atribuição também verificam que o resultado permanece um valor após a destruição de um receptor salvo. Gravações indexadas simples restauram o contêiner salvo para sua variável ou campo original; índices lineares aninhados e globais qualificadas resolvem seu caminho de armazenamento atual. A revinculação do lado direito deve preservar os mesmos aliases e identidade de objeto que a VM. Verificações de limites para atribuição indexada simples ocorrem após os efeitos colaterais do lado direito, enquanto a conversão de índice de caminho de referência ocorre antes deles. Gravações indexadas escalares sem conversões permanecem diretas para evitar copiar um array nativo.

O consumidor `CppMinimal` implanta a biblioteca padrão e os ativos de localização do Core SDK correspondente ao lado do executável em todas as compilações, incluindo compilações que não revinculam. A implantação deve reparar arquivos ausentes e atualizar ativos do SDK alterados tanto nos geradores Visual Studio quanto Ninja/Make.

Consulte [AOT C++ — Retornos por referência e tempo de vida de avaliação](../../User/pt-BR/aot.md#reference-return-lifetime).

Aliases indexados persistentes e retornos por referência indexados exigem caminhos de armazenamento gerenciados. Referências persistentes obtidas de receptores de valor temporários também exigem proprietários gerenciados. Esses casos são explicitamente rejeitados pelo AOT; use o backend VM.

Campos implícitos de struct recebem os padrões de campo do script, incluindo tipos de campo genéricos e arrays fixos. A inicialização do armazenamento não executa o corpo do construtor da struct.

O portão nativo verifica aliases de campo local retidos, tempos de vida de receptores sem argumentos, avaliação única de destinos de atribuição por referência e estouro e estreitamento de referência numérica. Testes de emissão exigem rejeição explícita de receptores com limpeza e aliases locais retornados. Definições de membros, destrutores, campos estáticos e templates abertos seguem layouts completos de tipo e declarações de acessadores globais; o portão nativo cobre acesso global antecipado e membros e campos estáticos de templates restritos.

O portão também verifica aliases de campo diretos e aninhados, referências em inicializadores `for`, receptores de membro e capturados, campos genéricos e armazenamento padrão de campos de struct. Testes de emissão rejeitam armazenamento indexado persistente e aliases de receptor de valor temporário. Verificações recursivas de limpeza capturam nomes de tipo antes de consultas que podem registrar especializações genéricas.

## Compilar, instalar e testar o host C++ compartilhado

<a id="shared-host-build"></a>

A compilação completa de código-fonte para desktop pode optar por `VeroScriptCppHost` no Windows, Linux ou macOS. `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY` tem padrão `OFF` e requer o alvo `VeroScriptBytecodeVm`. Compile a partir da raiz do repositório e use um prefixo de instalação gravável.

```sh
cmake -S . -B build/cpp-host -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_VM_BACKEND=ON -DVEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON
cmake --build build/cpp-host --config Release --target VeroScriptCppHost
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptExecutionContract
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptCppHost
ctest --test-dir build/cpp-host -C Release -R '^VeroScriptCppHostInstalledTests$' --output-on-failure
```

`VeroScriptCppHostConfig.cmake` exige a versão exata do SDK de `VeroScriptExecutionContract`. A fábrica verifica a ABI de extensão nativa mais o ID de layout do host C++ antes de acessar o host. Mantenha os componentes de host, provedor e biblioteca provenientes da mesma compilação. Em uma compilação nativa com `BUILD_TESTING` habilitado, `VeroScriptCppHostInstalledTests` instala os dois componentes em seu prefixo de teste e compila um host separado e um provedor somente de cabeçalhos. Ele verifica rejeição de ABI, registro, execução de script e tempo de vida do provedor após a liberação da sessão.

O empacotador de desktop prepara as exportações do host compartilhado e o contrato de execução correspondente no componente `Runtime` C++ quando a compilação habilita a opção. O empacotamento nativo verifica um consumidor independente em relação a esse prefixo preparado. O montador cruzado verifica a imagem de destino e as importações CMake realocáveis, com a verificação de runtime de destino registrada separadamente. Pacotes C++ móveis desabilitam explicitamente o host compartilhado e omitem seus cabeçalhos e binários.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/build-and-tests.md) · [de-DE](../de-DE/build-and-tests.md) · [es-ES](../es-ES/build-and-tests.md) · [fr-FR](../fr-FR/build-and-tests.md) · [it-IT](../it-IT/build-and-tests.md) · [ja-JP](../ja-JP/build-and-tests.md) · [ko-KR](../ko-KR/build-and-tests.md) · [pt-BR](build-and-tests.md) · [ru-RU](../ru-RU/build-and-tests.md) · [zh-CN](../zh-CN/build-and-tests.md) · [zh-TW](../zh-TW/build-and-tests.md)
