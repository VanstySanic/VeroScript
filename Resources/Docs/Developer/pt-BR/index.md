# Manutenção da documentação

[Código-fonte no GitHub](https://github.com/VanstySanic/VeroScript)

<a id="documentation-ownership"></a>

## Fontes canônicas e propriedade

| Conteúdo | Original mantido |
| --- | --- |
| Introdução ao repositório e início rápido | [README do repositório em inglês](../../../../README.md) e as traduções em `Resources/Docs/Repository/` |
| Integração comum de editores | [Manutenção da integração de editores](editors.md) |
| Caminhos de leitura compartilhados, relações entre módulos, tutoriais e padrões de desenvolvimento e contribuição do projeto | `Resources/Docs` na raiz |
| Comportamento de módulo, API pública, padrões e limites; arquitetura de módulo, builds e manutenção | `Resources/Docs/User/<locale>` e `Developer/<locale>` do módulo proprietário |
| Manutenção compartilhada de provedores entre módulos multimídia | [Manutenção de multimídia](multimedia.md) |
| Árvores All/User exportadas e arquivos ZIP | Saída gerada; edite o original referenciado e publique novamente |

Mantenha um único original para cada tópico e idioma. Páginas de entrada podem resumir e vincular ao proprietário; contratos completos, procedimentos e valores padrão mutáveis pertencem a ele. Atualize originais paralelos em todos os idiomas registrados. Procedimentos compartilhados entre módulos pertencem a este guia; detalhes de protocolo e SDK pertencem ao respectivo módulo. Revisões anteriores da documentação permanecem no controle de versão.

`documentation.json` registra manifestos de módulos e recursos de suporte. O `manifest.json` de cada módulo mapeia seus originais User para rotas de publicação estáveis; páginas Developer permanecem nesse módulo. Uma fonte pode ser publicada uma única vez na coleção All. O pacote User projeta o mesmo conteúdo User/Tutorials a partir dela. Cópias empacotadas não são fontes adicionais de manutenção.

## Localização e caminhos

<a id="official-locale-registry"></a>

Registre cada idioma oficial uma única vez em [Resources/locales.json](../../../locales.json). Informe sua tag canônica, o nome de exibição nativo e os rótulos de documentação traduzidos. Adicione a documentação correspondente e os catálogos de mensagens em seus diretórios proprietários. Mantenha nomes de arquivos, IDs de mensagens e argumentos de formato alinhados com seus originais. Use o original em chinês simplificado para os padrões do projeto e `en-US` para os contratos de mensagens de diagnóstico.

A partir da raiz do repositório, execute `python Resources/Tools/Packaging/veroscript_docs.py sync-navigation` para atualizar os seletores de idioma nas fontes. Em seguida, verifique a coleção e os inventários de recursos localizados antes de publicar. O sincronizador atualiza o seletor ao final de um rodapé `<!-- docs-navigation -->`. Para um seletor em outro local, coloque `<!-- locale-navigation -->` imediatamente antes de sua linha.

Mantenha o seletor de idioma e as etapas de início rápido do README do repositório alinhados em todas as versões localizadas. `documentation.json` registra essas páginas como pontos de entrada de origem para validação de links. Elas são mantidas com o repositório, fora dos pacotes de documentação All e User.

Mantenha nomes de arquivos de página e semântica alinhados em todos os idiomas registrados, incluindo Overview. Preserve nomes de API, IDs de diagnóstico, chaves JSON, comandos e código executável. Resultados de aceitação anteriores aplicam-se apenas ao código-fonte, artefatos e ambientes registrados.

Manifestos de módulo mapeiam originais User para caminhos de publicação estáveis. Reescreva links de páginas/recursos incluídos como URLs relativas, preservando idiomas, âncoras, caminhos codificados, consultas, imagens e links de referência; deixe código e comentários HTML intactos. Referências exclusivas do código-fonte abrem o repositório online. Documentação histórica é recuperada pelo controle de versão, não copiada nas publicações.

Para o formato de origem da documentação mantida e dos arquivos de localização, siga [as regras compartilhadas de quebra de linha de arquivo](../../Standards/pt-BR/GENERAL.md). Essas regras do repositório deixam inalterado o suporte da linguagem e das ferramentas para entrada CRLF. A publicação gera cópias normalizadas sem reescrever originais mantidos ou recursos binários.

## Validação e publicação

Execute os comandos abaixo a partir da raiz do repositório. Cada publicação é reconstruída a partir dos originais atuais; edições comuns de texto vão diretamente para a próxima publicação. Faça commit apenas dos originais mantidos. A montagem da coleção rejeita alterações de origem feitas durante a geração e limpa seu diretório temporário em caso de sucesso ou falha. A CI verifica paridade de idioma, inventários de arquivos, bytes exatos de publicação e links. O texto de publicação Markdown/JSON usa LF; avisos de licença originais, ativos binários e originais de autor mantêm seus bytes.

```powershell
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
python Resources/Tools/Packaging/veroscript_docs.py publish --audience All --output .tmp/docs-preview
python Resources/Tools/Packaging/veroscript_docs.py verify-publication --audience All --output .tmp/docs-preview
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -OutRoot .tmp/docs-collection-package
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -Audience User -OutRoot .tmp/docs-user-package
```

`build` e `publish` exigem um subdiretório de saída vazio dedicado dentro de `.tmp` ou `dist` do repositório. A saída direta sob a fonte `Release` ou uma coleção gerenciada existente é rejeitada; a publicação de Resources passa pelo publicador transacional de negócios. Use um novo diretório de pré-visualização em cada execução. Para exportações repetidas de ZIP autônomo, use `package-veroscript-docs.ps1`, que prepara e valida o novo pacote antes de substituir o artefato anterior.

<a id="integrated-publication-views"></a>

`package-veroscript-docs.ps1` usa `All` por padrão, com Overview, User, Developer, Standards, Tutorials, notas de versão e recursos vinculados. `-Audience User` publica referências em `docs/User/<locale>/...`, tutoriais completos em `docs/Tutorials/<locale>/...` e notas de versão em `docs/Releases/<locale>/...`, com suas dependências. Em ambas as visualizações, links das notas de versão para páginas User incluídas, tutoriais e outras notas de versão funcionam offline. Páginas Developer e referências exclusivas do código-fonte abrem o repositório. Nenhuma das audiências inclui History.

Este script exporta documentação autônoma e não publica na coleção gerenciada de produtos. Sua saída padrão é `dist/docs/<Audience>/<version>/`, ou `dist/docs/Custom/<version>/` com `-SourceRoot`. Use `-OutRoot` para um diretório de saída alternativo dedicado. Lançamentos completos de Resources montam a visualização User por meio do publicador de produtos.

Lançamentos completos publicam a visualização User por meio de Resources em `Release/Resources/any/<version>/Resources/Docs/`, junto com `Resources/Scripts` e `Resources/Assets`. Arquivos e instaladores atuais de Runtime/SDK/extensões omitem documentação de autoria e exemplos. Leia [release-layout.md](../../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/release-layout.md) no guia Developer do Installer para a política de conteúdo.

Os [padrões de desenvolvimento e contribuição do projeto](../../Standards/pt-BR/README.md) aplicam-se apenas ao trabalho no repositório VeroScript, não ao uso do SDK, e não adicionam condições à licença MIT. Em `documentation.json`, `standardsAudience` deve ser `Developer`: Standards é incluído apenas em `All` como material de desenvolvedor, não em `User`, na documentação de usuário em Resources, nos arquivos de Runtime/SDK/extensão ou nos instaladores. Avisos de direitos autorais e licença no código-fonte permanecem intactos.

Os padrões de desenvolvimento e contribuição do projeto são mantidos em `Resources/Docs/Standards/<locale>`: `zh-CN` define as regras e os demais idiomas permanecem equivalentes. A publicação lê esses originais diretamente. Este repositório autônomo não possui espelho de padrões de IDE. `sync-standards` atualiza uma referência gerenciada apenas quando um consumidor ValenceStudio é descoberto por seu catálogo de documentação; caso contrário, não cria espelho.

Python 3.11+ é obrigatório. `check` valida fontes e qualquer consumidor de padrões descoberto; `check-collection` valida uma coleção completa temporária; `build/verify` pré-visualizam a extração User; `publish/verify-publication` publicam e verificam All ou User a partir dos originais atuais. `-SourceRoot` personalizado exporta a árvore explicitamente fornecida e não pode ser combinado com `-Audience`. Links ausentes ou que escapam da raiz, âncoras ausentes, árvores vazias, links de sistema de arquivos e entradas especiais são rejeitados; origem e saída não podem se sobrepor. O ZIP inclui recursos ocultos e diretórios vazios; uma substituição malsucedida restaura o artefato anterior, mantendo um backup de recuperação se o rollback falhar. Referências de código-fonte online requerem acesso à rede; renderizadores HTML devem converter links `.md` e preservar IDs de cabeçalho. Para builds de produto, verificações de conteúdo e registros de aceitação de runtime, siga o [Procedimento de validação de lançamento](../../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/release-validation.md).

## Manifesto de módulo

No `Resources/Docs/documentation.json` de nível superior, o prefixo `$module/` indica a raiz do módulo de código-fonte proprietário. Mantenha inalterados nomes de diretórios de produto como `VeroScript`; manifestos de módulo continuam usando caminhos relativos ao próprio diretório Docs. Após mover ou renomear o diretório externo, atualize comandos literais na documentação e caminhos reais nos fluxos de trabalho do repositório. Scripts PowerShell usados com Windows PowerShell 5.1 devem manter BOM UTF-8 quando contêm texto não ASCII.

```json
{
  "schemaVersion": 1,
  "module": "VeroScriptCli",
  "user": [
    {
      "source": "User/{locale}/index.md",
      "output": "{locale}/toolchain/cli.md"
    },
    {
      "source": "User/{locale}/packages.md",
      "output": "{locale}/toolchain/packages.md"
    }
  ],
  "developer": true
}
```

## Finalidade dos documentos

User descreve tarefas do consumidor, comportamento de API pública, configuração e limites. Developer descreve arquitetura, propriedade de implementação, builds, testes e publicação. Tutorials ensinam uma tarefa por meio de pré-requisitos, etapas e resultados esperados. Standards contêm apenas regras aprovadas pelo mantenedor para o desenvolvimento e contribuições a este projeto. Planos anteriores e evidências de validação pertencem ao controle de versão ou a saídas temporárias e nunca certificam um workspace alterado.

Mantenha corpos, títulos e nomes de arquivos livres de datas de calendário e identificadores pessoais não essenciais. Explicações gerais descrevem o comportamento sem repetir o número da versão atual. Preserve versões exatas onde compatibilidade, requisitos de ferramentas, contratos de ABI ou formato, exemplos executáveis, seleção de artefatos ou avisos de licença originais exigirem. Vincule a metadados mantidos em vez de copiar identificadores mutáveis. Coloque logs datados e snapshots de aceitação em saídas temporárias ignoradas. Páginas User não repetem metodologia de teste nem detalhes internos de implementação.

## Links e fronteiras de audiência

Links relativos em páginas User devem resolver dentro da visualização User, Tutorials ou recursos de suporte registrados. Um link relativo de User para Developer ou Standards impede a publicação tanto de All quanto de User. Mantenha implementação de servidor, manutenção e procedimentos de aceitação em páginas Developer e descreva o uso observável em User. Páginas Developer podem vincular ao contrato User relevante. Verifique a coleção de origem e ambos os pacotes de audiência após alterar links entre módulos.

## Referências de módulos

| Área | Referências |
| --- | --- |
| Linguagem e ferramentas | [VeroScript](../../../../VeroScript/Resources/Docs/Developer/pt-BR/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/pt-BR/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/pt-BR/index.md) |
| SDKs de host | [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/pt-BR/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/pt-BR/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/pt-BR/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/pt-BR/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/pt-BR/index.md) · [Adaptadores de linguagem](source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/pt-BR/index.md) |
| Motores de execução | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Developer/pt-BR/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/pt-BR/index.md) |
| Pacotes e aplicativos | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/Developer/pt-BR/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/Developer/pt-BR/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/Developer/pt-BR/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/index.md) |
| Editores | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/pt-BR/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/pt-BR/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/pt-BR/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/pt-BR/index.md) |
| Plataformas embarcadas | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/pt-BR/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/Developer/pt-BR/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/Developer/pt-BR/index.md) |
| Dados e rede | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/Developer/pt-BR/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/Developer/pt-BR/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/Developer/pt-BR/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/Developer/pt-BR/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/Developer/pt-BR/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/Developer/pt-BR/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/Developer/pt-BR/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/Developer/pt-BR/index.md) |
| Multimídia e GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/pt-BR/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/pt-BR/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/pt-BR/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/pt-BR/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/pt-BR/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/pt-BR/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/pt-BR/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/pt-BR/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/pt-BR/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/pt-BR/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/pt-BR/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/pt-BR/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/pt-BR/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/pt-BR/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/pt-BR/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/pt-BR/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/pt-BR/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/pt-BR/index.md) |

Use links relativos entre guias atuais do mesmo repositório. URLs online do repositório não devem contornar fronteiras de audiência nem transformar documentação incluída em dependência de rede; as verificações de fonte e publicação as rejeitam. Referências a código-fonte mantêm seu comportamento existente.

<a id="current-publication-policy"></a>

Tanto All quanto User publicam apenas documentação atual. Diretórios History, planos antigos e snapshots de validação não são entradas de publicação; mantenha revisões anteriores no controle de versão e evidências exatas de validação em saídas temporárias ignoradas. Uma fonte ou SourceRoot personalizado contendo um caminho History é rejeitado, incluindo variantes de maiúsculas/minúsculas. Publique Overview, User, Developer, Standards, Tutorials completos e suas dependências conforme a audiência selecionada.

<a id="module-entrypoints"></a>

O README na raiz do módulo apresenta sua finalidade, módulos relacionados, documentação e links de licença. Seu `Resources/Docs/README` é o seletor de idioma e audiência usado pela publicação de coleções. Uso detalhado pertence a User, implementação/build/verificação a Developer e lições passo a passo a Tutorials. Submódulos de ferramentas de linguagem vinculam aos originais do guia do seu grupo. Mantenha essas entradas concisas e atualize seus links relativos ao mover arquivos; não mantenha um segundo manual ou registro de aceitação em um README.

[Manutenção de adaptadores de linguagem de código-fonte](source-adapters.md) · [Registro de versões e contratos](version-contracts.md)

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
