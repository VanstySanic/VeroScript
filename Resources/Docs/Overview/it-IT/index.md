# Panoramica integrata di VeroScript

[Codice sorgente su GitHub](https://github.com/VanstySanic/VeroScript)

Questa panoramica collega linguaggio, strumenti, SDK host e guide di manutenzione per attività. Seguire i riferimenti dei moduli per semantica dettagliata, API e limiti; qui vengono mantenuti i percorsi di lettura e le relazioni tra moduli.

## Distribuzione multipiattaforma

| Distribuzione | Configurazioni di destinazione | Guida |
| --- | --- | --- |
| Runtime desktop e SDK | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) | [Installazione e distribuzione](../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md) |
| Incorporamento mobile | Adattatori nativi Android e iOS, oltre a incorporamento mobile per C#, Visual Basic, Python, JavaScript/TypeScript, Lua e Rust (sperimentale) | [SDK Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md) |
| Browser / WebAssembly | WebAssembly | [SDK WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md) |

Scegliere un pacchetto di rilascio per il proprio sistema operativo e la propria architettura CPU. La disponibilità dei pacchetti e lo stato di validazione variano per prodotto e versione; consultare le note di piattaforma per dipendenze, backend disponibili e requisiti di distribuzione.

## Scegliere un percorso di lettura

| Obiettivo | Iniziare qui | Proseguire con |
| --- | --- | --- |
| Scrivere ed eseguire script | [Introduzione](../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md) → [Basi del linguaggio](../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/index.md) | [CLI](../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md), [Libreria standard](../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/index.md), [Indice degli esempi](../../../../VeroScript/Resources/Docs/User/it-IT/examples.md) |
| Installare, aggiornare o distribuire | [Installazione e distribuzione](../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md) | [Pacchetti](../../../../VeroScriptCli/Resources/Docs/User/it-IT/packages.md), [Riferimento CLI](../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) |
| Incorporare script in un host | Selezionare un SDK di seguito | [Confini Interop](../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md), [Toolchain e integrazione](../../User/it-IT/toolchain/index.md) |
| Modificare, diagnosticare ed eseguire il debug | [Riferimento CLI](../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) | [LSP](../../../../VeroScriptTooling/Resources/Docs/User/it-IT/lsp.md), [Debug](../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md), [Localizzazione diagnostica](../../../../VeroScript/Resources/Docs/User/it-IT/localization.md) |
| Sviluppare o mantenere l'implementazione | [Percorso di lettura per sviluppatori](#percorso-di-lettura-per-sviluppatori) | [Tutte le guide per sviluppatori](../../Developer/it-IT/index.md) |

Verificare componenti e versioni installate prima di scegliere un backend di esecuzione, binding host o configurazione dei pacchetti. I comandi e gli esempi SDK richiedono i componenti corrispondenti; la documentazione di riferimento non sostituisce i controlli di build e di accettazione runtime.

## Selezionare un SDK host

| Host | Riferimento utente | Voce di manutenzione |
| --- | --- | --- |
| C++ nativo | [SDK C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/index.md) | [Moduli C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/it-IT/index.md) |
| ABI C o host personalizzato | [SDK Interop](../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md) | [ABI e ciclo di vita](../../../../VeroScriptInterop/Resources/Docs/Developer/it-IT/abi-and-lifetime.md) |
| CPython | [SDK Python](../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/index.md) | [Moduli Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/it-IT/index.md) |
| .NET / C# | [SDK C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/index.md) | [Moduli C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/it-IT/index.md) |
| JVM desktop / Java | [SDK Java](../../../../Extensions/Language/Java/Resources/Docs/User/it-IT/index.md) | [Modulo Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/it-IT/index.md) |
| JavaScript / TypeScript (Node.js e React Native) | [Adattatori di linguaggio — JavaScript / TypeScript](../../User/it-IT/toolchain/source-adapters.md#javascript) | [Manutenzione adattatori](../../Developer/it-IT/source-adapters.md#javascript) |
| Lua 5.4 (Desktop e Mobile) | [Adattatori di linguaggio — Lua](../../User/it-IT/toolchain/source-adapters.md#lua) | [Manutenzione adattatori](../../Developer/it-IT/source-adapters.md#lua) |
| Rust (Desktop e Mobile) | [Adattatori di linguaggio — Rust](../../User/it-IT/toolchain/source-adapters.md#rust) | [Manutenzione adattatori](../../Developer/it-IT/source-adapters.md#rust) |
| Visual Basic (.NET Desktop e Mobile) | [Adattatori di linguaggio — Visual Basic](../../User/it-IT/toolchain/source-adapters.md#visual-basic) | [Manutenzione adattatori](../../Developer/it-IT/source-adapters.md#visual-basic) |
| Android e iOS (Mobile nativo) | [SDK Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md) | [Modulo Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/it-IT/index.md) |
| Browser / WebAssembly | [SDK WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md) | [Modulo WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/it-IT/index.md) |

Consultare il contratto dell'SDK scelto per valori, handle, callback, threading e rilascio delle risorse. Sottoinsiemi sorgente supportati, restrizioni AOT e ambienti target sono definiti dalla documentazione di ciascun modulo; il solo nome di un linguaggio non stabilisce la compatibilità.

## Percorso di lettura per sviluppatori

1. Leggere [Architettura e pipeline del core](../../../../VeroScript/Resources/Docs/Developer/it-IT/architecture-and-pipeline.md) ed [Esecuzione e stato](../../../../VeroScript/Resources/Docs/Developer/it-IT/execution-and-state.md) per i confini di compilazione, esecuzione e stato; proseguire con [JIT e concorrenza](../../../../VeroScript/Resources/Docs/Developer/it-IT/jit-and-concurrency.md) quando si lavora su backend o concorrenza.
2. Seguire i confini host tramite [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/it-IT/index.md), [Sessioni C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/it-IT/session.md) e le relative guide degli adattatori di linguaggio.
3. Seguire i confini degli strumenti tramite [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/it-IT/index.md) e [Protocolli Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/it-IT/architecture-and-protocols.md).
4. Prima di un rilascio, riesaminare [Build e risorse](../../../../VeroScript/Resources/Docs/Developer/it-IT/build-and-assets.md), [Build e packaging dell'installer](../../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/build-and-bundle.md) e la [Procedura di validazione del rilascio](../../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/release-validation.md).

I risultati di validazione precedenti si applicano solo ai sorgenti, artefatti e ambienti registrati. Seguire la [Procedura di validazione del rilascio](../../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/release-validation.md) per build di prodotto, controlli di integrità e registrazioni di accettazione runtime; conservare le evidenze nelle directory di output ignorate.

## Documentazione e pubblicazione

Usare la [voce Utente](../../User/it-IT/index.md) per la mappa completa dei moduli. Proprietà della documentazione, manutenzione localizzata, comandi di validazione e packaging All/User sono mantenuti nella [guida alla manutenzione della documentazione](../../Developer/it-IT/index.md).

I collegamenti e le ancore nei documenti pubblicati funzionano offline; i riferimenti al codice sorgente e i siti esterni richiedono una connessione di rete. Usare la raccolta User per utilizzo e tutorial, e All per guide di manutenzione e standard. Nessuna delle due raccolte include History.

[Guida utente](../../User/it-IT/index.md) · [Guida per gli sviluppatori](../../Developer/it-IT/index.md)

<!-- locale-navigation -->

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
