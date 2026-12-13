# Toolchain

La toolchain di VeroScript copre verifica ed esecuzione di script, creazione di pacchetti, debug, generazione AOT, cataloghi di binding, integrazione host e SDK per browser e host multilinguaggio.

## Mappa della documentazione

- [Indice degli esempi](../../../../../VeroScript/Resources/Docs/User/it-IT/examples.md): esempi eseguibili organizzati per argomenti di linguaggio, libreria standard e toolchain.
- [SDK C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/index.md): incorporamento nativo, binding host, AOT, frontend C++, BindGen e Transpiler.
- [Strumento a riga di comando](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md): esecuzione, verifica, percorsi di importazione, macro, backend e variabili d'ambiente.
- [Pacchetti e distribuzione](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/packages.md): `.vsapp`, `.vslib`, versioni dei pacchetti, ispezione e regole di distribuzione.
- [Debug](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md): DAP su standard input/output, debug TCP e sessioni editor.
- [Modulo Tooling](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/index.md): analizzatore, formattatore, language server, query del workspace e trasporto debug.
- [Language Server Protocol](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/lsp.md): trasporto, ciclo di vita, capacità, sincronizzazione, configurazione e localizzazione.
- [SDK WebAssembly/WASM](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md): wrapper TypeScript, rilevamento dei cataloghi linguistici, file virtuali, ABI C e confini del browser.
- [SDK Python](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/index.md): sessione CPython, valori, binding host, pacchetti, riflessione e confine di localizzazione.
- [SDK C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/index.md): sessione .NET gestita, valori, binding host, pacchetti, riflessione e regole di proprietà.
- [SDK Java](../../../../../Extensions/Language/Java/Resources/Docs/User/it-IT/index.md): sessione JNI su JVM desktop (JDK 17+), valori, binding host, pacchetti, riflessione e strumenti sorgente Java.
- [Adattatori di linguaggio](source-adapters.md): adattatori host desktop e mobile e strumenti sorgente per JavaScript, TypeScript, Lua, Rust e Visual Basic.
- [SDK Interop](../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md): sessioni multilinguaggio, handle di valore, binding, pacchetti, callback e regole di threading.
- Incorporamento mobile: sessioni e runner di incorporamento nativo [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md), [Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/it-IT/index.md) e [iOS](../../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/it-IT/index.md).
- Motori di esecuzione: backend runtime [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/it-IT/index.md) e [AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/it-IT/index.md).
- Packaging e applicazioni: [Application](../../../../../VeroScriptApplication/Resources/Docs/User/it-IT/index.md), [Build](../../../../../VeroScriptBuild/Resources/Docs/User/it-IT/index.md), [PackageManager](../../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/index.md) e [Installer](../../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md).
- [Localizzazione diagnostica](../../../../../VeroScript/Resources/Docs/User/it-IT/localization.md): directory di cultura dinamiche, corrispondenza BCP 47, cataloghi personalizzati, confini SDK e comportamento di fallback.

Mantenere compatibili i comandi della toolchain e le versioni del linguaggio. Usare `veroscript --version` per ispezionare la versione installata; selezionare la lingua diagnostica con `--lang` o `VERO_LANG`.

<!-- docs-navigation -->

---

[Guida utente](../index.md) · [VeroScript](../index.md)

Lingua: [en-US](../../en-US/toolchain/index.md) · [de-DE](../../de-DE/toolchain/index.md) · [es-ES](../../es-ES/toolchain/index.md) · [fr-FR](../../fr-FR/toolchain/index.md) · [it-IT](index.md) · [ja-JP](../../ja-JP/toolchain/index.md) · [ko-KR](../../ko-KR/toolchain/index.md) · [pt-BR](../../pt-BR/toolchain/index.md) · [ru-RU](../../ru-RU/toolchain/index.md) · [zh-CN](../../zh-CN/toolchain/index.md) · [zh-TW](../../zh-TW/toolchain/index.md)
