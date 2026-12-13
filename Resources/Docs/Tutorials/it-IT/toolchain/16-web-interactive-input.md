# 16: Input interattivo nell'SDK WebAssembly

Prerequisiti: usare il wrapper TypeScript SDK corrispondente e la coppia normale `veroscript-engine.mjs`/`.wasm` in un progetto TypeScript con moduli ES e top-level await. Compilare insieme il wrapper e questa lezione, distribuire i rispettivi file JavaScript e del motore con URL relativi funzionanti e servire l'applicazione browser tramite HTTP. L'esempio importa il file emesso `veroscript-webassembly.js`; adattare il percorso al proprio progetto. Vedere la [guida alla distribuzione WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md).

Usare `runSourceInteractive` per script che chiamano `read_line`, input tipizzato/a token o `pause`. Il frontend fornisce una riga logica in modo asincrono mentre la VM mantiene lo stato completo dello script.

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

Risultato atteso: `result.success` è `true`, `result.output` è `Ada\n` e `result.exitCode` è `3`. Il provider di input fornisce due righe, `Ada` e `3`; un codice di uscita intero pari a 3 non è un errore del motore. Questo input fisso rende ripetibile la prima esecuzione prima di collegare un'interfaccia terminale.

Restituire `null` per EOF. Non invocare un'altra operazione del runtime né `dispose` mentre l'input è in sospeso. Collocare il runtime in un Worker e terminare quel Worker per arrestare uno script senza limiti. Esercizio: sostituire l'array con la Promise della propria UI terminale.

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/16-web-interactive-input.md) · [de-DE](../../de-DE/toolchain/16-web-interactive-input.md) · [es-ES](../../es-ES/toolchain/16-web-interactive-input.md) · [fr-FR](../../fr-FR/toolchain/16-web-interactive-input.md) · [it-IT](16-web-interactive-input.md) · [ja-JP](../../ja-JP/toolchain/16-web-interactive-input.md) · [ko-KR](../../ko-KR/toolchain/16-web-interactive-input.md) · [pt-BR](../../pt-BR/toolchain/16-web-interactive-input.md) · [ru-RU](../../ru-RU/toolchain/16-web-interactive-input.md) · [zh-CN](../../zh-CN/toolchain/16-web-interactive-input.md) · [zh-TW](../../zh-TW/toolchain/16-web-interactive-input.md)
