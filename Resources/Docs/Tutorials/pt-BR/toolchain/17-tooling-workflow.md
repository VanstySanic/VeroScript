# Fluxo de trabalho de Tooling: conectar um editor e depurador

Este tutorial conecta um projeto ao servidor de linguagem e ao adaptador de depuração do VeroScript. Você primeiro verificará a CLI, depois fornecerá ao servidor de linguagem as mesmas configurações de projeto, exercitará recursos do editor e, por fim, iniciará uma sessão DAP.

## Passo 1: estabeleça uma linha de base funcional na CLI

Use a CLI e a VM de uma mesma versão do Runtime, além do servidor de linguagem correspondente e de um cliente que suporte LSP e DAP. Salve os dois arquivos abaixo no mesmo diretório de lição gravável. Execute os comandos de terminal a partir desse diretório e abra-o como o workspace do editor.

### hello.vs

```VeroScript
import "lesson-utils.vs";

namespace Lesson
{
	int twice(int value)
	{
		return value * 2;
	}
}

int main(string[] args)
{
	std::chrono::now();
	int value = Lesson::twice(lessonSeed());
	print("value={}, argc={}", value, len(args));
	return 0;
}
```

### lesson-utils.vs

```VeroScript
export int lessonSeed()
{
	return 21;
}
```

```powershell
veroscript --version
veroscript --check hello.vs
veroscript --vm-backend=vs-bytecode --backend=vm hello.vs red blue
```

A verificação tem êxito sem executar o script. A execução imprime `value=42, argc=2` e encerra com código zero.

Se a verificação falhar, corrija o projeto ou a instalação antes de configurar o editor. O servidor de linguagem usa a mesma análise voltada ao compilador, portanto um resultado diferente geralmente indica caminhos, macros ou catálogos diferentes.

## Passo 2: inicie o servidor de linguagem

Configure o editor para iniciar o `veroscript-lsp` da versão correspondente sobre entrada e saída padrão. O editor envia `initialize`, aguarda a resposta e depois envia `initialized`. Use a raiz do projeto como a raiz do workspace.

Adicione os campos abaixo aos `params` da solicitação `initialize` junto com as capacidades do workspace e do cliente. Inicie o servidor no diretório da lição para que `.` nomeie esse diretório. Se o editor o iniciar em outro lugar, use o caminho absoluto do diretório, por exemplo `C:/work/project` no Windows. Em outro projeto, defina `stdlibPath` apenas quando precisar apontar o servidor para um diretório separado de biblioteca padrão.

```json
{
	"locale": "pt-BR",
	"initializationOptions": {
		"veroscript": {
			"importPaths": [
				"."
			]
		}
	}
}
```

Se o cliente suportar registro dinâmico de arquivos monitorados, o servidor solicita observadores para `**/*.vs` e `**/*.vslib` após `initialized`. Caso contrário, configure esses padrões no cliente ou envie notificações `workspace/didChangeWatchedFiles` explicitamente.

Abra um documento `.vs` e deixe o editor enviar `didOpen`. O servidor mantém o buffer aberto em memória, de modo que arquivos importados podem ser analisados antes de serem salvos. Use notificações incrementais `didChange`; versões obsoletas de documentos são ignoradas.

## Passo 3: exercite a assistência do editor

Abra o `hello.vs` que você salvou no passo 1.

1. Introduza temporariamente um erro de sintaxe ou de tipo e confirme que diagnósticos são publicados; depois desfaça o erro.
2. Substitua `std::chrono::now();` por `std`, posicione o cursor após ele, invoque o autocompletar e aceite o namespace; ele insere `std::`. Digite `ch` e aceite `chrono`; ele insere `chrono::`, permitindo inspecionar seus membros. Conclua a linha como `std::chrono::now();` para que o exemplo permaneça válido. O autocompletar de namespace adiciona `::` apenas quando já não existe um logo após o intervalo substituído.
3. Substitua temporariamente `Lesson::twice(lessonSeed())` por `Lesson::tw` e solicite autocompletar. Se o cliente anunciar `textDocument.completion.completionItem.snippetSupport`, verifique o espaço reservado de parâmetro para `twice`. Restaure a chamada original antes de continuar.
4. Passe o cursor sobre um segmento de namespace, função ou tipo e inspecione seus detalhes resolvidos.
5. Vá para a definição de `lessonSeed` a partir de sua chamada em `hello.vs` e verifique se ele abre `lesson-utils.vs`. Encontre `Lesson` e `main` nos símbolos do documento, depois pesquise `Lesson::twice` com `workspace/symbol` e resolva um resultado com `workspaceSymbol/resolve`.
6. Resolva um item de autocompletar para inspecionar sua documentação Markdown quando disponível. Abra o link na linha `import "lesson-utils.vs";`.
7. Solicite tokens semânticos e depois solicite um delta de tokens semânticos com o identificador do resultado anterior.
8. Prepare uma renomeação em `Lesson`, renomeie-o para `Practice` e verifique se sua declaração e a chamada qualificada mudam juntas.
9. Formate o documento, depois formate um intervalo selecionado e verifique se a edição cobre suas linhas completas. Experimente `source.formatDocument`. Para experimentar `source.organizeImports`, duplique a linha de importação uma vez e verifique se a ação remove a duplicata. Salve ambos os arquivos antes de executar `veroscript --check hello.vs` novamente.

Autocompletares genéricos e chamáveis podem usar snippets LSP quando aplicável. O servidor envia snippets apenas quando o cliente anuncia `textDocument.completion.completionItem.snippetSupport`; outras inserções usam texto simples. Namespaces da biblioteca padrão são destinos úteis de autocompletar/navegação, mas não são renomeáveis. Ações de código incluem formatação completa e remoção conservadora de importações duplicadas exatas; nenhuma das ações reescreve código-fonte não relacionado.

## Passo 4: adicione metadados de host quando o projeto usar vinculações

Siga esta etapa se estiver trabalhando em um projeto que usa vinculações de host. Os dois arquivos da lição podem ir diretamente para o passo 5.

Exporte ou obtenha os catálogos de vinculação usados pelo host e adicione-os a `initializationOptions.veroscript.bindingCatalogPaths` na mesma ordem usada pelo projeto. O servidor mescla os catálogos e fornece suas funções, tipos, membros, anotações, templates genéricos e documentação para autocompletar, hover, símbolos e análise.

Edite um catálogo enquanto o servidor estiver em execução. Na próxima solicitação ele é recarregado e os documentos abertos são reanalisados. Lembre-se de que um catálogo descreve apenas a interface do host; o host ainda precisa registrar a implementação em tempo de execução.

## Passo 5: alterne o idioma de diagnóstico

Defina a tag BCP 47 desejada em `initialize.locale` antes de abrir documentos:

```json
{
	"locale": "pt-BR"
}
```

Reinicie o servidor de linguagem com o novo `locale`. Introduza o mesmo erro temporário do passo 3 e compare o código de diagnóstico e a mensagem traduzida. O código permanece o mesmo e traduções ausentes recorrem a `en-US`. Corrija o erro e salve o arquivo antes de depurar.

## Passo 6: inicie o depurador

Escolha um transporte no cliente DAP. Use entrada e saída padrão quando o cliente iniciar o adaptador com este comando a partir do diretório da lição.

```powershell
veroscript --debug hello.vs
```

Para um cliente iniciado separadamente, inicie o adaptador TCP a partir do diretório da lição e conecte o cliente a `127.0.0.1:4711`.

```powershell
veroscript --debug --dap-port=4711 hello.vs
```

Para predefinir argumentos do script com o transporte de entrada e saída padrão, use o comando abaixo no lugar do primeiro.

```powershell
veroscript --debug hello.vs red blue
```

No cliente, inicie `hello.vs` com o diretório da lição como `cwd`. Defina um ponto de interrupção na linha `print` e use `["red", "blue"]` como `args` de inicialização, ou omita `args` se os tiver predefinido com a CLI. Quando a execução parar no ponto de interrupção, continue e espere `value=42, argc=2` na saída de depuração. A sequência de solicitações e as opções são descritas na [referência de depuração](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md).

Para uma solicitação DAP `launch` ou `attach`, use `program` ou `source` inline e passe `args` para `main(string[] args)`. Use `input` para a entrada padrão do script, `env` para substituições de ambiente, `cwd` para o diretório de trabalho e `stdlibSearchPaths` para raízes da biblioteca padrão. A entrada do script é separada do fluxo do protocolo DAP. Caminhos relativos usam `cwd`, ou `workspace` quando nenhum diretório de trabalho é fornecido.

Depuração, intervalos de inicialização retidos e limpeza limitada usam o caminho da VM para que pontos de interrupção, execução passo a passo e variáveis sejam estáveis. Meça desempenho com uma execução normal sem depuração.

Os argumentos de `initialize` do DAP aceitam um `locale` BCP 47 para mensagens de diagnóstico e erro. Clientes devem decidir com base nos campos de sucesso e erro do DAP em vez do texto traduzido da mensagem.

Pontos de interrupção de linha no código-fonte usam `setBreakpoints`. Pontos de interrupção de exceção e função não são suportados; suas solicitações falham explicitamente, portanto um cliente não deve exibir essas classes de ponto de interrupção como ativas.

Após `configurationDone`, um host de transporte confirma a solicitação e executa a VM em um worker de execução. Use `pause` para solicitar uma pausa cooperativa de uma VM em execução; o evento `stopped` resultante tem motivo `pause`. Use `continue`, `next`, `stepIn` ou `stepOut` para retomar e use `terminate` para solicitar cancelamento. O protocolo permanece responsivo enquanto a VM está em execução. `disconnect` encerra por padrão um depurado iniciado, mas não um anexado; em um host TCP multissessão, `terminateDebuggee=false` mantém o listener disponível.

Durante a execução, `std::console::write` e `std::console::error` produzem saída sem quebra de linha. Chame `std::console::flush()` para tornar imediatamente visível um fragmento de progresso. O adaptador encaminha saída padrão e saída de erro como eventos de saída DAP separados antes que o processo encerre.

Encerre uma sessão LSP com `shutdown` seguido de `exit`; encerre a sessão DAP por meio do cliente para que o adaptador possa liberar o processo de depuração.

## Exercícios

1. Adicione um caminho de importação e faça um módulo resolver de forma idêntica na CLI e no LSP.
2. Envie uma versão mais antiga de `didChange` após uma mais recente e confirme que o buffer mais recente permanece ativo.
3. Adicione um catálogo de vinculação e verifique se uma função documentada do host aparece no autocompletar e no hover.
4. Altere `initialize.locale` para outro idioma empacotado e confirme que os códigos de diagnóstico e os resultados do script não mudam.
5. Envie `workspace/didChangeWatchedFiles` após alterar um módulo importado em disco e confirme que os diagnósticos de documentos abertos são atualizados.

Para o contrato de protocolo, leia a [referência do Servidor de Linguagem](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/lsp.md). Para a camada pública de consultas, leia a [referência do módulo Tooling](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/index.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/17-tooling-workflow.md) · [de-DE](../../de-DE/toolchain/17-tooling-workflow.md) · [es-ES](../../es-ES/toolchain/17-tooling-workflow.md) · [fr-FR](../../fr-FR/toolchain/17-tooling-workflow.md) · [it-IT](../../it-IT/toolchain/17-tooling-workflow.md) · [ja-JP](../../ja-JP/toolchain/17-tooling-workflow.md) · [ko-KR](../../ko-KR/toolchain/17-tooling-workflow.md) · [pt-BR](17-tooling-workflow.md) · [ru-RU](../../ru-RU/toolchain/17-tooling-workflow.md) · [zh-CN](../../zh-CN/toolchain/17-tooling-workflow.md) · [zh-TW](../../zh-TW/toolchain/17-tooling-workflow.md)
