# Criar distribuições

`pack` lê `veroscript-package.json` quando presente. Caso contrário, lê `veroscript-project.json` e obtém os metadados de distribuição de `packageManager.distribution` (um objeto ou um nome de arquivo JSON relativo ao projeto). O empacotamento de projeto gera um `veroscript-package.json` separado no arquivo e exclui a configuração do projeto de origem. Filtros de arquivo devem incluir o manifesto de pacote gerado e cada entrada declarada.

## Manifesto e dependências

Mantenha `veroscript-package.json` na raiz do ZIP. Nomes usam de 2 a 64 letras/dígitos em minúsculas com hífens simples e excluem nomes reservados de dispositivos. Versões usam `major.minor.patch` com pré-lançamento opcional e sem metadados de compilação. Requisitos aceitam versões exatas ou interseções de comparação separadas por espaços em branco. O Runtime também valida caminhos, alvos, identidades e grafos completos de dependências; a validação de esquema por si só é insuficiente.

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

Dependências declaram uso `runtime`/`compile`/`development`. `--development` seleciona dependências de desenvolvimento; dependências opcionais exigem `packages.<name>.enabled=true`. Pré-lançamentos exigem um requisito explícito de pré-lançamento ou `--prerelease`. Um nome canônico de pacote tem uma versão e uma fonte em um ambiente. Apenas declarações raiz de runtime aplicáveis entram na implantação; instalação transitiva não concede permissão a uma dependência direta não relacionada.

## Recursos, entradas e texto de exibição

Exponha importações públicas por meio de `entries.modules` e grupos de recursos nomeados por meio de `resources`. Caminhos de pacote são caminhos relativos portáveis sem travessia, links ou aliases de dispositivo. Recursos opcionais ausentes diferem de arquivos ausentes/modificados de propriedade de recibo; falhas de integridade não devem ser tratadas como ausência comum.

Uma raiz de localização contém diretórios BCP 47 normalizados e uma linha de base JSON `en-US`. Traduções podem omitir chaves da linha de base, mas não podem adicionar novas, duplicar chaves entre arquivos nem alterar `formatId`. Strings simples são literais, incluindo chaves; mensagens formatadas usam explicitamente `pattern` e `formatId=vero.named`. Chaves de exibição padrão incluem `package.displayName`, `package.description`, `install.before`/`install.after` e `inputs.<name>.description`. Mensagens padrão nomeadas recebem `package.name` e `package.version`. Esses catálogos não alteram diagnósticos de script/compilador.

```json
{
	"package.displayName": "Demo Math",
	"install.after": {
		"pattern": "{package.name} {package.version}",
		"formatId": "vero.named"
	}
}
```

Entradas retêm tipos string, booleano, inteiro ou enum. Use `--input=name=<JSON>` para entrada comum e `--secret-env=name=ENV_NAME` para strings sensíveis. Segredos permanecem exclusivos da operação e não podem ser substituídos por modelos declarativos. Chaves qualificadas por versão `<package>@<version>.<input>` têm precedência sobre `<package>.<input>` e um nome simples. A CLI é não interativa por padrão.

## Processamento de instalação e limites

Ações declarativas de cópia/modelo gravam apenas na nova área gerada. Ganchos de script exigem `--allow-hooks` e uma função exportada não genérica `void entry(std::package::install_context)`. Eles usam recursos permitidos e gravações geradas; serviços de arquivo/ambiente/console/tarefa/endereço/relógio e registro nativo de pacotes não estão disponíveis. Cancelamento e orçamentos de VM são cooperativos, não uma sandbox de sistema operacional.

Padrões: 1.000.000 de instruções de gancho, 2.000 ms de tempo de gancho, 16 MiB por operação de serviço de texto de recurso, cota de buffer de gancho de 64 MiB e 65.536 bytes de exibição. Estes não limitam todo o heap. Ganchos recebem entrada tipada e um instantâneo de exibição independente. Processadores confiáveis personalizados são serviços de host com versões explícitas e identidades de implementação. Saídas geradas dependentes de configuração exigem reinstalação após alterações de configuração. `uninstall --skip-hooks` é uma opção explícita de recuperação que relata um aviso.

A compilação de ganchos usa os caminhos comuns do Core para `constexpr`, `if constexpr`, genéricos e importações de código-fonte/`.vslib`. Cada compilação compartilha um orçamento de avaliação constante: 1.000.000 de unidades de trabalho, 64 chamadas de profundidade, 256 níveis de expressão, 16 MiB de memória de avaliação e 8 MiB de cache por padrão. Hosts configuram `FLimits.HookConstantEvaluationLimits`; apenas `MaxCacheBytes` pode ser zero para desativar o cache. Compilação de pré-verificação e de execução, incluindo ganchos de desinstalação, usam a mesma política. A compilação observa o prazo total e o cancelamento da operação de pacote; o tempo limite de 2.000 ms da VM aplica-se separadamente à execução. Limites numéricos e de buffer continuam sendo políticas de tempo de execução.

## Registros e publicação

A CLI usa `https://veroscript.org/api` por padrão quando nem a configuração do projeto nem o arquivo de trava definem a fonte oficial. `--registry-api` substitui esse fallback; `packageManager.registries.official` configura uma fonte de projeto. Hosts de incorporação ainda configuram `FClientOptions.OfficialApi` ou uma fonte de projeto explicitamente. HTTPS verifica certificados; `--allow-http` é apenas uma escolha explícita de desenvolvimento. `--credential-env` lê o valor do cabeçalho `Authorization`, por exemplo `Bearer YOUR_TOKEN`, sem o nome de campo `Authorization:`. Sem `--credential-scope`, credenciais são limitadas a `--registry-api` ou à API oficial integrada; apenas URLs dentro desse escopo de origem/caminho recebem credenciais. Defina `--credential-scope` explicitamente para uma API de projeto ou espelho fora desse escopo. Nunca coloque credenciais em travas ou manifestos de código-fonte.

Um espelho configurado precisa de `trustedMirror=true`; `--mirror` autoriza apenas a fonte oficial para aquela invocação. `allowOriginFallback` é `false` por padrão. Redirecionamentos removem cabeçalhos sensíveis em mudanças de origem/escopo e nunca fazem downgrade de HTTPS.

## Publicar plataformas adicionais

Use `publish` para criar uma versão ou adicionar mais artefatos de plataforma a essa mesma versão. Todos os arquivos fornecidos devem ter o mesmo nome de pacote, versão, dependências e conflitos. Seus alvos de manifesto devem ser disjuntos entre si e em relação aos artefatos já publicados. Diferentes restrições de sistema operacional ou arquitetura podem distinguir plataformas; diferentes versões mínimas ou capacidades por si sós não podem. Um artefato portável sobrepõe todos os alvos.

IDs, bytes e metadados de artefatos existentes permanecem imutáveis. Um artefato idêntico é reutilizado sem outro upload; bytes alterados para um alvo existente exigem uma nova versão do pacote. Alterar apenas o nome do arquivo não cria um alvo diferente. Após um resultado de rede incerto, retenha os arquivos originais e o cache de publicação e tente novamente com os mesmos arquivos. O cliente verifica o registro antes de confirmar o sucesso.

Forneça cada arquivo apenas uma vez por comando; duas entradas com bytes de arquivo idênticos são rejeitadas mesmo se seus nomes de arquivo diferirem.

```text
veroscript install example-math@0.1.1
veroscript publish ./library.vspkg
veroscript publish ./gui-0.1.1-windows-x64.vspkg ./gui-0.1.1-linux-x64.vspkg
veroscript publish ./gui-0.1.1-macos-arm64.vspkg
veroscript install example-math@0.1.1 --registry-api=https://your-host/api/v1
```

[Esquema de pacote](../../../Schemas/veroscript-package.schema.json) · [Esquema de localização](../../../Schemas/veroscript-package-localization.schema.json) · [Manifesto de exemplo](../../../Examples/Local/library/veroscript-package.json)

<a id="native-package-targets"></a>

## Entradas nativas e pacotes CLI

Uma entrada nativa `compiler` pode declarar `sourceExtensions` e `analysisImports`. Definir `analysisSafe` como `true` exige vinculação dinâmica e extensões de código-fonte declaradas. Uma entrada `cli` pode listar comandos que compilam sem executar o programa de entrada em `commandLine.compileOnly`. Cada nome nessa lista também deve aparecer em `commandLine.commands`.

Entradas nativas exigem `id`, `path`, `linkage` e `roles` em `entries.native`. O campo `componentVersion` verifica a versão do descritor nativo; a análise de entradas `bindings`/`compiler` exige tanto ele quanto `catalog`. Strings de função suportadas são `bindings`, `compiler`, `provider` e `cli`; o conjunto de funções do manifesto deve corresponder ao descritor de biblioteca consultado.

Declare o sistema operacional, a arquitetura e o ambiente em `target.os`, `target.arch` e `target.environment`. Use `veroscript env --json` para inspecionar as informações de alvo do Runtime pretendido. Escolha um dos dois campos ABI de extensão nativa.

- Para um pacote de compilação exata, defina `target.abis["native-extension"]` e `target.coreBuild` para corresponder à compilação do host.
- Para um pacote dinâmico compatível, defina `target.abis["native-extension-compat"]` e um requisito específico de versão do Core em `requires.core`. Cada entrada nativa deve usar `linkage: "dynamic"` e incluir `componentVersion` e `coreBuild`. Esse `coreBuild` em nível de entrada identifica a compilação do Core que produziu a biblioteca. Para fixar também o host consumidor a uma compilação exata, defina `target.coreBuild`.

Uma entrada `cli` registra comandos/opções no serviço host da CLI. Uma vez que seu pacote esteja instalado e habilitado no ambiente selecionado, os comandos ficam disponíveis por seus nomes registrados; nenhum seletor de biblioteca é necessário. Desabilitar o pacote remove esses comandos da descoberta. Entradas somente CLI são ignoradas em análise e em hosts sem o serviço de CLI. Funções combinadas de `bindings`/`compiler` ainda exigem o catálogo de análise normal e a versão de componente. A instalação de pacotes valida os metadados comuns de artefato imutável e de carregador.

[Uso de comandos](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md)

Pacotes instaláveis oficiais do VeroScript usam o prefixo `vs-`, por exemplo `vs-asmjit`; seu ID de backend JIT continua sendo `asmjit`. O registro oficial reserva esse prefixo para publicadores oficiais autorizados. Pacotes locais ou de fonte privada com o mesmo prefixo não são automaticamente oficiais; a verificação de origem e de artefato continua sendo aplicada.

IDs de entrada nativa usam letras/dígitos ASCII em minúsculas separados por hífens simples, sem hífen inicial/final. O esquema aceita de 2 a 64 caracteres; um descritor nativo armazena 64 bytes incluindo seu terminador NUL, portanto use no máximo 63 caracteres para um módulo nativo real. O ID declarado deve ser igual ao descritor e a qualquer ID esperado. `entries.backends[].module` refere-se a um ID de provedor nativo declarado, não a um ID de serviço do host.

Cada entrada com a função `cli` declara seus comandos ou opções em `entries.native[].commandLine`. Use `commands` para nomes de comandos registrados e `options` para nomes simples de opções longas mapeados para um booleano. Use `true` para uma opção que recebe um valor e `false` para um sinalizador. Para anunciar nenhuma entrada de CLI, declare `"commands": []` ou `"options": {}`. A ajuda básica lê o manifesto. Um comando ou opção solicitado ativa sua entrada declarante. Um nome simples de comando tem precedência sobre um arquivo de mesmo nome. Use `./name` ou `-- name` para selecionar o arquivo explicitamente.

Uma entrada nativa que combina `cli` com `bindings` ou outra função obrigatória pode publicar um registrador adiado durante `Create` usando `Packages::IDeferredCommandLineExtensionService` de `VeroScriptPackageCommandLine.h`. Solicite `veroscript.cli.deferred` na versão `0.3.1` e forneça uma função mais o estado pertencente à instância nativa. O host de pacotes invoca a função uma vez quando seleciona a função CLI anunciada, mesmo se os vínculos já estiverem ativos. Mantenha a busca de serviço específica de CLI e o registro de descritor nessa função. Uma extensão carregada explicitamente pode recuar para o serviço `veroscript.cli` existente quando o serviço adiado estiver ausente.

### Distribuições oficiais de backend e GUI

Lançamentos de JIT e da base habilitada para scripts fornecem arquivos `.vspkg` instaláveis ao lado dos arquivos portáveis ZIP/tar existentes com um diretório de produto. Apenas um arquivo com `veroscript-package.json` na raiz é instalável. A instalação usa o projeto atual por padrão; `--path` aceita um caminho de projeto relativo ou absoluto e `--root` seleciona um ambiente Runtime/SDK.

```text
veroscript install ./vs-asmjit-0.8.1-win-x64.vspkg --path ./MyProject
veroscript --path ./MyProject --jit-backend asmjit --backend jit ./MyProject/main.vs
```

O adaptador GUI usa o serviço `veroscript.gui.tools` existente do host. Use uma CLI/Runtime correspondente habilitada para GUI ou um host de incorporação montado explicitamente com `GuiScript`. A instalação não incorpora GUI no Core puro. SDL3, RmlUi, Stb e FontBackend continuam sendo provedores instalados e selecionados independentemente. Dependências offline precisam de fontes de arquivos explícitas nas dependências do projeto ou nas entradas de comando.

## Entradas de backend e seleções reservadas

`entries.backends[]` exige `service` e `id`, usando a gramática de ID de pacote (2–64 letras/dígitos ASCII em minúsculas com separadores de hífen simples). `auto` e `none` são valores de seleção reservados e não podem ser IDs de backend. Escolha exatamente uma forma: `module` refere-se a uma entrada nativa declarada com a função `provider`, excluindo `path` e `contract`; ou `path` mais `contract` declara uma biblioteca VM/JIT dedicada, exclui `module` e exige que tanto `service` quanto `contract` sejam `vm` ou ambos `jit`. Validação de alvo nativo e ABI continua se aplicando. Em `services` do projeto, omitir `backend` herda a seleção automática; um valor explicitamente vazio ou `none` desativa, e `auto` solicita candidatos automáticos.

Hosts de aplicação reconhecem `--<service>-backend` antes dos argumentos do script. Pacotes podem adicionar aliases de nome longo em `entries.backendOptions` mapeando cada nome simples para seu ID de serviço, como `{"display-engine":"graphics"}`. Runtime e Launcher leem aliases do ambiente empacotado da aplicação, do ambiente selecionado explicitamente com `--path` ou do ambiente padrão descoberto a partir da aplicação externa. O alias e `--path` podem aparecer em qualquer ordem nos argumentos do host. Quando uma aplicação exige opções explícitas de confiança, forneça-as antes de aliases que dependam de seus metadados. Coloque os argumentos do script após `--`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md) · [en-US](../en-US/authoring.md) · [de-DE](../de-DE/authoring.md) · [es-ES](../es-ES/authoring.md) · [fr-FR](../fr-FR/authoring.md) · [it-IT](../it-IT/authoring.md) · [ja-JP](../ja-JP/authoring.md) · [ko-KR](../ko-KR/authoring.md) · [pt-BR](authoring.md) · [ru-RU](../ru-RU/authoring.md) · [zh-CN](../zh-CN/authoring.md) · [zh-TW](../zh-TW/authoring.md)
