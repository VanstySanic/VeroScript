# Extensões de compilação de script

## Consultas de declaração

`context.declarations(target, module, owner)` filtra declarações por alvo, ID do módulo e ID do proprietário em sua ordem original. Uma string vazia de módulo ou proprietário deixa essa dimensão irrestrita. `context.has_top_level_function("::Example::run")` verifica funções de nível superior no módulo atual. Um processador pode substituir um tipo e então adicionar declarações permitidas na mesma fase usando o ID do proprietário original.

<a id="source-extension-activation"></a>

Use uma extensão fornecida pelo seu host ou aplicação para processar anotações ou gerar declarações antes da verificação normal. Ative extensões em código-fonte com `import compiler` no início do arquivo de entrada, após comentários opcionais e importações anteriores de compilador. Um `import` comum não executa o registro de extensão.

## Extensão descritiva

Salve o primeiro arquivo como `notes.vs` e o segundo como `main.vs`. Esta extensão apenas documenta `@Note`; ela não gera comportamento de negócio.

```VeroScript
import "compiler.vs";

export void register_extension(std::compiler::registration reg)
{
	std::compiler::annotation_definition note = std::compiler::annotation_definition();
	note.name = "@Note";
	std::compiler::configuration_value label = std::compiler::configuration("note.text");
	note.documentation = label.exists() ? label.value() : "A descriptive annotation.";
	note.targets = array<std::compiler::target>{std::compiler::target::class_type};
	reg.register_annotation(note);
}
```

```VeroScript
import compiler "notes.vs";

@Note class Message {};

int main()
{
	type<Message> info = type<Message>();
	print(info.annotation(0).definition().documentation());
	return 0;
}
```

```sh
veroscript --backend=vm --check main.vs
veroscript --backend=vm main.vs
```

O programa imprime `A descriptive annotation.`. A biblioteca padrão do Runtime deve incluir `compiler.vs`. `core.vs` não reexporta essa entrada exclusiva de compilação.

## Extensões empacotadas e limites

`compiler-package` produz uma extensão `.vslib` sem executar o registro. Para consumi-la, salve `consumer.vs` com o mesmo programa de negócio, mas omita `import compiler`, e então selecione `notes.vslib` explicitamente. Não ative as cópias em código-fonte e em pacote juntas.

```sh
veroscript compiler-package notes.vs notes.vslib
veroscript --backend=vm --compiler-extension notes.vslib consumer.vs
```

Veja [Ferramenta de linha de comando — Extensões de compilação de script](../../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md#cli-compiler-options).

```sh
veroscript --backend=vm --compiler-extension notes.vslib --compiler-config "note.text=Configured annotation." consumer.vs
```

```text
Configured annotation.
```

[Anotações](../language-basics/annotations.md)

O orçamento total padrão de extensão é de 1.000.000 de instruções da VM e 2.000 ms. Um valor zero desativa o orçamento correspondente; os limites não interrompem um callback nativo bloqueante.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md) · [en-US](../../en-US/standard-library/compiler.md) · [de-DE](../../de-DE/standard-library/compiler.md) · [es-ES](../../es-ES/standard-library/compiler.md) · [fr-FR](../../fr-FR/standard-library/compiler.md) · [it-IT](../../it-IT/standard-library/compiler.md) · [ja-JP](../../ja-JP/standard-library/compiler.md) · [ko-KR](../../ko-KR/standard-library/compiler.md) · [pt-BR](compiler.md) · [ru-RU](../../ru-RU/standard-library/compiler.md) · [zh-CN](../../zh-CN/standard-library/compiler.md) · [zh-TW](../../zh-TW/standard-library/compiler.md)
