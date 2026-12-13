# VeroScript GUI no VS Code

Instale tanto **VeroScript** quanto **VeroScript GUI**, começando pela extensão base. Compilações locais correspondentes devem expor a API 1 de ferramentas base. Este complemento gerencia `.vswml` e `.vswcss`; `.vs`, LSP, DAP, seleção de Runtime e configurações do compilador permanecem com o VeroScript. Ele segue o tema do VS Code.

As tarefas GUI usam o Runtime validado pela extensão base correspondente. Se o Runtime não puder ser usado, escolha uma instalação correspondente com **Select Runtime** na notificação de erro.

Para arquivos `.vs` que usam APIs GUI, instale e habilite um pacote `vs-gui` correspondente no projeto. O servidor de linguagem do Runtime da extensão base descobre-o a partir do workspace. Para um ambiente de análise de linguagem selecionado separadamente, use `veroscript.lsp.environmentPath` na extensão base.

Com um servidor de linguagem de Runtime compatível com projetos já em uso, buffers `.vswml` abertos são compartilhados para análise dos arquivos `.vs` importadores. O VeroScript GUI continua fornecendo edição de marcação e dicas estruturais. Erros nativos de GUI aparecem em seus locais na marcação. Dicas estruturais locais correspondentes são omitidas enquanto o diagnóstico nativo estiver presente.

A edição fornece dicas de widgets, propriedades, `bind:` e `on:`, valores de enum, caminhos de recursos, hover, estrutura de tópicos, dobramento, destaque de tags e edição de cores de seis/oito dígitos. Nomes originais e aliases Mark são sensíveis a maiúsculas e minúsculas. `bind:`/`on:` não exigem `xmlns`. VSWCSS é o subconjunto nativo, não CSS geral de navegador. Mensagens estruturais são informativas; o compilador nativo decide a correção. Scripts embutidos são coloridos, sem um LSP GUI separado nem análise semântica de expressões incorporadas.

As dicas integradas cobrem todos os 53 controles GUI integrados — incluindo `ListView`/`ListItem`, `TreeView`/`TreeItem`, `TableView`/`TableColumn`/`TableRow`/`TableGroupHeader`, `ComboBox`, `TabView`/`TabItem`, `Menu`/`MenuItem`, `Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` — com propriedades e eventos herdados. SelectionColor / selection-color suporta edição de cores na marcação; Popup Placement oferece below, right e center. A execução exige provedores GUI recompilados correspondentes e bibliotecas de script; mantenha provedores nativos e consumidores de compilações correspondentes. [Framework GUI](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/pt-BR/Reference/Framework.md).

Use **VeroScript GUI: Check GUI**, **Compile GUI Application**, **Preview GUI**, **Select GUI Entry** e **Show GUI Output**. A pré-visualização inicia a aplicação nativa, não um webview; o Runtime correspondente suporta `gui-preview --inspect` para snapshots somente leitura do inspetor e recarregamento a quente de `.vswcss` externo sem recompilação de script. Configure um Runtime correspondente com suporte a GUI/script em `veroscript.runtimePath` e instale os provedores nativos exigidos pela sua aplicação. A edição em si não inicia nenhum processo nativo.

Comandos GUI explícitos podem compilar todo o framework em uma execução a frio e levar mais de um minuto. A tarefa é executada de forma assíncrona; use os controles de tarefa do VS Code para interrompê-la quando necessário.

## Configurações do workspace

`veroscriptGui.entry` seleciona `.vs`/`.vswml` ou um `.vsapp` compilado para check/preview. Vazio usa o arquivo selecionado; um arquivo de estilo usa seu arquivo irmão `.vswml` de mesmo nome. Use uma entrada explícita para estilos compartilhados. `assets` incorpora arquivos durante a compilação, `packageName` nomeia o resultado e `schemaFiles` fornece dicas adicionais ao editor. Esses arrays substituem seus padrões.

`backends` aceita `platform`, `graphics`, `gui`, `image`, `font` e `text-layout`. Valores omitidos ou vazios na extensão herdam o ambiente nativo; um ID de backend explícito seleciona esse backend, `auto` solicita a seleção nativa de candidato e `none` desativa esse serviço. Desativar um serviço obrigatório de pré-visualização relata um erro nativo. `environmentPath` carrega explicitamente um ambiente de pacotes CLI com `--path`, após as escolhas de backend. Ele não configura o LSP base nem o depurador. Argumentos de execução, ambiente, cwd e sinalizadores do compilador herdam as configurações base. Check/compile usam VM sem módulo JIT; preview herda o backend de execução. `previewFrames` é 0 para nenhum limite fornecido ou um inteiro seguro positivo apenas para `.vswml`. `.vs` controla seu próprio loop.

A fábrica nativa padrão Context recorre a `rmlui` apenas quando o argumento do construtor, a invocação e os padrões da aplicação/ambiente não fornecem escolha; valores explícitos `auto` e `none` são preservados. Uma configuração vazia na extensão omite a substituição, enquanto um valor de backend explicitamente vazio armazenado no ambiente nativo desativa o serviço. Opções de execução VM/JIT permanecem com a extensão base e não são papéis de serviço GUI.

Caminhos e processos pertencem ao extension host do workspace, incluindo sessões remotas. Configurações/tarefas GUI relativas resolvem em relação à pasta do workspace proprietária, ou ao diretório do arquivo selecionado sem pasta. Variáveis suportadas: `${workspaceFolder}`, `${file}`, `${fileDirname}`, `${env:NAME}`. Variáveis de arquivo exigem um arquivo de origem; variáveis de workspace exigem uma pasta. Recursos de documentos nativos, por sua vez, resolvem ao lado do arquivo declarante. IDs opacos de recursos permanecem opacos.

## Tarefas e metadados

As tarefas usam `type: "veroscript-gui"`, `action: "check" | "compile" | "preview"` e `input`. Compile exige adicionalmente `output` terminando em `.vsapp`. Campos opcionais são `assets`, `name`, `frames`, `args`, `backends`, `environmentPath`; arrays substituem valores herdados. `args` aplica-se à pré-visualização. Comandos perguntam se devem salvar fontes participantes modificadas; tarefas configuradas seguem a política de salvamento de tarefas do VS Code. Salve separadamente dependências fora dos escopos de origem configurados. Erros nativos vinculam arquivo/linha; colunas de bytes UTF-8 não são exibidas como posições UTF-16.

Arquivos `*.veroscript-gui.json` personalizados recebem validação de esquema JSON. Adicione seus caminhos a `schemaFiles`. Use `schemaVersion: 1`, `types` com `name`, e opcionais `mark`, `bases`, `properties`, `events`; membros precisam de `name` e `type`, com opcionais `mark`, `bindable`, `style`, `values`, `description`. Esses metadados não podem registrar vinculações nem processadores de tempo de execução. Aliases de tag ambíguos são suprimidos.

```json
{
	"schemaVersion": 1,
	"types": [
		{
			"name": "Demo::Card",
			"mark": "card",
			"bases": ["VS::Gui::Widget"],
			"properties": [
				{ "name": "Title", "mark": "title", "type": "string", "bindable": true }
			]
		}
	]
}
```

Para preenchimento automático/depuração de `.vs` com suporte a GUI, configure um host compatível e um catálogo de vinculações por meio da extensão base. Não há inicialização automática de processador GUI, depurador GUI nem designer visual. Arquivos acima de 2 Mi unidades de código UTF-16 interrompem a análise estrutural local.

O preenchimento automático funciona em cabeçalhos incompletos e declarações CSS no EOF, preserva espaços em branco antes de `=`/`:` e substitui dimensões numéricas sem anexar dígitos duplicados. Cabeçalhos fechados não oferecem atributos, e nomes de seletores de classe/ID não oferecem tipos de widgets. Links de URL CSS seguem as regras nativas de maiúsculas/minúsculas e escape. Comentários XML dentro de corpos de script/estilo mantêm seu escopo estrutural.

A compilação GUI exige suporte nativo a Application e produz o contêiner de aplicação `.vsapp` padrão. O mesmo artefato funciona com GUI check/preview e com CLI comum inspect/check/run quando o host fornece suporte GUI e os provedores necessários. Recompile artefatos `.vsapp` GUI brutos mais antigos. As escolhas de backend permanecem explícitas; a extensão não seleciona RmlUi automaticamente.

O `--check` comum da CLI pode validar o `.vsapp` gerado como um contêiner autônomo ou usar `--path` para selecionar um ambiente de pacotes correspondente. A verificação GUI usa `environmentPath` para selecionar esse ambiente. Use o Runtime corrigido e um ambiente instalado correspondente; após uma atualização de Core/ABI, regenere ambientes direcionados a uma compilação anterior.

Use um Runtime completo correspondente com seu módulo `Vm/` distribuído e habilite `vs-gui` e quaisquer pacotes de backend compatíveis exigidos no projeto. A verificação e a compilação GUI podem executar processadores de compilação baseados em script e precisam da VM do Runtime bem como dos provedores GUI selecionados. A seleção de provedor permanece explícita; o snapshot de metadados do editor descreve declarações editáveis em vez de implementações de notificação em tempo de execução.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
