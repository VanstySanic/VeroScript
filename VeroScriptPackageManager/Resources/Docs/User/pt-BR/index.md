# Instalar e gerenciar pacotes de extensão

Uma fonte explícita na raiz do projeto também restringe dependências transitivas de mesmo nome que omitem uma fonte. Suas restrições de versão e resumo continuam se aplicando; fontes explícitas conflitantes continuam sendo erros. Portanto, a instalação offline de protocolos declara explicitamente o arquivo local `vs-network` antes de instalar `vs-http` ou `vs-websocket`.

`veroscript-project.json` armazena dependências do projeto, habilitação de pacotes e configuração. A raiz da distribuição contém `veroscript-package.json`; grafos de compilação usam `veroscript-build.json`. Cada arquivo é validado em relação ao seu próprio formato e esquema.

Use o gerenciador de pacotes opcional para instalar bibliotecas de script, recursos e extensões nativas em um projeto explícito ou Runtime/Core SDK. Uma distribuição são dados ZIP nomeados `.vspkg` ou `.zip`, com `veroscript-package.json` em sua raiz. Ela é distinta de uma biblioteca de script `.vslib`, uma aplicação `.vsapp` e um cache `.vsbc`.

## Selecionar o ambiente

Os comandos usam o diretório de inicialização como raiz do projeto. `--path` seleciona outro projeto; `--root` seleciona o Runtime/Core SDK verificado da CLI em execução, e `--root --path` seleciona outro componente verificado. Caminhos relativos usam o diretório de inicialização. O armazenamento de projeto/SDK usa `.veroscript/packages` por padrão; o armazenamento de Runtime usa `Packages` por padrão. Não há escopo de instalação de usuário, mesclagem implícita nem instalação automática durante a execução de scripts.

## Comandos

```sh
veroscript env --json
veroscript install ./library.vspkg --path ./app
veroscript install --path ./app --locked --offline
veroscript list --path ./app --json
veroscript show example-math --path ./app
veroscript disable example-math --path ./app
veroscript enable example-math --path ./app
veroscript verify --path ./app
veroscript uninstall example-math --path ./app
veroscript clean --path ./app
veroscript pack ./library --output ./library.vspkg
veroscript --path ./app ./app/main.vs
veroscript deploy --path ./app --output ./deployment
```

`install` resolve e instala; `--locked` preserva a trava e `--offline` proíbe acesso à rede. Artefatos remotos exigem seu cache completo; fontes de arquivos locais ainda devem existir. Um instantâneo de diretório travado existente pode sobreviver à remoção de sua fonte original. `--upgrade` seleciona novas versões e não pode ser combinado com `--locked`. `list`/`show` inspecionam; `verify` verifica integridade; `disable` retém arquivos e travas de versão, mas não pode quebrar dependências ativas; `enable` restaura a seleção. `clean` remove apenas gerações próprias não referenciadas sem concessões ativas.

`pack` não sobrescreve uma saída existente. Use um novo caminho de saída ou mova o arquivo antigo antes de gerar sua substituição.

## Atualização, desinstalação e instalação repetida

```sh
veroscript install example-math --path ./app --upgrade
veroscript install --path ./app --upgrade
veroscript uninstall example-math --path ./app
```

O primeiro comando reconsidera a dependência raiz nomeada; o segundo reconsidera todo o grafo de dependências. Não há um subcomando `update` separado. `--upgrade` respeita as restrições de versão e a fonte declaradas, e não pode ser combinado com `--locked`. Adicionar uma dependência de registro sem versão fixa inicialmente sua versão exata selecionada; altere o requisito ou instale explicitamente `name@version` para ir além dessa fixação. Uma dependência de diretório/arquivo local continua usando essa fonte local. Os [exemplos locais](../../../Examples/README.md) demonstram ambos os comandos de atualização sem exigir um registro.

Sem `--upgrade`, a instalação prefere uma versão travada ainda válida e reutiliza conteúdo de pacote idêntico. Alterar requisitos, fontes ou conteúdo local pode exigir uma resolução diferente. A instalação repetida ainda cria uma nova geração e executa novamente ações de instalação, processadores confiáveis e ganchos permitidos; não é uma operação que pula todo o processamento quando o pacote existe. Ganchos ainda exigem `--allow-hooks` para cada invocação. `--locked` restringe o resultado da trava e `--offline` proíbe acesso à rede; nenhum dos dois suprime o processamento de instalação.

`uninstall` aceita dependências raiz declaradas. Ele remove o requisito raiz e poda dependências não mais necessárias às raízes restantes, preservando dependências compartilhadas. Remova ou atualize uma raiz dependente em vez de desinstalar por nome uma dependência exclusivamente indireta. Gerações de instalação não referenciadas podem ser recuperadas separadamente com `clean` assim que não restarem concessões ativas.

Ao resolver uma instalação destravada, o solucionador pode tentar outro candidato que satisfaça as restrições se a lista de pacotes de uma dependência for confirmada como ausente por seu registro, ou se a lista estiver ausente do cache offline. Se nenhuma solução restar, o diagnóstico de lista ausente identifica o pacote, a fonte e a cadeia de dependências. Uma falha de transporte ou um arquivo ausente continua sendo um erro. `--locked` exige a identidade de pacote registrada e falha se seus dados obrigatórios estiverem indisponíveis.

<a id="retarget-upgraded-core"></a>

Para atualizar a partir de um formato de pacote mais antigo, prepare um diretório de projeto novo, como `./app-new`. Copie o código-fonte, os ativos obrigatórios, `veroscript-project.json` e qualquer `veroscript-build.json`. Mantenha `veroscript.lock`, `.veroscript/` e implantações geradas no ambiente antigo. Na configuração do projeto copiada, atualize fixações de versão antigas e fontes locais para apontar para pacotes no formato `0.2.1` que correspondam aos requisitos de alvo e compilação do Core do novo Runtime. Se o projeto definir um `packageManager.directory` personalizado, use um novo diretório para a nova cópia.

A partir do diretório pai, use o novo Runtime. Se houver várias instalações no `PATH`, use o caminho completo do novo executável nos comandos abaixo. Verifique se `--version` relata a versão pretendida antes de executar `install`.

```sh
veroscript --version
veroscript install --path ./app-new
veroscript verify --path ./app-new
```

A primeira instalação cria um novo arquivo de trava e estado de instalação. Se você distribuir um instantâneo de implantação, regenere-o com `veroscript deploy --path ./app-new --output ./deployment-new`, usando um novo diretório de saída.

Use o comando a seguir para redirecionar um ambiente cujos dados de pacote já usam os formatos atuais.

Após alterar a versão ou compilação do Core no mesmo sistema operacional, arquitetura e ambiente, execute `veroscript install --path ./app` usando o novo Runtime. Uma instalação bem-sucedida revalida as dependências e atualiza a trava para aquele Core. Arquivos compatíveis podem ser reutilizados com seus resumos existentes. Omita `--locked` nesta operação porque ele exige o alvo original. Use um arquivo de trava separado para um alvo diferente.

## Executar e implantar

Execução/verificação/avaliação/REPL/watch, empacotamento de bytecode e AOT de código-fonte suportado consomem o ambiente instalado selecionado. Sem seletores explícitos, execuções de script descobrem um projeto a partir da entrada, avaliação/REPL a partir da inicialização e então recuam para o componente em execução. A integração LSP/DAP/Interop é específica do adaptador; essas interfaces não compartilham automaticamente os seletores de pacote da CLI. O DAP rejeita seletores explícitos não suportados. O AOT ainda exige as pontes nativas do alvo.

`deploy` exige um novo diretório de saída e copia o fechamento habilitado de dependências de runtime, recursos, licenças e o instantâneo de carregamento portável. Dependências exclusivas de compilação/desenvolvimento são excluídas. Sua aplicação/`.vsapp` é fornecida separadamente. A instalação entre alvos valida e copia dados de destino sem executar bibliotecas de destino; cada plataforma exige sua própria aceitação.

Para exportar um alvo estrangeiro instalado, passe seu descritor de alvo exato para `deploy --target <file>` ou chame `FInstalledEnvironment::DeployForTarget`. A exportação valida e copia o fechamento como dados. Carregar uma implantação para execução ainda exige um alvo de host correspondente.

## Configuração, falhas e idioma

`recovery-conflict` significa que um arquivo de gerenciamento difere de ambos os valores registrados em uma transação interrompida. Ele é preservado com `transaction.json`; uma reversão bloqueada pode relatar `recovery-required`. Faça backup do arquivo em conflito e resolva o diário retido antes de tentar novamente. Não exclua simplesmente o diário.

`--packages-dir`, `--cache-dir` e `--lockfile` substituem explicitamente o armazenamento. Não realoque uma instalação existente editando seu caminho de armazenamento; reinstale em um novo ambiente ou implante-o. `environment-changed` preserva edições concorrentes: releia e tente novamente. `layout-conflict` significa que caminhos de estado/trava/propriedade se sobrepõem. `restart-required` significa que uma implementação nativa ativa não pode coexistir com a substituição.

`--lang` de pacote e `--fallback-lang` repetível selecionam o texto de exibição do pacote independentemente da localidade de diagnóstico do compilador. Diagnósticos integrados do gerenciador de pacotes atualmente carregam mensagens em inglês e campos de código estáveis; tome decisões com base no código, não no texto de exibição traduzido. `--json` mantém resultados legíveis por máquina separados das mensagens. Comandos de pacote ficam indisponíveis em compilações que desativam o gerenciador opcional.

[Criar distribuições](authoring.md) · [Consumir ambientes instalados em C++](embedding.md)

## Instalar uma lista de dependências

```sh
veroscript install -r requirements.txt
veroscript install --requirement "config/dependencies.txt" --path ./app
veroscript install -r requirements.txt --root
veroscript install -r requirements.txt --locked --offline
```

`-r FILE`, `-rFILE`, `--requirement FILE` e `--requirement=FILE` são opções repetíveis exclusivas de instalação. Elas podem acompanhar argumentos individuais de pacotes. O nome do arquivo é arbitrário; nenhum sufixo `.txt` é obrigatório. Caminhos de arquivo na linha de comando resolvem a partir do diretório de inicialização, independentemente de `--path` / `--root`. Dentro de uma lista, listas aninhadas e distribuições locais resolvem a partir do diretório do arquivo contêiner. Caminhos absolutos, caminhos UTF-8 e espaços são suportados; coloque entre aspas caminhos que contenham espaços ou caracteres de comentário. Barras invertidas em caminhos do Windows entre aspas permanecem literais; barras normais também funcionam.

Exemplo de lista UTF-8 (LF/CRLF e um BOM UTF-8 opcional são aceitos):

```text
# Registry requirements use VeroScript versions.
gui==0.1.1
math >= 0.1.1, < 0.2.0 # both comparisons apply
widgets@0.1.1-beta.1
-r "lists/common.txt"
"../archives/local library.vspkg"
tools @ "../tools"
assets @ https://example.com/assets/download
```

Cada linha lógica contém uma dependência ou uma inclusão local `-r` / `--requirement`. Linhas em branco e comentários `#` são ignorados; comentários inline exigem espaço em branco antes de `#` fora de aspas. Uma barra invertida final sem escape une a próxima linha física com um espaço; comentários são removidos depois. Nomes de pacotes repetidos fazem interseção dos requisitos de versão; fontes/configurações explícitas divergentes falham em vez de sobrescrever silenciosamente uma entrada anterior. Referências diretas nomeadas verificam o nome real do manifesto do pacote. Fontes locais relativas são realocadas em relação ao `veroscript-project.json` do projeto selecionado; hashes resolvidos de URL/arquivo são registrados normalmente. Dependências existentes do projeto são retidas, e entradas explícitas da lista atualizam os requisitos raiz correspondentes. Todas as entradas usam uma única resolução de dependências e transação de instalação. `--locked`, `--offline`, `--upgrade` e ganchos opcionais mantêm sua semântica usual. Um lote com falha não confirma um conjunto parcial de dependências. Edições concorrentes nas listas de entrada invalidam a confirmação pendente.

Os operadores de versão são `==` / `=`, `<`, `<=`, `>` e `>=`; comparações separadas por vírgula ou espaço em branco significam E lógico (`AND`). `name@<requirement>` também aceita a sintaxe existente do VeroScript, incluindo `name@*`. Um nome simples retém um requisito de projeto existente; uma nova raiz de registro sem versão é fixada na versão selecionada. `name @ <path-or-URL>` usa espaços em branco ao redor de `@` e seleciona uma fonte direta. Caminhos sem barras devem usar `./directory` ou aspas para distingui-los de nomes de pacotes.

Este é um formato de lista de dependências do VeroScript inspirado no pip, usando nomes e versões de pacotes VeroScript. Extras específicos de Python, marcadores de ambiente, instalações VCS/editáveis, arquivos de restrições, `~=`, `!=` e opções do pip não são aceitos. Inclusões devem ser arquivos locais; o conteúdo da lista não expande variáveis de ambiente, `~`, escapes de shell ou globs. Configure registros, espelhos, credenciais e permissões de instalação por meio das opções existentes de CLI/host. Ciclos de inclusão, UTF-8 malformado e sintaxe inválida produzem diagnósticos de arquivo/linha. Leituras, profundidade/contagem de inclusões, contagem de entradas, metadados agregados, cancelamento e prazos usam os limites existentes do cliente. O arquivo de requisitos é uma entrada explícita; o `install` comum continua usando `veroscript-project.json` e não descobre listas de texto automaticamente.

### Exemplo offline

Copie o diretório `library` do [exemplo local de pacote](../../../Examples/README.md) para `workspace/vendor/library`. Crie os dois arquivos abaixo e execute os comandos a partir de `workspace`. O resultado lista `example-math`; os requisitos são salvos no `veroscript-project.json` e no arquivo de trava da aplicação selecionada.

`workspace/requirements.txt`:

```text
# Local package list
-r lists/local.txt
```

`workspace/lists/local.txt`:

```text
"../vendor/library"
```

```sh
mkdir app
veroscript install -r requirements.txt --path ./app --offline
veroscript install --requirement=requirements.txt --path ./app --locked --offline
veroscript list --path ./app --json
```

Ciclos de inclusão, codificação inválida e violações de limites de recursos são rejeitados. Diagnósticos relatam o arquivo-fonte e a linha física inicial quando disponíveis. `requirements-changed` significa que uma lista mudou antes da confirmação; releia os arquivos e tente novamente.

Para uma entrada explícita de URL, `--locked` ou `--offline` reutiliza um resumo já registrado para a mesma URL (e nome do pacote, para uma referência nomeada). Bytes em cache ainda são verificados; uma URL desconhecida ou alterada não pode emprestar a identidade em cache de outra URL. Uma repetição offline exige tanto os requisitos salvos do projeto quanto o conteúdo completo e verificado do arquivo.

Uma instalação incompleta retorna `recovery-required`, inclusive quando a primeira transação parou antes de criar registros de projeto/estado; use uma operação explícita de gravação de pacote para recuperá-la. Um diário `committed` válido e totalmente aplicado não bloqueia a leitura. `combine-processing` significa que a saída gerada ou carregadores nativos foram preparados para dependências/configuração diferentes: instale o grafo de pacotes desejado em um único ambiente. `pack` nunca substitui uma saída existente, incluindo uma criada concorrentemente.

O armazenamento de pacotes e os arquivos de gerenciamento rejeitam links simbólicos e entradas especiais. O macOS permite os aliases de sistema de propriedade do root `/tmp`, `/var` e `/etc` somente com seus alvos esperados `/private/...`, de modo que um projeto temporário comum ou cache possa usar esses ancestrais. Entradas de arquivos de pacotes e links abaixo do armazenamento selecionado mantêm suas regras de rejeição existentes.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md) · [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
