# 16: Entrada interactiva en el SDK de WebAssembly

Requisitos previos: usa el envoltorio TypeScript del SDK coincidente y el par normal `veroscript-engine.mjs`/`.wasm` en un proyecto TypeScript con módulos ES y `await` de nivel superior. Compila juntos el envoltorio y esta lección, despliega sus archivos JavaScript y del motor con URL relativas funcionales y sirve la aplicación del navegador por HTTP. El ejemplo importa el archivo emitido `veroscript-webassembly.js`; ajusta esa ruta a tu proyecto. Consulta la [guía de despliegue WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md).

Usa `runSourceInteractive` para scripts que llamen a `read_line`, entrada tipada/por tokens o `pause`. El frontend suministra una línea lógica de forma asíncrona mientras la VM mantiene todo el estado del script.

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

Resultado esperado: `result.success` es `true`, `result.output` es `Ada\n` y `result.exitCode` es `3`. El proveedor de entrada suministra dos líneas, `Ada` y `3`; un código de salida entero de 3 no es un fallo del motor. Esta entrada fija hace repetible la primera ejecución antes de conectar una interfaz de terminal.

Devuelve `null` para EOF. No llames a otra operación del runtime ni a `dispose` mientras haya entrada pendiente. Coloca el runtime en un Worker y termina ese Worker para detener un script sin límite. Ejercicio: sustituye el array por la `Promise` de tu interfaz de terminal.

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/16-web-interactive-input.md) · [de-DE](../../de-DE/toolchain/16-web-interactive-input.md) · [es-ES](16-web-interactive-input.md) · [fr-FR](../../fr-FR/toolchain/16-web-interactive-input.md) · [it-IT](../../it-IT/toolchain/16-web-interactive-input.md) · [ja-JP](../../ja-JP/toolchain/16-web-interactive-input.md) · [ko-KR](../../ko-KR/toolchain/16-web-interactive-input.md) · [pt-BR](../../pt-BR/toolchain/16-web-interactive-input.md) · [ru-RU](../../ru-RU/toolchain/16-web-interactive-input.md) · [zh-CN](../../zh-CN/toolchain/16-web-interactive-input.md) · [zh-TW](../../zh-TW/toolchain/16-web-interactive-input.md)
