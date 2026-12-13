# Tutorial di VeroScript

Queste pagine sono organizzate per completare attività concrete. Ogni tutorial parte da un piccolo obiettivo, fa crescere il programma passo dopo passo e termina con esercizi. Usare la [documentazione](../../User/it-IT/index.md) per le regole del linguaggio e i dettagli completi delle API.

## Prima di iniziare

Occorrono:

1. Lo strumento a riga di comando VeroScript disponibile tramite `veroscript --version`.
2. Una directory di lavoro per i file script.
3. Un editor in grado di salvare file di testo semplice.

Le etichette dei blocchi di codice identificano il linguaggio o la shell. Eseguire i comandi `powershell` in PowerShell e i comandi `sh`/`bash` nella shell corrispondente; adattare i percorsi al proprio sistema operativo. I blocchi `text` mostrano l'output atteso. I programmi completi usano generalmente `int main` e uno stato di uscita esplicito; `void main` resta valido per brevi esempi che non hanno bisogno di restituirne uno.

`--check` valida il programma senza invocare `main` dell'applicazione. Le [estensioni di compilazione script](../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/compiler.md) attivate possono comunque essere eseguite nel rispetto dei limiti e dei criteri di capacità del compilatore.

## Percorso consigliato

### Fase 1: eseguire il primo script

- [01: Il tuo primo script](getting-started/01-first-script.md)
- [02: Verifica, esecuzione e lettura degli argomenti](getting-started/02-cli-and-arguments.md)

### Fase 2: apprendere la struttura del linguaggio

- [03: Valori, condizioni e cicli](language/03-values-and-control-flow.md)
- [04: Funzioni e raccolte](language/04-functions-and-collections.md)
- [05: Struct, classi e interfacce](language/05-structs-classes-and-interfaces.md)
- [06: Riferimenti, ritorni per riferimento e catture lambda](language/06-references-and-captures.md)
- [07: Moduli, importazioni e preprocessore](language/07-modules-and-preprocessor.md)

### Fase 3: scrivere programmi utili

- [08: Stringhe, file e percorsi](standard-library/08-strings-files-and-paths.md)
- [09: Concorrenza ed eventi](standard-library/09-concurrency-and-events.md)
- [20: Leggere e copiare un pacchetto binario](standard-library/20-managed-memory.md)
- [22: Formattare il testo dell'applicazione e conservare uno snapshot](standard-library/22-application-i18n.md)

### Fase 4: distribuire e integrare

- [10: Compilare pacchetti e distribuire un'applicazione](toolchain/10-packages-and-distribution.md)
- [11: Debug e generazione AOT](toolchain/11-debugging-and-aot.md)
- [12: Binding host e integrazione di script](advanced/12-host-bindings.md)
- [13: Riflessione a runtime](advanced/13-reflection.md)
- [16: Input interattivo nell'SDK WebAssembly](toolchain/16-web-interactive-input.md)
- [17: Valori opzionali, riferimenti deboli e handle struct condivisi](advanced/17-value-utility-types.md)
- [18: Scegliere e usare i moduli della toolchain C++](cpp/index.md)
- [Strumenti sorgente Python](python/index.md)
- [Strumenti sorgente C#](csharp/index.md)
- [Flusso di lavoro Tooling: collegare un editor e un debugger](toolchain/17-tooling-workflow.md)
- [19: Eseguire uno script in un'applicazione mobile](toolchain/19-mobile-embedding.md)
- [21: Installare un pacchetto di estensione locale](toolchain/21-package-manager.md)
- [23: Compilare una libreria e un'applicazione](toolchain/23-application-build.md)
- [24: Raccolte, navigazione e finestre di dialogo](toolchain/24-gui-collections.md)

### Fase 5: standardizzare un progetto

- [14: Usare il namespace standard `std`](advanced/14-standard-namespace.md)
- [15: Configurare un workspace e la localizzazione diagnostica](toolchain/15-workspace-and-localization.md)

## Come usare questi tutorial

Completare le prime due fasi in ordine. I tutorial della Fase 3 sono orientati alle attività e possono essere scelti secondo necessità; la Fase 4 è pensata per script pronti per essere distribuiti o incorporati.

Ogni tutorial può essere letto indipendentemente, ma non saltare `--check`: rileva problemi di sintassi, tipo e importazione prima dell'esecuzione. Svolgere gli esercizi, anche se la modifica è piccola: cambiare un input o aggiungere un ramo è sufficiente per verificare di aver compreso l'esempio.

## Riferimenti

- [Basi del linguaggio](../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/index.md): sintassi e semantica.
- [Riferimento libreria standard](../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/index.md): firme delle funzioni e limiti.
- [Toolchain](../../User/it-IT/toolchain/index.md): CLI, pacchetti, debug e integrazione host.
- [Indice degli esempi eseguibili](../../../../VeroScript/Resources/Docs/User/it-IT/examples.md): gli esempi distribuiti raggruppati per argomento.

<!-- docs-navigation -->

---

[Tutorial](index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
