# 16: Интерактивный ввод в WebAssembly SDK

Предварительные требования: используйте совместимую обёртку TypeScript из SDK и обычную пару `veroscript-engine.mjs`/`.wasm` в проекте TypeScript с ES-модулями и top-level await. Скомпилируйте обёртку и этот урок вместе, разверните их файлы JavaScript и движка с рабочими относительными URL и отдавайте браузерное приложение по HTTP. Пример импортирует сгенерированный `veroscript-webassembly.js`; скорректируйте этот путь под свой проект. См. [руководство по развёртыванию WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md).

Используйте `runSourceInteractive` для скриптов, вызывающих `read_line`, типизированный/токенный ввод или `pause`. Фронтенд асинхронно поставляет по одной логической строке, пока VM сохраняет полное состояние скрипта.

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

Ожидаемый результат: `result.success` равно `true`, `result.output` равно `Ada\n`, а `result.exitCode` равно `3`. Поставщик ввода передаёт две строки — `Ada` и `3`; целочисленный код возврата 3 не является сбоем движка. Такой фиксированный ввод делает первый запуск воспроизводимым до подключения терминального UI.

Возвращайте `null` для обозначения EOF. Не вызывайте другую операцию среды выполнения или `dispose`, пока ожидается ввод. Поместите среду выполнения в Worker и завершите этот Worker, чтобы остановить неограниченный скрипт. Упражнение: замените массив на Promise вашего терминального UI.

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/16-web-interactive-input.md) · [de-DE](../../de-DE/toolchain/16-web-interactive-input.md) · [es-ES](../../es-ES/toolchain/16-web-interactive-input.md) · [fr-FR](../../fr-FR/toolchain/16-web-interactive-input.md) · [it-IT](../../it-IT/toolchain/16-web-interactive-input.md) · [ja-JP](../../ja-JP/toolchain/16-web-interactive-input.md) · [ko-KR](../../ko-KR/toolchain/16-web-interactive-input.md) · [pt-BR](../../pt-BR/toolchain/16-web-interactive-input.md) · [ru-RU](16-web-interactive-input.md) · [zh-CN](../../zh-CN/toolchain/16-web-interactive-input.md) · [zh-TW](../../zh-TW/toolchain/16-web-interactive-input.md)
