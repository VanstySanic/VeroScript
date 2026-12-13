# 01: Seu primeiro script

Este tutorial tem um único objetivo: criar um script, executá-lo e ver uma linha de saída.

## O que você vai aprender

- O que um programa mínimo em VeroScript contém.
- Como executar um script.
- Como verificar um script sem executá-lo.
- O que `main` e `print` fazem.

## Passo 1: crie um arquivo

Crie `hello.vs` no seu diretório de trabalho:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

Há duas partes importantes: `main` é o ponto de entrada do script e `int` retorna o status de saída do processo. `print` grava uma string na saída padrão. `void main` continua suportado, mas programas completos geralmente usam `int main` e retornam explicitamente `0` para sucesso.

## Passo 2: verifique e depois execute

Execute estes comandos a partir do diretório que contém `hello.vs`:

```powershell
veroscript --check hello.vs
veroscript hello.vs
```

A saída deve ser parecida com:

```text
Hello, World!
```

`--check` compila o arquivo e relata problemas sem executar `main`. Use-o primeiro durante o desenvolvimento e só então execute o script após a verificação ser bem-sucedida.

## Passo 3: torne a saída útil

Altere o script para:

```VeroScript
int main()
{
	string name = "Ada";
	print("Hello, " + name + "!");
	return 0;
}
```

Agora você deve ver:

```text
Hello, Ada!
```

`string name` declara uma variável string. O operador `+` concatena as duas strings.

## Se algo der errado

- Se `veroscript` não for encontrado, confirme que a CLI está instalada e no `PATH`.
- Se `hello.vs` não for encontrado, verifique o diretório atual do terminal ou passe um caminho absoluto.
- Execute `veroscript --lang pt-BR --check hello.vs` para solicitar diagnósticos em português.

## Exercícios

1. Substitua o nome pelo seu próprio nome.
2. Adicione `string language = "VeroScript";` e imprima uma frase usando ambas as variáveis.
3. Remova um ponto e vírgula, execute `--check`, leia o diagnóstico e corrija o arquivo.

Próximo: [Verificação, execução e leitura de argumentos](02-cli-and-arguments.md).

O exemplo mínimo completo é [`examples/hello.vs`](../../../../../VeroScript/Resources/Scripts/examples/hello.vs). Para sintaxe, consulte [Sintaxe básica](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/basic-syntax.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/getting-started/01-first-script.md) · [de-DE](../../de-DE/getting-started/01-first-script.md) · [es-ES](../../es-ES/getting-started/01-first-script.md) · [fr-FR](../../fr-FR/getting-started/01-first-script.md) · [it-IT](../../it-IT/getting-started/01-first-script.md) · [ja-JP](../../ja-JP/getting-started/01-first-script.md) · [ko-KR](../../ko-KR/getting-started/01-first-script.md) · [pt-BR](01-first-script.md) · [ru-RU](../../ru-RU/getting-started/01-first-script.md) · [zh-CN](../../zh-CN/getting-started/01-first-script.md) · [zh-TW](../../zh-TW/getting-started/01-first-script.md)
