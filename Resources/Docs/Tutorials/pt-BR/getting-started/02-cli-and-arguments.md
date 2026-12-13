# 02: Verificação, execução e leitura de argumentos

Assim que um script aceita entradas diferentes, fixar dados diretamente no código-fonte torna-se inconveniente. Este tutorial lê argumentos de linha de comando e usa `--check` para validar o programa antes de executá-lo.

## Passo 1: aceite argumentos

Crie `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	print("argc=" + to_string(len(args)));
	for (int i = 0; i < len(args); i = i + 1)
	{
		print(args[i]);
	}
	return 0;
}
```

`main(string[] args)` recebe os argumentos após o caminho do script. O nome do arquivo do script não é incluído em `args`, portanto `len(args)` é o número de valores passados ao script.

## Passo 2: passe argumentos

```powershell
veroscript --check argv_echo.vs
veroscript argv_echo.vs red blue
```

A saída é semelhante a:

```text
argc=2
red
blue
```

Os argumentos chegam como strings. Conversões numéricas como `to_int` aceitam valores numéricos ou booleanos; elas não analisam strings. Se um argumento precisar conter um número, defina e valide seu formato de texto antes de calcular com ele. Consulte [Funções de conversão](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/builtins.md#conversions).

## Passo 3: crie uma ferramenta de saudação

Salve o programa a seguir como `greet.vs` no mesmo diretório de `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	string name = "world";
	if (len(args) > 0)
	{
		name = args[0];
	}

	print("hello, " + name);
	return 0;
}
```

Verifique o programa e execute-o sem e com um argumento:

```powershell
veroscript --check greet.vs
veroscript greet.vs
veroscript greet.vs VeroScript
```

A primeira execução usa o valor padrão; a segunda usa o primeiro argumento no lugar.

## Passo 4: escolha um backend de execução

A execução normal usa o backend `mixed` por padrão. Você pode selecionar um backend explicitamente ao comparar modos de execução:

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm argv_echo.vs one two
veroscript --jit-backend="/path/to/Jit" --backend=jit argv_echo.vs one two
```

Use o comando VM com o interpretador fornecido pelo Runtime. Antes de testar o comando JIT, substitua `/path/to/Jit` por um backend compatível; uma falha de carregamento interrompe antes de o script executar. Em caso de sucesso, ambos os comandos passam `one` e `two` para `argv_echo.vs` como antes. Para padrões de projeto, seleção automática e desativação do JIT, consulte a [referência de backend da CLI](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md#cli-backend-policy).

A depuração usa o caminho de depuração da VM. Por enquanto, lembre-se do fluxo: use `--check` durante o desenvolvimento e selecione um backend apenas quando tiver um motivo para comparar ou restringir a execução.

## Exercícios

1. Se nenhum argumento for fornecido, imprima `usage: greet.vs <name>` e retorne um código diferente de zero.
2. Leia um segundo argumento, verifique se ele existe e imprima seu comprimento com `len`.
3. Compare os diagnósticos de `--lang en-US` e `--lang pt-BR`.

Próximo: [Valores, condições e loops](../language/03-values-and-control-flow.md).

O exemplo completo é [`examples/argv_echo.vs`](../../../../../VeroScript/Resources/Scripts/examples/argv_echo.vs). Consulte a [referência da CLI](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) para ver todas as opções.

Para comparações de desempenho, use uma execução normal com entradas e backend fixos e permita aquecimento (warm-up). Depuração, inicialização retida e limpeza limitada usam a VM; funções comuns elegíveis em sessões persistentes podem usar o JIT selecionado. O cache de bytecode reduz o trabalho de compilação na inicialização. O comportamento e os limites do cache JIT de sessão são descritos no [guia de incorporação C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md#threads-and-hot-reload).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/getting-started/02-cli-and-arguments.md) · [de-DE](../../de-DE/getting-started/02-cli-and-arguments.md) · [es-ES](../../es-ES/getting-started/02-cli-and-arguments.md) · [fr-FR](../../fr-FR/getting-started/02-cli-and-arguments.md) · [it-IT](../../it-IT/getting-started/02-cli-and-arguments.md) · [ja-JP](../../ja-JP/getting-started/02-cli-and-arguments.md) · [ko-KR](../../ko-KR/getting-started/02-cli-and-arguments.md) · [pt-BR](02-cli-and-arguments.md) · [ru-RU](../../ru-RU/getting-started/02-cli-and-arguments.md) · [zh-CN](../../zh-CN/getting-started/02-cli-and-arguments.md) · [zh-TW](../../zh-TW/getting-started/02-cli-and-arguments.md)
