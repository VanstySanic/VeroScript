# 12: Vinculações de host e integração de scripts

Um caso de uso importante do VeroScript é incorporá-lo em um host C++. O host cria um motor ou sessão e registra funções e tipos; o script chama a superfície pública estável. Este tutorial primeiro usa um catálogo de vinculação para tornar essa fronteira concreta e depois descreve a ordem de integração.

## Passo 1: inspecione um catálogo de vinculação

Um catálogo de vinculação descreve a API do host em JSON. Copie [bindings.sample.json](../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) destes recursos de documentação ou da distribuição separada Resources para um diretório de lição gravável como `bindings.sample.json`. Arquivos de SDK não incluem exemplos. Execute os comandos abaixo a partir desse diretório de lição:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Um catálogo inclui campos de nível superior como `version`, `functions`, `genericTypeTemplates`, `types`, `typeAliases` e `annotations`. Ele descreve uma interface; não substitui o código de registro em C++ nem fornece uma implementação de runtime por si só.

Trate o catálogo como a lista de interface visível ao compilador: uma função requer pelo menos `name`, `returnType` e `paramTypes`; objetos de host e contêineres também precisam dos metadados correspondentes de tipo de host, elemento ou chave/valor. Parâmetros por referência usam `paramFlags` em paralelo com `paramTypes`, e anotações de parâmetros usam `paramAnnotations` em paralelo. Esses campos devem corresponder à assinatura de registro em C++.

Por exemplo, a entrada da função `host_add` no catálogo de exemplo usa dois parâmetros `int` e anota o primeiro parâmetro:

```json
{
	"name": "host_add",
	"returnType": "int",
	"paramTypes": [
		"int",
		"int"
	],
	"paramFlags": [
		0,
		0
	],
	"paramAnnotations": [
		[
			{
				"name": "HOST_PARAM",
				"arguments": [
					{
						"name": "DisplayName",
						"value": "Left"
					}
				]
			}
		],
		[]
	]
}
```

Não trate arrays de metadados do catálogo como implementações de runtime; eles descrevem apenas a interface e a superfície de ferramentas. Consulte [Referência de vinculações de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md) para cada campo, nomes de tipos suportados, templates genéricos, aliases e limites de JSON.

## Passo 2: chame capacidades do host a partir de um script

Depois que o host registra uma função, um script pode chamá-la como uma declaração comum. Por exemplo, suponha que o host registrou `HostLog`:

```VeroScript
int main()
{
	HostLog("script started");
	return 0;
}
```

Para um tipo com membros estáticos, o script normalmente usa o nome do tipo:

```VeroScript
int main()
{
	int value = HostMath::clamp(120, 0, 100);
	print(value);
	return 0;
}
```

Esses nomes apenas demonstram a forma da chamada; os nomes reais devem vir do registro e do catálogo do host.

## Passo 3: integre em ordem

No host C++, use esta sequência:

Antes da execução, selecione uma VM compatível por meio de `FEngineConfig::VmBackendFactory`/`VmBackendPath` ou da API de seleção de Session. Apenas vincular o SDK C++ não seleciona um interpretador. Processadores de compilação em script também precisam de uma VM. Siga [VeroScriptBytecodeVm](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/pt-BR/index.md) para os destinos de SDK e configuração obrigatórios.

1. Crie um `VeroScriptEngine` ou uma `VeroScriptSession` de longa duração.
2. Registre funções nativas, tipos de host, membros e operadores.
3. Adicione documentação e metadados de parâmetros para APIs que as ferramentas devem expor.
4. Exporte ou carregue o catálogo de vinculação e execute `bindings validate`.
5. Chame `CheckSource`/`CheckFile` primeiro e, depois que a verificação tiver êxito, `RunSource`/`RunFile`.
6. Preserve diagnósticos para falhas de verificação e execução em vez de retornar apenas um booleano.

Editores, jogos e ferramentas de host com longo tempo de vida de script normalmente usam `VeroScriptSession` para módulos, vinculações, estado de execução e hot reload. Execuções únicas podem usar os pontos de entrada de código-fonte e arquivo em `VeroScriptEngine`.

### Exercício opcional para um host que recarrega aplicativos

Comece com um aplicativo carregado e um SDK Session que forneça `ValidatePreparedReload`. Na thread proprietária ociosa, prepare uma substituição com `PrepareReloadApplication`. No callback de validação, use `VisitGlobal` para verificar um valor conhecido e retorne `false` uma vez para testar a rejeição. Espere que o aplicativo anterior permaneça ativo e que `GetReloadStatus()` informe `RolledBack` se a restauração tiver êxito. Em seguida, prepare uma substituição válida e aceite-a. Espere o estado `Prepared` até chamar `CommitReload`. Consulte [validação de recarregamento preparado](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md#prepared-reload-validation) para tempos de vida de visitantes e tratamento de erros.

## Passo 4: mantenha a interface estável

Trate vinculações como uma API versionada. Adicionar uma função normalmente é uma extensão compatível; remover membros, alterar tipos de parâmetros, alterar valores de enum ou alterar semântica de propriedade pode quebrar scripts. Antes de lançar uma versão do host, verifique:

- O catálogo de vinculação valida com sucesso.
- Os scripts passam em `--check`.
- A tabela de registro corresponde ao catálogo.
- Tempos de vida de objetos, structs e handles estão documentados.

Se um membro estático registrado do host tiver um parâmetro explícito `HostObject`, você também pode testar a fronteira anulável com `nullptr`. O callback recebe um handle de objeto de host vazio, portanto verifique-o antes de desreferenciar a carga útil. Um receptor de instância nulo continua sendo inválido.

## Exercícios

1. Projete um nome estável, lista de parâmetros e tipo de retorno para uma função do host.
2. Adicione documentação curta e descrições de parâmetros à vinculação.
3. Modifique uma entrada do catálogo e execute tanto a validação do catálogo quanto a verificação do script.

Consulte [Integração de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md) e [Vinculações de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md) para os limites completos.

Próximo: [Reflexão em tempo de execução](13-reflection.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/advanced/12-host-bindings.md) · [de-DE](../../de-DE/advanced/12-host-bindings.md) · [es-ES](../../es-ES/advanced/12-host-bindings.md) · [fr-FR](../../fr-FR/advanced/12-host-bindings.md) · [it-IT](../../it-IT/advanced/12-host-bindings.md) · [ja-JP](../../ja-JP/advanced/12-host-bindings.md) · [ko-KR](../../ko-KR/advanced/12-host-bindings.md) · [pt-BR](12-host-bindings.md) · [ru-RU](../../ru-RU/advanced/12-host-bindings.md) · [zh-CN](../../zh-CN/advanced/12-host-bindings.md) · [zh-TW](../../zh-TW/advanced/12-host-bindings.md)
