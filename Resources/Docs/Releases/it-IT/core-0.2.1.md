# Guida al rilascio Core 0.2.1

Questa guida illustra le modifiche nei sorgenti Core 0.2.1 e nei prodotti associati. Ogni prodotto ha una propria versione e può essere distribuito con tempistiche diverse. Verificare i [download](https://github.com/VanstySanic/VeroScript/releases) e il manifest di rilascio per il prodotto e il target utilizzati prima di aggiornare. La tabella registra le versioni dei prodotti associate a Core 0.2.1.

## Modifiche per gli autori di script

- Mappe e insiemi, incluse le varianti ordinate e quelle che consentono chiavi duplicate, possono usare istanze di classi script come chiavi. Gli alias della stessa istanza condividono una chiave. Istanze distinte con campi uguali mantengono chiavi distinte. Le chiavi nulle e di tipo interfaccia vengono rifiutate. Vedere le [regole delle chiavi dei contenitori](../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/containers.md).
- `yield;`, `yield value;` e `await expression` supportano la sospensione guidata dall'host quando la Session C++ la abilita e la VM selezionata la supporta. Le chiamate di esecuzione ordinarie CLI e Interop restano sincrone. `task.await()` resta una chiamata bloccante. Vedere le [regole del linguaggio](../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/concurrent.md#host-driven-coroutines) e il [tutorial host C++](../../Tutorials/it-IT/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example).
- `context.declarations(target, module, owner)` filtra le dichiarazioni nei processori a tempo di compilazione. `context.has_top_level_function(name)` verifica la presenza di una funzione di livello superiore nel modulo corrente. Vedere la [guida alle estensioni del compilatore](../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/compiler.md).

## Prima di aggiornare

1. Installare un insieme compatibile di strumenti, SDK e provider nativi per il proprio target. Usare header e librerie dalla stessa build, con architettura e impostazioni del runtime C++ compatibili.
2. Riverificare i sorgenti `.vs` e ricostruire cache `.vsbc`, applicazioni `.vsapp` e librerie `.vslib` con la toolchain corrispondente. Rigenerare gli output AOT distribuiti. Core e bytecode usano `0.2.1` in questo rilascio. Le ABI C Interop e WebAssembly restano ciascuna alla `0.1.1`. Vedere [versionamento e compatibilità](../../../../VeroScript/Resources/Docs/User/it-IT/language-reference/versioning.md).

## Prodotti e strumenti

| Prodotto | Versione registrata | Cosa leggere |
| --- | --- | --- |
| Runtime | 0.2.1 | [Modifiche a CLI, debug e distribuzione applicazioni](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [Ispezione dichiarazioni e integrazione build](../../../../VeroScript/Resources/Docs/Releases/it-IT/0.2.1.md) |
| C++ SDK | 0.2.1 | [Coroutine di Session, reload e valori host](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/it-IT/0.2.1.md) |
| Interop SDK | 0.2.1 | [ABI C, chiavi oggetto e proprietà della sessione](../../../../VeroScriptInterop/Resources/Docs/Releases/it-IT/0.2.1.md) |
| Bytecode VM | 0.2.1 | [Capacità di sospensione e selezione backend](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/it-IT/0.2.1.md) |
| AsmJit | 0.2.1 | [Esecuzione nativa e diagnostica](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/it-IT/0.2.1.md) |
| C# SDK | 0.2.1 | [Ciclo di vita gestito, NuGet e output AOT](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/it-IT/0.2.1.md) |
| GUI | 0.2.1 | [Importazioni markup, riutilizzo fotogrammi e animazioni](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/it-IT/0.2.1.md) |
| RmlUi | 0.2.1 | [Modifica del testo e gestione input](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/it-IT/0.2.1.md) |
| Python SDK | 0.2.1 | [Guida SDK](../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/index.md). Il sorgente protegge i valori trattenuti durante le chiamate native e gestisce coerentemente le chiavi oggetto in [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/aot.md). |
| WebAssembly SDK | 0.2.1 | [Guida SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md). Il JSON risultato sostituisce sequenze UTF-8 non valide con `U+FFFD`. Distribuire loader, Wasm, binding e dichiarazioni dalla stessa build. |
| Estensioni VS Code | 0.2.1 ciascuna | Debug preparato in [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) e attività con percorsi assoluti senza workspace attivo sia in VeroScript sia in [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021). |
| Plugin JetBrains | 0.2.1 ciascuno | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/it-IT/index.md) aggiunge modalità di debug preparato per host compatibili. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/it-IT/index.md) migliora la validazione del nome applicazione e la navigazione diagnostica. |
| Resources | 0.2.1 | La [guida utente e i tutorial](../../User/it-IT/index.md) e gli esempi script dispongono di una distribuzione Resources separata per l'uso offline. |

Consultare l'indice di rilascio per i prodotti disponibili sul proprio target. Verificare versioni delle dipendenze, ABI e identità di build registrate in ciascun pacchetto.

Consultare la [guida all'installazione](../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md) per il prodotto necessario. I moduli facoltativi hanno proprie voci di distribuzione e requisiti target. Gli adattatori Android e iOS sono registrati alla versione `0.2.1`.

---

[Note di rilascio](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · **Italiano** · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
