# Frontend C++

`VeroScriptCppFrontend` analizza un sottoinsieme C++17 intenzionalmente delimitato in un AST pubblico stabile. È il livello di dichiarazione condiviso per [BindGen](bindgen.md) e [Transpiler](transpiler.md). I costrutti non supportati producono diagnostiche; il frontend non li approssima mai silenziosamente.

## Operazioni pubbliche

L'header pubblico espone:

- `ParseSource` e `ParseFile` per una singola unità di traduzione;
- `ParseFiles` e `MergeTranslationUnits` per un insieme di dichiarazioni a livello di progetto;
- `MapTypeToVeroScript` e `ResolveTypeAliases` per la mappatura esplicita dei tipi e la risoluzione degli alias;
- `EvaluateEnumValues` per la valutazione controllata e portabile delle costanti enum, e `TryGetEnumValueRange` per l'intervallo rappresentabile del tipo sottostante;
- `GetFunctionIdentity`, `FormatDiagnostic` e `JoinTokens` per i consumer che necessitano di helper stabili di identità e presentazione.

`FParseOptions` controlla se include e `#pragma` vengono accettati, se le direttive del preprocessore sconosciute vengono rifiutate e se i corpi delle funzioni possono essere analizzati. `FTypeMapOptions` controlla le politiche esplicite per i puntatori grezzi verso tipi host noti, i riferimenti rvalue, i tipi host o enum noti, i parametri di tipo noti e gli alias utilizzati quando le dichiarazioni dipendono da include ignorati. I consumer dovrebbero impostare queste politiche intenzionalmente anziché considerare un parsing permissivo come prova che la dichiarazione sia automaticamente utilizzabile per il binding o la transpilazione.

L'AST preserva posizioni sorgente, diagnostiche, namespace, visibilità di accesso, nomi qualificati, costruttori, campi, funzioni, enum, tipi base, tipi di riferimento, qualificazione cv di puntatore e oggetto puntato, nonché modificatori semantici come `constexpr`, `consteval`, `constinit` e `noexcept`. I consumer possono quindi rifiutare o preservare un modificatore anziché perderlo durante il parsing.

## Superficie C++ accettata

Il provider corrente accetta namespace, alias `using Name = Type` e ordinari `typedef Type Name`, template di classe/funzione/alias con parametri di tipo e argomenti di tipo predefiniti finali, enum con ambito (scoped) e senza ambito (unscoped), classi e struct, specificatori di accesso, campi, costruttori, metodi, funzioni libere, globali, interi a larghezza fissa, stringhe standard e contenitori standard dotati di equivalente VeroScript. I letterali stringa raw ordinari e `u8` vengono scansionati con i rispettivi delimitatori completi e normalizzati in letterali UTF-8 con escape; le stringhe raw wide vengono rifiutate. Le liste semplici di dichiaratori dello stesso tipo come `int A = 1, B = 2` vengono espanse, mentre le liste miste di puntatori/riferimenti rimangono non supportate. Le forward declaration con nome vengono fuse con le rispettive definizioni.

Costruttori, distruttori, metodi, operatori e definizioni tradizionali di membri dati statici fuori classe possono essere abbinati alle dichiarazioni in modalità progetto e possono trovarsi in un file di input diverso. Le definizioni qualificate di funzioni e variabili di namespace rimangono dichiarazioni di namespace. Gli attributi C++17 su record, enum, enumeratori, campi, funzioni e parametri sono conservati strutturalmente per gli strumenti a valle; non acquisiscono automaticamente semantica VeroScript.

Gli inizializzatori degli enum supportano letterali interi e a singolo carattere portabile, enumeratori precedenti, parentesi, operatori unari, aritmetici, di shift, bit a bit, letterali booleani, negazione logica, operatori relazionali e di uguaglianza. La valutazione preserva le larghezze e la presenza del segno dei letterali interi dell'ABI target, applica le promozioni intere del C++, esegue il wrap sull'aritmetica senza segno e rifiuta l'overflow con segno e i conteggi di shift non validi. I risultati devono rientrare nella rappresentazione pubblica `int64` e nel tipo sottostante mappato dell'enum. Gli shift di valori negativi con segno e le espressioni a corto circuito `&&`/`||` rimangono non supportati.

Gli enum senza ambito privi di tipo sottostante esplicito mantengono i tipi degli inizializzatori per i riferimenti agli enumeratori precedenti; gli enum a tipo fisso usano il proprio tipo sottostante con promozione intera. Gli host MSVC devono usare `/Zc:enumTypes` (VS 2022 17.4 o successivo) per gli enum non fissi che dipendono da questa distinzione, oppure assegnare a tali enum un tipo sottostante esplicito. L'opzione è disabilitata per default, anche con `/permissive-`; l'SDK non modifica i flag del compilatore dell'host.

Il confine del preprocessore è intenzionalmente ridotto: sono accettati `#pragma once`, include, guardie di header convenzionali sull'intero file e blocchi o dichiarazioni `extern "C"`. La preprocessazione condizionale generica e le direttive sconosciute vengono rifiutate anziché analizzate come se tutti i rami fossero attivi.

## Fusione di progetto

La raccolta multi-file fonde dichiarazioni esterne compatibili e forward declaration con nome. Rifiuta definizioni duplicate, percorsi di input ripetuti e collisioni di linkage interno. I namespace anonimi vengono rifiutati perché appiattire entità private al file ne altererebbe la visibilità.

La fusione non è un linker. Non sceglie una definizione in base all'ordine degli input, non rinomina entità interne e non risolve semantiche arbitrarie di proprietà e storage del C++.

## Esclusioni deliberate

Parametri template non di tipo, parameter pack, specializzazioni, SFINAE, concept, espressioni dipendenti a tempo di compilazione, union, array C, namespace anonimi e direttive del preprocessore sconosciute vengono rifiutati. I template di classe/funzione/alias con parametri di tipo sono conservati, inclusi gli argomenti di tipo predefiniti finali; un parametro senza valore predefinito dopo uno con valore predefinito viene rifiutato. Le dichiarazioni `friend` di tipo/funzione/membro sono conservate come dichiarazioni a livello di record, ma le definizioni `friend` inline vengono rifiutate. Una politica per i puntatori grezzi può ammettere un singolo puntatore mutabile a un tipo host noto; puntatori scalari, puntatori qualificati cv, puntatori a `const` e puntatori multilivello rimangono non supportati. I riferimenti rvalue non sono adatti alla traduzione sorgente automatica.

`std::shared_ptr<T>` non viene cancellato in `T`; la proprietà condivisa richiede un adattatore esplicito. `std::size_t` e `std::ptrdiff_t` vengono mappati secondo l'ABI target attiva. Le funzioni `= default` sono limitate alle firme dei membri speciali C++17 supportate e la qualificazione cv di puntatore e oggetto puntato rimane parte dell'identità di overload.

La ricerca dei tipi esamina prima l'ambito di dichiarazione e supporta nomi qualificati relativi e nomi assoluti `::`. I tipi utente dichiarati hanno precedenza sulle mappature di convenienza come `string` e `vector`; i tipi qualificati non risolti producono errori.

Record, enum e parametri template associati hanno precedenza sugli alias esterni. Per la risoluzione manuale degli alias, usare l'overload a tre argomenti di `ResolveTypeAliases` con `KnownHostTypes`, `KnownEnumTypes` e `KnownTypeParameters` nelle sue opzioni di ricerca.

Un `FType::DeclarationScope` vuoto indica l'ambito globale e rimane invariato durante la sostituzione degli alias. `FBaseType::Type` conserva i tipi base strutturati, inclusi i rispettivi ambiti di ricerca e argomenti template. `bQualifyNamedTypes` richiede nomi di tipo utente assoluti per l'emissione sorgente; il valore predefinito mantiene i nomi canonici del catalogo.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
