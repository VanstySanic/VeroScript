# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · [Español](README.es-ES.md) · [Français](README.fr-FR.md) · **Italiano** · [日本語](README.ja-JP.md) · [한국어](README.ko-KR.md) · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-TW.md)

VeroScript è un linguaggio di scripting multipiattaforma e incorporabile dotato di compilatore, libreria standard, VM bytecode indipendente, JIT nativo facoltativo e strumenti a riga di comando. Offre incorporamento C++, un'ABI di processo C11, SDK per Python, C# e Java desktop, integrazioni desktop e mobile multilinguaggio e un SDK WebAssembly.

[Sito web](https://veroscript.org/) · [Codice sorgente](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## Avvio rapido

VeroScript è nelle prime fasi di sviluppo. Le nuove versioni possono introdurre modifiche non retrocompatibili. Prima di aggiornare, consultare le [note di rilascio](../Releases/it-IT/index.md) per le modifiche di compatibilità e gli eventuali passaggi di migrazione richiesti.

1. Verificare i [download del Runtime](https://github.com/VanstySanic/VeroScript/releases) per il proprio sistema operativo e la propria architettura CPU. Se non è presente un pacchetto corrispondente, consultare la [guida alla compilazione dai sorgenti](../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/build-and-bundle.md).
2. [Installare o estrarre il Runtime](../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md), quindi rendere `veroscript` disponibile su `PATH`.
3. [Eseguire il primo script](../Tutorials/it-IT/getting-started/01-first-script.md) e verificare che nel terminale compaia `Hello, World!`.

## Piattaforme

| Distribuzione | Configurazioni di destinazione |
| --- | --- |
| Runtime desktop e SDK principali | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) |
| SDK e adattatori per linguaggi host | C++, C (Interop), Python, C#, Java (JVM desktop), oltre a [JavaScript, TypeScript, Lua, Rust e Visual Basic](../User/it-IT/toolchain/source-adapters.md) |
| Incorporamento mobile | Adattatori nativi Android e iOS, oltre all'incorporamento mobile per C#, Visual Basic, Python, JavaScript/TypeScript (React Native), Lua e Rust (sperimentale) |
| Browser e host WebAssembly | SDK WebAssembly |

La disponibilità dei pacchetti e lo stato di validazione variano in base al prodotto e alla versione. Consultare la [panoramica delle piattaforme](../Overview/it-IT/index.md#distribuzione-multipiattaforma) per le guide corrispondenti, le dipendenze e le capacità dei backend.

## Documentazione

[Panoramica](../Overview/it-IT/index.md) · [Guida utente](../User/it-IT/index.md) · [Tutorial](../Tutorials/it-IT/index.md) · [Esempi](../../../VeroScript/Resources/Scripts/examples/README.md) · [Guida per gli sviluppatori](../Developer/it-IT/index.md) · [Indice della documentazione](../README.md) · [Note di rilascio](../Releases/it-IT/index.md) · [VeroScript 0.8.1](../Releases/it-IT/0.8.1.md)

## Repository

Il runtime, gli strumenti, i servizi facoltativi e le integrazioni per linguaggi, piattaforme ed editor sono mantenuti insieme. Ogni modulo utilizzabile indipendentemente dispone di un README nei sorgenti; le guide dettagliate sono mantenute dal modulo proprietario in `Resources/Docs`.

[Struttura dei sorgenti](../source-layout.md) · [Standard di contribuzione](../Standards/it-IT/README.md) · [Manutenzione delle versioni](../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/release-validation.md#release-source-preparation)

## Approccio di sviluppo

La stragrande maggioranza del codice di questo progetto è stata sviluppata con l'assistenza dell'IA. Il manutentore è responsabile della manutenzione del progetto, della gestione delle segnalazioni e delle decisioni di rilascio.

VeroScript mira inoltre a essere un linguaggio di scripting adatto alla scrittura assistita dall'IA e all'iterazione rapida, e accoglie con favore la sperimentazione con il vibe coding.

## Licenza

Il codice proprio di VeroScript è rilasciato sotto [licenza MIT](../../../LICENSE). Sono consentiti uso commerciale, modifica e ridistribuzione. Le copie o parti sostanziali del software, incluse le distribuzioni binarie, devono conservare l'avviso di copyright e di licenza. Il codice sorgente modificato non richiede un'etichetta di modifica separata.

I pacchetti di rilascio includono l'avviso completo in `LICENSE`. Un'applicazione a file singolo può incorporare l'avviso ed esporlo tramite una vista o un comando dedicato; un identificatore SPDX o un collegamento web da soli non sostituiscono l'avviso.

I componenti di terze parti mantengono le proprie licenze. Vedere gli [avvisi di terze parti](../../Licenses/README.md).
