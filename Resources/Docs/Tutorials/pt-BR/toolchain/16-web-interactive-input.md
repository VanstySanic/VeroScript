# 16: Entrada interativa no WebAssembly SDK

Pré-requisitos: use o wrapper TypeScript do SDK correspondente e o par normal `veroscript-engine.mjs`/`.wasm` em um projeto TypeScript com módulos ES e top-level await. Compile o wrapper e esta lição juntos, implante seus arquivos JavaScript e de motor com URLs relativas válidas e sirva o aplicativo no navegador por HTTP. O exemplo importa o arquivo emitido `veroscript-webassembly.js`; ajuste esse caminho para o seu projeto. Consulte o [guia de implantação WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md).

Use `runSourceInteractive` para scripts que chamam `read_line`, entrada tipada/por token ou `pause`. O frontend fornece uma linha lógica de forma assíncrona enquanto a VM mantém o estado completo do script.

```typescript
import { createVeroScriptRuntime } from "./veroscript-webassembly.js";

const runtime = await createVeroScriptRuntime();
try {
	const lines = ["Ada", "3"];
	const result = await runtime.runSourceInteractive(
		`import "io.vs";
int main()
{
	print(std::io::read_line());
	return std::io::read_int();
}`,
		{ async readLine() { return lines.shift() ?? null; } },
	);
	console.log(result.output, result.exitCode);
}
finally
{
	runtime.dispose();
}
```

Resultado esperado: `result.success` é `true`, `result.output` é `Ada\n` e `result.exitCode` é `3`. O provedor de entrada fornece duas linhas, `Ada` e `3`; um código de saída inteiro 3 não é uma falha do motor. Essa entrada fixa torna a primeira execução repetível antes de conectar uma interface de terminal.

Retorne `null` para EOF. Não chame outra operação do runtime nem `dispose` enquanto houver entrada pendente. Coloque o runtime em um Worker e encerre esse Worker para interromper um script sem limite. Exercício: substitua o array pela Promise da sua interface de terminal.

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/16-web-interactive-input.md) · [de-DE](../../de-DE/toolchain/16-web-interactive-input.md) · [es-ES](../../es-ES/toolchain/16-web-interactive-input.md) · [fr-FR](../../fr-FR/toolchain/16-web-interactive-input.md) · [it-IT](../../it-IT/toolchain/16-web-interactive-input.md) · [ja-JP](../../ja-JP/toolchain/16-web-interactive-input.md) · [ko-KR](../../ko-KR/toolchain/16-web-interactive-input.md) · [pt-BR](16-web-interactive-input.md) · [ru-RU](../../ru-RU/toolchain/16-web-interactive-input.md) · [zh-CN](../../zh-CN/toolchain/16-web-interactive-input.md) · [zh-TW](../../zh-TW/toolchain/16-web-interactive-input.md)
