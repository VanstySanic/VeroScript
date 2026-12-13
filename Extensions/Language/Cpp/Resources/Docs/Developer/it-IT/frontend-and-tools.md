# Frontend C++, BindGen e Transpiler

## AST del frontend

`VeroScriptCppFrontend` analizza un sottoinsieme C++17 delimitato in un modello stabile di token, posizioni sorgente, attributi, tipi, parametri, template, record, enum, variabili, funzioni, alias ordinari `typedef`/`using`, namespace e corpi. Conserva nomi qualificati, linkage C, qualificatori di storage e semantici, costruttori, distruttori, `friend` e definizioni fuori classe nello stesso file quando sono rappresentabili.

`FParseOptions` controlla la gestione di include e pragma, le direttive del preprocessore sconosciute e il parsing dei corpi delle funzioni. `FTypeMapOptions` controlla i puntatori host grezzi, i riferimenti rvalue, i tipi host ed enum noti, i parametri di tipo noti e gli alias di progetto. Si tratta di opzioni esplicite, non di una politica globale nascosta.

Il collector fonde dichiarazioni e forward declaration compatibili tra più input. Abbina inoltre una definizione membro fuori classe convenzionale proveniente da un input con la dichiarazione completa del record proveniente da un altro. Rifiuta definizioni duplicate, percorsi di input ripetuti, collisioni di linkage interno, namespace anonimi, template non supportati e costrutti il cui significato di proprietà o flusso di controllo non può essere preservato.

## Generazione del Binding Catalog

BindGen emette un Binding Catalog JSON leggibile da macchina. Può inoltre emettere un riferimento API per ciascun input e un manifest di progetto. Il catalogo autorevole è quello unificato; i riferimenti API sono artefatti di revisione e non devono essere compilati. Attributi strutturati, alias, identità degli enum, informazioni sugli overload, flag dei membri e documentazione vengono conservati solo quando lo schema del catalogo è in grado di rappresentarli.

La generazione di progetto risolve prima tutte le dichiarazioni fornite, assegna nomi deterministici ai nomi base di input in collisione e sostituisce catalogo, riferimenti e manifest in un'unica transazione.

## Transpiler sorgente

Transpiler abbassa solo i costrutti con un significato diretto in VeroScript. Emette sorgente VeroScript e source map a livello di dichiarazione, e la modalità progetto emette un modulo e una mappa per ogni input più un manifest. Il sorgente generato viene compilato per default dal compilatore VeroScript reale. Proprietà non supportata, RTTI, accesso tramite puntatori, template avanzati, funzionalità `std` non supportate e attributi non rappresentabili falliscono in modo esplicito.

I membri `operator()` e `operator[]` conservano gli overload e i parametri per riferimento. La conversione sorgente utilizza `T&` / `const T&` per le firme con riferimenti, inclusi i ritorni per riferimento; gli argomenti degli operatori legano i riferimenti implicitamente secondo le regole del core. BindGen preserva i flag di operatore e parametro per riferimento, ma rifiuta i ritorni per riferimento nativi perché l'attuale Binding Catalog non può rappresentarne storage e ciclo di vita.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/frontend-and-tools.md) · [de-DE](../de-DE/frontend-and-tools.md) · [es-ES](../es-ES/frontend-and-tools.md) · [fr-FR](../fr-FR/frontend-and-tools.md) · [it-IT](frontend-and-tools.md) · [ja-JP](../ja-JP/frontend-and-tools.md) · [ko-KR](../ko-KR/frontend-and-tools.md) · [pt-BR](../pt-BR/frontend-and-tools.md) · [ru-RU](../ru-RU/frontend-and-tools.md) · [zh-CN](../zh-CN/frontend-and-tools.md) · [zh-TW](../zh-TW/frontend-and-tools.md)
