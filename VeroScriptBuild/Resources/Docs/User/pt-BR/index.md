# Compilar e empacotar aplicações

`--build-file <file>` seleciona qualquer nome de arquivo de configuração usando um caminho absoluto ou um caminho relativo ao diretório de inicialização do comando. Sem `--path`, seu diretório pai torna-se a raiz do projeto; com `--path`, as entradas de configuração permanecem relativas a essa raiz selecionada. O nome de arquivo padrão é `veroscript-build.json`.

O serviço opcional `VeroScriptBuild` executa um grafo estrito de `veroscript-build.json`. Caminhos dentro da configuração são relativos à raiz do projeto explicitamente selecionada. Caminhos da CLI são relativos ao diretório de inicialização; nenhum comando altera o diretório do processo.

`--profile <name>` seleciona um perfil declarado em `profiles`; o padrão é `release`. `--target <name>` seleciona um alvo e pode ser repetido. Sem seleção explícita de alvo, aplicam-se os `defaultTargets` configurados.

```sh
veroscript build --path /absolute/project --plan --json
veroscript build --path /absolute/project --build-file /absolute/config/release.json --plan --json
veroscript build --path /absolute/project
veroscript build --path /absolute/project --target application --profile release
veroscript /absolute/project/dist/release/portable/application/sample.vsapp
```

`--plan` valida referências e congela entradas sem executar processadores, etapas personalizadas, ganchos de instalação ou subprocessos. `--allow-process` e `--allow-script` autorizam as etapas personalizadas correspondentes apenas durante a execução. A compilação não instala dependências: instale e trave o projeto primeiro quando pacotes forem necessários. Execute uma aplicação implantada com seu ambiente explícito, em vez de sobrepor um projeto atual não relacionado.

Alvos: `library` produz um `.vslib`; `application` produz um `.vsapp` (compilado ou em código-fonte); `distribution` produz um `.vspkg` ou `.zip` instalável; `deployment` exporta um ambiente já instalado; `bundle` combina uma aplicação e componentes opcionais; `custom` executa um provedor explicitamente registrado ou processo/script autorizado; `group` seleciona dependências. Referências de dependência usam `{ "target": "library", "output": "main" }`; membros da árvore de código-fonte adicionam `"path": "main.vs"`.

A validação da aplicação durante uma compilação usa o alvo de compilação selecionado, incluindo sua plataforma e ABI, em vez da identidade da máquina de compilação. Isso permite preparar outro destino quando seus componentes declarados estão disponíveis; os componentes nativos resultantes ainda exigem validação e execução naquele destino.

O projeto versionado `Resources/Examples/hello` compila uma biblioteca, aplicações compiladas/em código-fonte, lançamentos em diretório e ZIP e uma distribuição de instalação. Copie o projeto para um local gravável antes de executá-lo. Saídas nomeadas ficam em `dist/<profile>/<target-identity>/<target>/`; a identidade portável é `portable`. Diretórios de lançamento pertencem a seus recibos de compilação. Arquivos estrangeiros ou modificados nunca são sobrescritos. Mantenha vivas as concessões de artefatos retornadas enquanto consumidores nativos os utilizarem.

Etapas em cache exigem configuração inalterada, entradas congeladas, conteúdo upstream, identidade do provedor e hashes de saída. Caches de etapas personalizadas precisam de declaração determinística explícita e identidade de toolchain. Compilação sensível a criptografia/confiança e processadores de compilação dinâmicos são executados novamente de forma conservadora. Um plano obsoleto falha; obtenha um novo plano após alterar entradas. Publique cada alvo atomicamente no mesmo volume; um alvo que falhe posteriormente não reverte alvos independentes já concluídos.

Uma etapa de processo recebe um executável e um array de argumentos, sem shell. Argumentos podem referir-se a um objeto nomeado de entrada/saída. Uma etapa de script possui `build_read_text(input, relative)`, `build_write_text(output, relative, text)` e `build_message(text)`. Importações são restritas ao diretório do script, diretórios de entrada declarados e raízes explícitas da biblioteca padrão. Serviços de sistema de arquivos/ambiente/console/tarefa/endereço/não determinismo da biblioteca padrão são desativados; limites de instruções/tempo/profundidade/memória/numéricos da VM se aplicam. Provedores nativos e processos nativos são capacidades confiáveis do host, não uma sandbox de sistema operacional.

Runtime, ambiente de dependências e inicializador são independentes. Aplicações em código-fonte precisam de uso de implantação `["runtime", "compile"]`; aplicações compiladas normalmente precisam de `["runtime"]`. `bundle.runtime` usa um componente `veroscript-runtime.json` verificado, copiando apenas seus arquivos de runtime listados. Ele nunca copia um SDK inteiro. Um inicializador gerado usa um modelo de bootstrap correspondente explícito; não ocorre pesquisa em `PATH` nem invocação de compilador. Um inicializador PE/ELF de arquivo único contém o mesmo conteúdo ZIP e materializa componentes nativos em um cache próprio e verificado. Wrappers Mach-O/específicos de plataforma exigem um provedor personalizado. Dependências nativas específicas de destino exigem saídas de aplicação separadas para cada plataforma/ABI; conteúdo portável de script pode ser compartilhado.

Esquema: `Resources/Schemas/veroscript-build.schema.json`. Carregamento, criptografia e confiança da aplicação são descritos pelo módulo Application. A proteção de compilação referencia chaves por ID/versão; não coloque segredos em arquivos de compilação. `--crypto-library <absolute-library> --keyring <absolute-file>` configuram o serviço nativo opcional. Arquivos de chaveiro são segredos do host e não devem ser copiados em lançamentos. O `publish` do registro aceita distribuições de instalação, não contêineres de aplicação.

Aplicações em código-fonte são validadas em relação ao conteúdo distribuído antes da publicação. Definições portáveis, macros de função e importações implícitas são retidas. Caminhos de pesquisa de importação/stdlib de desenvolvimento no modo código-fonte são rejeitados: use arquivos/módulos mais um ambiente de runtime explícito. Materialize sobreposições de editor como entradas de código-fonte geradas. `Resources/Examples/generated` demonstra um gerador de script restrito e referências tipadas de árvore de código-fonte. Aplicações em diretório e arquivo único usam assinaturas de conteúdo; a assinatura nativa é uma etapa separada.

Remontar uma aplicação assinada exige uma política de assinatura explícita para o novo conteúdo.

Inventários do Runtime no Windows retêm redistribuíveis MSVC preparados e seu aviso. Pacotes em diretório/ZIP com Runtime empacotado também colocam essas bibliotecas ao lado do inicializador. Inicializadores de arquivo único ainda seguem os requisitos do carregador nativo: uma compilação CRT dinâmica exige o VC++ Redistributable correspondente no destino; use uma compilação de código-fonte com CRT estático consistente para os componentes nativos quando esse pré-requisito precisar ser removido.

Hosts incorporados que executam etapas `script` devem fornecer explicitamente uma VM por meio de `FServices::Compile.ScriptCompileExtensions.VmBackendFactory` ou `VmBackendPath`; essas opções são exclusivas. Configuração ausente relata `script-vm`. O comando de compilação desktop usa sua VM do produto enquanto mantém os controles existentes de permissão, instrução, prazo, cancelamento e memória. Alterações de caminho/conteúdo da VM invalidam recibos do gerador; fábricas personalizadas precisam de um `FServices::Identity` estável para reutilizar caches de etapas de script.

<a id="embedding-build-service"></a>

## Incorporando o serviço de compilação

Use `FBuildRequest::SourceScanExcludedDirectories` para ignorar nomes folha de diretórios na varredura recursiva. `AdditionalSourceExtensions` adiciona extensões individuais com ponto inicial opcional. A correspondência segue as regras de identidade de caminho do sistema de arquivos do host. Entradas explícitas e suas dependências reais continuam passando pela validação de compilação.

Chame `FBuilder::InspectApplication` em um plano para uma única aplicação compilada com entrada direta em código-fonte e sem política de assinatura ou criptografia no alvo ou em seus arquivos. Em caso de êxito, verifique `Route`. `Declarations` retorna informações de declaração sem validar corpos comuns de funções nem publicar artefatos de compilação. `StandardBuild` executa a compilação normal e pode publicar suas saídas. Para `Declarations`, mantenha `PlanIdentity` e `Declarations.InputSnapshot`, quando disponíveis. `CanReuseApplicationInspection` verifica o plano correspondente e as resoluções atuais de entrada e importação. Sobreposições de código-fonte e provedores dinâmicos que não conseguem comprovar entradas estáveis podem ser inspecionados, mas impedem a reutilização.

Para fornecer um gravador de pacotes, defina `FServices::WriteModulePackage`. Grave uma biblioteca padrão do Core ou imagem de aplicação apenas no `OutputPath` de preparação fornecido. Use as `Options` fornecidas e chame `TrackInput` com um caminho absoluto antes de ler outra entrada. Mantenha o estado do callback em `Owners`. A compilação verifica a imagem e prepara aplicações em estágio por meio dos serviços Application fornecidos antes da publicação. Para permitir reutilização de recibos para um gravador determinístico, habilite `bModulePackageWriterDeterministic` e forneça a `Identity` um valor estável que cubra a configuração do gravador e do provedor.

## Provisionamento externo travado no desktop e atualização incremental de recursos

- **Provisionamento externo travado (`bundle.environment`)**: Compilações desktop suportam `"environment": {"mode": "external", "provision": "locked"}` em um alvo concreto não portável (por exemplo `"platform": "host"`). A raiz do projeto deve conter `veroscript-project.json` e `veroscript.lock`, e quaisquer arquivos de dependências fornecidos localmente referenciados para instalações offline têm seu resumo verificado durante a compilação:

```json
{
	"format": "veroscript-build",
	"formatVersion": "0.1.1",
	"platform": "host",
	"defaultTargets": ["ext_locked"],
	"targets": {
		"app": { "kind": "application", "entry": "main.vs", "packageName": "demo.locked.app", "output": "app.vsapp" },
		"ext_locked": {
			"kind": "bundle",
			"application": { "target": "app", "output": "main" },
			"runtime": { "mode": "external" },
			"environment": { "mode": "external", "provision": "locked" },
			"layout": "vsapp",
			"output": "ext-locked.vsapp"
		}
	}
}
```

- **Atualização incremental de recursos de arquivo (`BUILD-01`)**: Entradas puras de recursos de arquivo sob `files` atualizam arquivos `.vsapp` sem recompilar `program/entry.bin` apenas quando a prova completa de entrada de compilação em três fases (`CompileInputProofVersion = 3`, recibo de Build `cacheRevision = 7`) está inalterada e nenhum processador de compilação com `Cacheable = false` estava ativo. Arquivos de uso duplo, leituras não verificadas ou processadores não armazenáveis em cache recuam automaticamente para uma recompilação completa.

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
