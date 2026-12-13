# Desenvolvimento do VeroScript GUI para VS Code

## Arquitetura

A aceitação nativa de GUI deve usar o conjunto correspondente de Core, Tooling, VM e provedores; versões de produto iguais não comprovam compatibilidade de ABI. Mantenha a validação de metadados do editor separada da verificação real, da compilação do contêiner de aplicação e da execução limitada de pré-visualização.

A regressão de artefatos verifica o `.vsapp` gerado por meio de `gui-check` com suporte a provedores, `--check` comum autônomo e `--check` comum com o ambiente de projeto de origem selecionado e argumentos de compilação. Isso inclui um caminho explícito da biblioteca padrão junto com `--path`, cobrindo a deduplicação nativa de raízes da biblioteca padrão. O prazo geral do teste cobre as tarefas nativas e os comandos de validação do arquivo; cada comando mantém seu próprio prazo limitado. Regenere ambientes de teste instalados quando o conjunto nativo Core/ABI mudar.

Mantenha Runtime/LSP/DAP na extensão base. O código GUI usa a API 1 de `Public/api.d.ts` por meio da ativação de dependência, resolvendo uma cadeia de ferramentas com escopo apenas para execução explícita. A URI de origem resolve variáveis base de execução enquanto a pasta proprietária da tarefa determina a configuração. A edição e a enumeração automática de tarefas não resolvem nem iniciam ferramentas nativas; a resolução de tarefas configuradas pode consultar a versão da CLI. As fontes nativas de produção da GUI permanecem independentes.

Modelos de marcação/estilo são armazenados em cache por versão do documento. A análise é limitada; resultados assíncronos de metadados/caminho são descartados após edições ou cancelamento. Caches e observadores de esquemas personalizados têm escopo pela configuração resolvida. Tags Original/Mark permanecem sensíveis a maiúsculas e minúsculas, aliases ambíguos são omitidos e metadados herdados são percorridos uma única vez por índice. Não transforme dicas do compilador em autoridade semântica.

## Compilação e aceitação

Use Node.js 22.18+ e VS Code desktop 1.106+. Execute cada bloco a partir do módulo indicado. Instale as dependências de ambos os módulos: declarações públicas compartilhadas referem-se aos tipos do SDK base do VS Code. O desenvolvimento de integração inicia ambas as extensões; testes empacotados instalam ambos os arquivos VSIX locais em um perfil isolado. A CLI de teste não deve baixar a dependência não publicada do Marketplace.

```sh
# VeroScriptVSCode
npm ci
npm run typecheck
npm run package
# VeroScriptGuiVSCode
npm ci
npm run typecheck
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
node Resources/Tools/test.mjs --packaged --skip-build
```

Execute suítes desktop do Extension Host uma de cada vez. Janelas de teste simultâneas do VS Code podem disputar o foco do editor usado pelos casos de aceitação de preenchimento automático, desfazer e Enter.

A aceitação nativa de tarefas GUI permite 600 segundos por tarefa de verificação, compilação ou pré-visualização e ajusta apenas o prazo geral daquele teste para cobrir sua sequência de tarefas. Esperas de provedores do editor mantêm seus prazos menores. Comandos GUI explícitos podem compilar a frio todo o framework, de modo que uma tarefa bem-sucedida pode levar mais de um minuto. Tarefas de produção permanecem assíncronas e podem ser interrompidas pelo VS Code; saída diferente de zero, saída ausente ou orçamento de teste excedido ainda reprovam a aceitação.

Casos unitários cobrem recuperação estrutural, deslocamentos UTF-16, limites de CSS, metadados nativos, ambiguidade/ciclos, ordenação da CLI e escopos TextMate. Casos do Extension Host cobrem ativação de dependência, linguagens, preenchimentos, hover, links, destaques, diagnósticos e serviços nativos inativos. Defina `VEROSCRIPT_TEST_RUNTIME` para o Runtime correspondente com suporte a GUI e `VEROSCRIPT_GUI_TEST_NATIVE=1` para exigir aceitação real de check/compile; adicione `VEROSCRIPT_GUI_TEST_PREVIEW=1` apenas em um ambiente desktop com provedores nativos compatíveis para exigir uma pré-visualização de marcação de dois quadros. Verifique Windows, Linux e macOS separadamente, incluindo caminhos com espaços/não ASCII, workspaces sem pasta e com múltiplas raízes, hosts de extensão remotos e uma janela de pré-visualização real. Testes opcionais ignorados não constituem aceitação nativa.

`VEROSCRIPT_TEST_DIRECTORY` seleciona opcionalmente um diretório pai absoluto para workspaces e perfis de teste isolados, como na extensão base. Para aceitação nativa de ambiente de pacotes, coloque-o dentro do projeto selecionado por `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` para que as fontes GUI geradas pertençam àquele ambiente. Um workspace temporário não relacionado pode ser rejeitado pelas verificações nativas de propriedade de código-fonte; não amplie o acesso do compilador para contornar essa divergência de fixture.

Registre o snapshot de origem/lançamento do Runtime testado para cada execução de aceitação nativa; relatórios antigos não servem como evidência para código nativo novo. Timeouts da CLI nativa reprovam a aceitação. Não execute pré-visualização automaticamente durante edições.

## Metadados do editor

Salve o conteúdo a seguir como `demo.veroscript-gui.json` e liste-o em `veroscriptGui.schemaFiles`. Ele fornece apenas dicas para o editor. O host/compilador deve registrar de forma independente o tipo real e os processadores. Esquemas posteriores substituem tipos com o mesmo nome canônico; eles devem fornecer todos os metadados próprios daquele tipo. Bases são nomes canônicos. `routedEvents` adiciona opcionalmente dicas de eventos comuns.

```json
{
	"schemaVersion": 1,
	"types": [{
		"name": "Demo::Card",
		"mark": "card",
		"bases": ["VS::Gui::Widget"],
		"properties": [{ "name": "Title", "mark": "title", "type": "string", "bindable": true }],
		"events": [{ "name": "Selected", "mark": "selected", "type": "std::multicast_delegate<void()>" }]
	}]
}
```

Os metadados empacotados seguem importações locais exportadas a partir da entrada nativa `VeroScriptGui.vs`; todas as entradas estão listadas em `builtin.json`. Widgets anotados sem alias `Mark` são mantidos para que a herança de controles compostos permaneça completa. `npm run schema:update` atualiza o snapshot; revise literais nativos e sinalizadores de estilo/vinculabilidade. Compilações normais exigem um snapshot correspondente e rejeitam tipos duplicados ou bases ausentes. Regressões unitárias e do Extension Host cobrem tags compostas, propriedades/eventos herdados, valores de posicionamento, dicas CSS e cores de seleção. A validação de metadados não valida a execução nativa. Ancestrais qualificados `VS::Gui::Internal` são mantidos para dicas herdadas do editor após refatoração de namespace nativo.

A extração de metadados aceita espaços em branco da linguagem entre `@` e os nomes de anotação, incluindo `@GuiWidget` e `@ GuiWidget`, com os mesmos resultados de propriedades/eventos e herança. Após alterações de formatação de código-fonte, execute novamente `npm run schema:check`. Use `npm run schema:update` quando os metadados extraídos mudarem; `builtin.json` registra caminhos de origem e metadados, não hashes de conteúdo de origem.

## Distribuição

Mantenha as mensagens e traduções de manifesto da extensão GUI usando o [guia compartilhado de localização](../../../../../../../../Resources/Docs/Developer/pt-BR/editors.md#vscode-localization). Preserve os IDs de mensagem e argumentos de formato existentes.

Empacote um estágio funcional contendo bundle, manifestos, recursos localizados, gramáticas, esquemas, ícones e avisos MIT; sem binários nativos, ferramentas de build, testes nem documentação de desenvolvedor. O JavaScript de tempo de execução da GUI atualmente não possui dependência de terceiros; adicionar uma exige alterações nos avisos. O arquivo LICENSE do projeto deve corresponder ao repositório. Mantenha todas as localidades registradas de UI e documentação alinhadas. O empacotamento VSIX autônomo da GUI continua disponível; o empacotador agregado de IDE registra o GuiVSCode de forma independente, compila sua dependência base e executa aceitação empacotada com ambos os arquivos VSIX locais.

A revisão estática de regressão cobre limites de EOF/cabeçalho, intervalos de valores numéricos, atribuições com espaços, supressão de duplicação de aspas de fechamento, comentários XML em corpos embutidos e estruturas de tópicos vazias. URLs CSS nativas são consumidas uma vez durante a análise de estilo em cache, incluindo nomes em maiúsculas e escapes; solicitações de link reutilizam esses intervalos em vez de varrer novamente cada trecho opaco. Preparar uma tarefa configurada pode consultar a versão da CLI; edição e descoberta automática de tarefas não iniciam comandos GUI. A aceitação nativa obtém tarefas configuradas por meio do provedor registrado do VS Code para que testes empacotados exercitem a extensão instalada. Defina o opcional `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` para um ambiente de pacotes preparado absoluto quando os provedores exigirem. A cobertura de regressão também inclui preenchimento de atributos para tags personalizadas com nomes de membros do protótipo JavaScript. O perfil de teste isolado desativa sugestões de palavras para que não mascarem resultados do plugin e usa um comando suportado de fechamento de editor. A aceitação nativa exige um Runtime correspondente e verificação, compilação e pré-visualização bem-sucedidas.

Consulte [Manutenção da integração com editores](../../../../../../../../Resources/Docs/Developer/pt-BR/editors.md#acceptance-evidence).

Use o publisher declarado em `package.json`; a dependência GUI deve corresponder à identidade da extensão base. Distribua o README raiz como a página Details da extensão, sem links para arquivos excluídos do repositório. Somente `extension/readme.md` fica isento do filtro de documentação do pacote funcional. A publicação no Marketplace exige acesso a esse publisher registrado e conclusão das etapas de aceitação; alterar o manifesto não registra o publisher.

[pt-BR](../../User/pt-BR/index.md) · [Documentação](../../README.md)
