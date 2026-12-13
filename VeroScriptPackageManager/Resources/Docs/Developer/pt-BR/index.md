# Manutenção do gerenciador de pacotes

O cliente é responsável por aquisição, manipulação de ZIP, resolução, recibos, transações, publicação e composição de ambiente. O Core é responsável pelos contratos resolvidos de módulos/recursos/nativos e permanece independente de HTTP/arquivos/resolução. Os servidores são responsáveis por contas, autorização, armazenamento imutável de artefatos, políticas e indexação.

## Compilação e propriedade

Desktop usa `VEROSCRIPT_BUILD_PACKAGE_MANAGER=ON` por padrão; compilações embarcadas/móveis/Wasm/somente Python usam desativado por padrão. Mantenha localmente a propriedade e as licenças de `curl`, `miniz`, `nlohmann/json` e `PicoSHA2` estáticos fixados. `VEROSCRIPT_PACKAGE_MANAGER_USE_SYSTEM_CURL` ou um alvo `CURL` existente exige CURL 7.85+ e dependências de implantação correspondentes. O código-fonte empacotado do curl é fixado por SHA-256.

O componente de instalação `VeroScriptPackageManager` exporta cabeçalhos, bibliotecas, esquemas, identidades de dependência e avisos legais. Exemplos e README não são instalados; publique a documentação localizada por meio de `Resources`. Com curl empacotado, instale também seu componente de compilação; o empacotamento do Core SDK executa ambas as etapas. O empacotamento oficial então finaliza a dependência na versão publicada do Core SDK e no SHA-256 da biblioteca Core realmente preparada, inclusive após remoção de símbolos (`stripping`); verificar apenas a versão nativa do produto ou um hash de compilação anterior é insuficiente. O consumidor externo do Core SDK também cria o transporte HTTP para que as dependências de vinculação ZIP/HTTP do gerenciador de pacotes sejam exercitadas. Preserve a mensagem de diagnóstico em inglês da API de código-fonte e o contrato estruturado de código independentemente dos instantâneos de exibição de pacotes.

<a id="native-module-compatibility"></a>

## Compatibilidade de módulos nativos

Um pacote nativo dinâmico pode declarar `target.abis["native-extension-compat"]` e `requires.core`. O `coreBuild` da entrada registra a compilação do Core usada para produzir o binário. O carregador verifica a ABI real do host e a entrada verificada do pacote. Um `target.coreBuild` declarado fixa a compilação do host. Carregamentos diretos de biblioteca e registros estáticos exigem a compilação correspondente do Core.

Declare as versões suportadas de cada dependência em `dependencies.<name>.version`. Para um alvo que precisa de uma dependência nativa específica, registre o SHA-256 do arquivo da dependência direta em `extensions["veroscript.native-dependencies"]`. Instalação, composição de ambiente e implantação validam a identidade do arquivo selecionado.

Após atualizar o Core na mesma plataforma, `install` revalida o grafo e confirma uma trava atualizada. Arquivos compatíveis mantêm suas versões e resumos. `--locked` exige o alvo registrado na trava original.

## Transações e tempo de vida

Prepare instantâneos de código-fonte e dados gerados, depois publique conteúdo imutável e confirme requisitos/trava/estado/propriedade com diários recuperáveis. A pré-confirmação revalida todas as entradas de planejamento e a identidade de armazenamento; preserve edições externas e rejeite planos obsoletos. Recuperação e reversão não devem herdar um token já cancelado. Um leitor deve rejeitar uma transação incompleta.

Cada geração mantém uma concessão de arquivo entre processos. `clean` verifica recibos, todas as configurações de alvo, propriedade, conteúdos e concessões ativas; preserve arquivos alterados/estrangeiros. A recuperação pode coletar gerações órfãs publicadas somente com recibos próprios completos e metadados de concessão. Hosts gerenciam separadamente áreas de preparação abandonadas. Callbacks são acessos emprestados síncronos; evite reentrada no mesmo ambiente. Implementações nativas retêm concessões de instantâneo/módulo até os destrutores finais.

A reprodução de transação valida todo o diário (destinos permitidos exclusivos, dados string/nulos e orçamentos por registro) e os bytes atuais dos arquivos antes de gravar. Cada arquivo deve ser igual ao valor `old` ou `new` do diário; outro conteúdo retorna `recovery-conflict` e retém o diário e a edição externa. A reprodução verifica novamente em cada gravação e pula valores já restaurados. Se a reversão não puder prosseguir, `recovery-required` preserva a transação pendente. Faça backup das edições externas, restaure um valor registrado correspondente, conclua a recuperação e reaplique as edições. `JournalRecoveryTests` cobre confirmações parciais, reversão, arquivos ausentes, logs malformados, caminhos duplicados e edições durante a aplicação.

## Compilação de ganchos

`PackageInstallProcessing.cpp` usa os serviços públicos de compilação, controle de análise e VM do Core. `FLimits.HookConstantEvaluationLimits` é passado para `FCompileOptions.ConstantEvaluationLimits` em toda compilação de pré-verificação/execução; trata-se de política do host, não de JSON de pacote ou campo de arquivo de trava. Limites de trabalho, profundidade de chamada, profundidade de expressão e memória devem ser positivos; cache zero é suportado. Mantenha a compilação sob o prazo/cancelamento da operação de pacote preservando o observador de análise e o diagnóstico de cancelamento do chamador. Políticas de instrução, tempo, memória e numéricas de tempo de execução permanecem independentes. `ConstantHookTests` cobre importações de código-fonte e biblioteca binária, ramos descartados genéricos, constantes `uint64` exatas, limites, cancelamento único, nova tentativa sem cache e desinstalação transacional.

## Verificação

Compile `VeroScriptPackageManagerTests` e execute `VeroScriptPackageManagerCliTests` mais `VeroScriptPackageManagerSdkTests`. Cubra fontes imutáveis, caches offline, resolução de alvos, uso opcional, arquivos e nomes, credenciais com escopo, validação de idioma/formato, entradas tipadas/secretas, orçamentos de gancho, transações interrompidas, edições concorrentes, concessões de limpeza, análise/registro estático/dinâmico nativo, JIT explícito e fechamentos implantados. Execute o consumidor do SDK instalado contra um Core incompatível como caso negativo; aceitação em plataforma/dispositivo permanece separada.

```sh
cmake -S . -B build/package-manager -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_PACKAGE_MANAGER=ON
cmake --build build/package-manager --config Release --target VeroScriptPackageManagerTests VeroScriptCli
ctest --test-dir build/package-manager -C Release --output-on-failure -R VeroScriptPackageManager
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

[Protocolo de registro](registry-protocol.md) · [Usuário](../../User/pt-BR/index.md) · [Esquemas](../../../Schemas) · [Exemplos](../../../Examples)

## Arquivos de lista de dependências

`PackageRequirements.cpp` expande argumentos posicionais de instalação e `FRequest.RequirementFiles` antes da mutação do ambiente. Preserve a validação UTF-8, detecção de ciclos de inclusão, diagnósticos de arquivo/linha inicial e os orçamentos `MaxManifestBytes`/`MaxMetadataBytes`/`MaxFiles`/`MaxDependencyDepth`/`MaxEdges`. Mescle restrições repetidas apenas com origem/configurações compatíveis. Retenha hashes de entrada e verifique-os novamente antes da confirmação; uma edição concorrente retorna `requirements-changed`. O conteúdo dos arquivos não pode habilitar ganchos nem alterar a política de registro. Cubra opções curtas/longas da CLI, solicitações C++, caminhos locais aninhados e entre aspas, resolução com restrições de registro e reprodução travada/offline. Campos de protocolo e valores de código de diagnóstico permanecem estáveis; entradas de arquivo são entrada do usuário e não catálogos de localização.

## Serviço de lista de dependências

`FRequest.RequirementFiles` expõe o mesmo serviço exclusivo de instalação que `-r` / `--requirement` da CLI. Caminhos relativos de nível superior exigem `Environment.WorkingDirectory`; caminhos aninhados usam seu arquivo contêiner. `Private/PackageRequirements.cpp` analisa entradas antes de gravações de gerenciamento e limita leituras UTF-8, inclusões, entradas e metadados agregados por meio de `FLimits` / `FWork`. Hashes de código-fonte são verificados antes da confirmação da instalação; listas inalteradas não precisam ser distribuídas com um projeto travado porque dependências e fontes canônicas são armazenadas em `veroscript-project.json` / `veroscript.lock`. Usar `-r` explicitamente novamente exige que as listas selecionadas e as fontes de arquivos locais continuem disponíveis. Nenhuma alteração no Core, endpoint de registro ou versão de formato é necessária. Inclua os [casos de lista de dependências](../../User/pt-BR/index.md) na aceitação de biblioteca, CLI e SDK instalado.

## Integridade de ambiente e saída

A seleção somente leitura rejeita uma primeira instalação interrompida mesmo quando nenhum registro de projeto/estado existe. Um diário `committed` remanescente só é legível após validar sua identidade, destinos e cada arquivo atual contra `new`; leitores nunca o removem. Orce a fase mais longa do diário antes da primeira gravação.

A atualização online trata `signatures` de artefato como metadados imutáveis de trava. `pack` e `deploy` publicam saída preparada atomicamente sem substituir um destino existente. Arquivos podem usar um fallback seguro de hard link; diretórios exigem suporte nativo de renomeação sem substituição. Operações não suportadas falham sem fallback de sobrescrita.

A composição usa as arestas de dependência verificadas do instantâneo, incluindo grafos de implantação com dependências somente de compilação omitidas. Pacotes processados exigem configuração correspondente e o contexto completo de dependências selecionadas. Carregadores nativos sem processamento de instalação exigem identidades imutáveis correspondentes apenas para os provedores de biblioteca externa que realmente referenciam. Caso contrário, retorne `combine-processing` e instale o grafo desejado em conjunto. Dependências de script não relacionadas não invalidam um carregador.

Implantações retêm a configuração de cada pacote tanto em seu valor de pacote quanto no instantâneo do projeto, inclusive quando reutilizadas como sobreposição. Diretórios de saída de implantação aceitam separador final. `list` e `show` rejeitam uma primeira instalação interrompida mesmo antes da criação do estado. Antes da confirmação, verifique cada registro de gerenciamento gravado e retido sem callbacks adicionais do host, mantendo o prazo original. A reversão preserva edições externas; conflitos com registros gravados retêm o diário de recuperação.

## Integração com aplicação e compilação

`VeroScriptPackageRuntime` exporta carregamento de ambiente congelado, registro de recursos/nativos e consumo de implantação sem curl, resolução, instalação, ganchos ou publicação. O gerenciador completo vincula-o. O decodificador opcional de artefatos do Core pode ser fornecido via `FClientOptions.ArtifactDecoder` para confiança de arquivos e via `FCoreEnvironmentOptions.ArtifactDecoder` para importações de bibliotecas protegidas. Chaves nativas e callbacks nunca são serializados em travas. O consumo de arquivos assinados sem um serviço de confiança correspondente falha. Uma política de assinatura obrigatória configurada também rejeita entradas não assinadas. Acertos de cache estão sujeitos a essa mesma verificação antes da extração.

A implantação exporta uso de runtime por padrão; aplicações em código-fonte retêm explicitamente uso de runtime e compilação. Publicação de implantação e consumidores cooperam por meio de `AcquireDeploymentDirectoryLease`; publicadores devem deter uma concessão exclusiva para substituição, e consumidores retêm concessões compartilhadas. Vínculos/recursos nativos retêm seus proprietários imutáveis de ambiente. `Build::FServices` fornece ambos os callbacks `Deploy` e `LeaseDeployment`, nunca invoca instalação como fallback.

### Alterações no backend de registro para distribuições assinadas

Endpoints existentes permanecem inalterados: busca, detalhes de pacote/versão, download de artefato, alocação de upload/PUT e publicação por acréscimo. Adicione `signatures` opcional de artefato com o array não vazio comum de no máximo 16 registros. Cada registro vincula o tipo `distribution`, o SHA-256 final do arquivo, o comprimento decimal canônico em bytes, o algoritmo e o ID/versão da chave pública. O mesmo array é enviado na alocação de upload e na publicação, retornado em registros de artefatos de versão, persistido em registros de recuperação/trava e preservado em espelhos. Nenhuma chave privada é enviada. Assinaturas omitidas são diferentes de um array nulo/vazio inválido.

O servidor deve calcular ele mesmo o comprimento/resumo do arquivo, validar a estrutura do registro e a vinculação de assunto, preservar os registros exatamente e manter imutáveis digest/length/manifest/target/requirements/signatures de um artefato existente. O acréscimo na mesma versão ainda exige metadados de pacote idênticos e alvos disjuntos, rejeita sobreposição atomicamente e usa a chave de idempotência existente. A confirmação de recuperação inclui assinaturas; descartá-las ou substituí-las não é uma confirmação bem-sucedida. Autenticação/autorização de publicador permanece independente da confiança de assinatura do cliente. Backends não suportados devem rejeitar o campo opcional claramente em vez de descartá-lo silenciosamente. Contêineres de distribuição de instalação continuam sendo ZIP padrão; contêineres de aplicação não são aceitos implicitamente pelo registro.

CLI: `veroscript install name --application-options /absolute/trust-options.json` configura o serviço nativo opcional. As opções do host usam o esquema Application e caminhos absolutos; `requireSignature` é uma política do consumidor. Arquivos locais usam `<archive>.sig.json`. Instalações diretas por URL não adivinham uma segunda URL de download para assinaturas; use metadados de artefato do registro ou baixe localmente o arquivo e seu sidecar fornecido explicitamente. Ganchos de instalação continuam autorizados separadamente.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md) · [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
