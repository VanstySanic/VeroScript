# 16: Interaktive Eingabe im WebAssembly-SDK

Voraussetzungen: Verwenden Sie den passenden SDK-TypeScript-Wrapper und das reguläre Paar `veroscript-engine.mjs`/`.wasm` in einem TypeScript-Projekt mit ES-Modulen und Top-Level-`await`. Kompilieren Sie den Wrapper und diese Übung gemeinsam, stellen Sie deren JavaScript- und Engine-Dateien mit funktionierenden relativen URLs bereit und liefern Sie die Browser-Anwendung über HTTP aus. Das Beispiel importiert das erzeugte `veroscript-webassembly.js`; passen Sie diesen Pfad an Ihr Projekt an. Siehe den [WebAssembly-Bereitstellungsleitfaden](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md).

Verwenden Sie `runSourceInteractive` für Skripte, die `read_line`, typisierte/Token-Eingabe oder `pause` aufrufen. Das Frontend liefert asynchron eine logische Zeile, während die VM den vollständigen Skriptzustand behält.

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

Erwartetes Ergebnis: `result.success` ist `true`, `result.output` ist `Ada\n` und `result.exitCode` ist `3`. Der Eingabeanbieter liefert zwei Zeilen, `Ada` und `3`; ein ganzzahliger Exit-Code von 3 ist kein Engine-Fehler. Diese feste Eingabe macht den ersten Lauf reproduzierbar, bevor eine Terminal-Oberfläche angebunden wird.

Geben Sie `null` für EOF zurück. Rufen Sie keine weitere Runtime-Operation und kein `dispose` auf, solange eine Eingabe aussteht. Betreiben Sie die Runtime in einem Worker und beenden Sie diesen Worker, um ein unbegrenztes Skript abzubrechen. Übung: Ersetzen Sie das Array durch das Promise Ihrer Terminal-Oberfläche.

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/16-web-interactive-input.md) · [de-DE](16-web-interactive-input.md) · [es-ES](../../es-ES/toolchain/16-web-interactive-input.md) · [fr-FR](../../fr-FR/toolchain/16-web-interactive-input.md) · [it-IT](../../it-IT/toolchain/16-web-interactive-input.md) · [ja-JP](../../ja-JP/toolchain/16-web-interactive-input.md) · [ko-KR](../../ko-KR/toolchain/16-web-interactive-input.md) · [pt-BR](../../pt-BR/toolchain/16-web-interactive-input.md) · [ru-RU](../../ru-RU/toolchain/16-web-interactive-input.md) · [zh-CN](../../zh-CN/toolchain/16-web-interactive-input.md) · [zh-TW](../../zh-TW/toolchain/16-web-interactive-input.md)
