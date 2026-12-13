# 08: Strings, arquivos e caminhos

Este tutorial conclui uma pequena tarefa: ler um arquivo de texto, limpar seu conteúdo e gravar o resultado em outro arquivo. Ele usa juntos os módulos de string, E/S e caminhos.

## Passo 1: prepare o diretório de trabalho

Crie `input.txt` ao lado do script:

```text
  VeroScript
  is practical
```

Crie `clean_text.vs`:

```VeroScript
import "io.vs";
import "path.vs";
import "string.vs";

int main()
{
	string input_path = "input.txt";
	string output_path = std::filesystem::join_path("output", "clean.txt");

	if (!std::filesystem::is_file(input_path))
	{
		print("missing: " + input_path);
		return 1;
	}

	std::filesystem::mkdir(std::filesystem::dirname(output_path));
	string content = std::io::read_file(input_path);
	string cleaned = std::strings::trim(content);
	std::io::write_file(output_path, cleaned + "\n");

	print("wrote " + output_path);
	return 0;
}
```

`io.vs` lida com arquivos e diretórios, `path.vs` une caminhos e `string.vs` limpa texto. Manter essas responsabilidades separadas evita lógica manual de caminhos e auxiliares repetidos de strings.

## Passo 2: execute e inspecione o resultado

```powershell
veroscript --check clean_text.vs
veroscript clean_text.vs
Get-Content output/clean.txt
```

O arquivo de saída tem seus espaços em branco ASCII iniciais e finais removidos. `trim` remove os bytes `0x09` até `0x0D` e espaço (`0x20`) apenas nas extremidades; ele preserva bytes internos e não ASCII. `is_file` segue links simbólicos e informa se a entrada resolve para um arquivo regular. `read_file` e `write_file` resolvem caminhos relativos a partir do diretório de trabalho atual, portanto preste atenção a onde o comando do terminal está sendo executado.

## Passo 3: processe linhas individuais

Quando cada linha precisa de tratamento separado, divida e una o texto:

```VeroScript
import "io.vs";
import "string.vs";

int main()
{
	string content = std::io::read_file("input.txt");
	array<string> lines = std::strings::split(content, "\n");
	array<string> cleaned = array<string>();

	for (string line : lines)
	{
		if (std::strings::trim(line) != "")
		{
			cleaned.push(std::strings::trim(line));
		}
	}

	std::io::write_file(
		"clean-lines.txt",
		std::strings::join(cleaned, "\n") + "\n");
	return 0;
}
```

Texto no Windows pode usar `\r\n`. Se a entrada puder vir de várias plataformas, trate `\r` explicitamente em vez de assumir uma única convenção de quebra de linha.

## Passo 4: formate o resultado

Após processar o arquivo, um resumo legível costuma ser útil. `format` usa campos entre chaves e retorna uma string; a forma multiargumento de `print` usa o mesmo dialeto:

```VeroScript
import "string.vs";

int main()
{
	string path = "output/clean.txt";
	int line_count = 2;
	string summary = format("wrote {}, lines={}", path, line_count);
	print(summary);
	printf("status=%s%%\n", "100");
	return 0;
}
```

Use `formatf` ou `printf` quando conversões no estilo printf forem necessárias. Não coloque sintaxe `%d` ou `%.2f` em uma string `format`. Consulte [Comportamento de strings na linguagem](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/strings.md#formatting) para campos, largura, precisão e conversões.

## Exercícios

1. Altere a extensão de saída para `.clean.txt` com `std::filesystem::change_extension`.
2. Imprima `std::filesystem::basename`, `dirname` e `extension` do arquivo de entrada.
3. Se a saída já existir, acrescente um registro de processamento com `std::io::append_file`.
4. Gere o resumo com `format` e depois experimente usar `formatf` para imprimir uma duração com duas casas decimais.
5. Exclua `output/clean.txt`, verifique `output` com `std::filesystem::is_directory` e remova o diretório vazio com `std::filesystem::remove_dir`.

Compare com [`examples/path_helpers.vs`](../../../../../VeroScript/Resources/Scripts/examples/path_helpers.vs). As APIs completas estão em [E/S](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/io.md), [Caminhos](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/path.md) e [Strings](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/string.md).

Próximo: [Concorrência e eventos](09-concurrency-and-events.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/standard-library/08-strings-files-and-paths.md) · [de-DE](../../de-DE/standard-library/08-strings-files-and-paths.md) · [es-ES](../../es-ES/standard-library/08-strings-files-and-paths.md) · [fr-FR](../../fr-FR/standard-library/08-strings-files-and-paths.md) · [it-IT](../../it-IT/standard-library/08-strings-files-and-paths.md) · [ja-JP](../../ja-JP/standard-library/08-strings-files-and-paths.md) · [ko-KR](../../ko-KR/standard-library/08-strings-files-and-paths.md) · [pt-BR](08-strings-files-and-paths.md) · [ru-RU](../../ru-RU/standard-library/08-strings-files-and-paths.md) · [zh-CN](../../zh-CN/standard-library/08-strings-files-and-paths.md) · [zh-TW](../../zh-TW/standard-library/08-strings-files-and-paths.md)
