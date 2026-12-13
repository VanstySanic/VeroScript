# Toolchain e contratto dei pacchetti C#

## Confini rigorosi degli strumenti

Quando è presente un punto di ingresso, il transpiler C# esegue il lowering di quello selezionato dal compilatore C#, non tramite un'euristica basata sul nome della classe. Accetta solo `static void Main()` o `static int Main()` senza parametri dichiarati in un tipo statico; punti di ingresso ambigui, con argomenti o in contenitori di istanza falliscono con `VSCT2001`. BindGen rifiuta gli indexer C# perché il Binding Catalog v1 non dispone di lowering per indicizzazione host. Nessuno dei due strumenti omette silenziosamente un punto di ingresso o un membro non supportato, e la generazione conferma l'output solo dopo che la validazione ha avuto successo.

## Framework e SDK

`VeroScriptCSharp` ha come target `net8.0` e `net9.0`, utilizza la versione 12.0
del linguaggio C#, genera documentazione XML e abilita la validazione dell'API
del pacchetto. Il pacchetto runtime è `VeroScript.CSharp`. CMake verifica l'SDK
.NET installato prima della compilazione ed esegue i test gestiti per entrambi i
framework di destinazione.

Anche i progetti C# frontend, Transpiler e BindGen hanno come target `net8.0` e
`net9.0`. I relativi strumenti di build richiedono un SDK .NET 9.0 o successivo
nella toolchain CMake corrente. Si tratta di un prerequisito per la compilazione
degli strumenti e non va confuso con i framework di destinazione supportati dal
pacchetto runtime. Gli strumenti a riga di comando impacchettati utilizzano il
roll-forward runtime `Major` quando il runtime .NET 8 o 9 richiesto non è
installato, consentendo loro di girare su un runtime principale supportato più
recente.

## Contenuto dei pacchetti

Il `.nupkg` runtime contiene gli assembly gestiti net8.0/net9.0, la documentazione XML dell'API, i target di integrazione buildTransitive e la licenza. I simboli di debug sono distribuiti separatamente in `.snupkg`. I file sorgente README.md, API.md e MOBILE.md non sono inclusi nel pacchetto; ottieni le guide d'uso dalla documentazione separata di Resources. Il runtime nativo Interop rimane un input di distribuzione dell'host. CMake installa gli output gestiti specifici per framework e i pacchetti NuGet generati nell'area dei pacchetti dell'SDK.

## Bundle sorgente C# AOT

`VeroScriptCSharpAot` espone sia una singola unità di compilazione C# generata
sia un `FCSharpAotSourceBundle` deterministico. Un bundle contiene file sorgente
relativi per il supporto runtime, il programma sottoposto a lowering e il punto
di ingresso, insieme a un progetto SDK e a un `ManifestJson` leggibile dalle
macchine. `BuildCSharpSourceBundle` impacchetta il codice C# già emesso senza
riscrivere il sorgente generato.

I punti di ingresso per sorgente, file e programma verificato accettano gli
stessi controlli del loader: percorsi di importazione, percorsi di importazione
implicita, `Defines`, policy per importazioni circolari e policy di accesso a
livello di progetto. Gli overload con opzioni trasportano inoltre il catalogo
host e le impostazioni di generazione del codice. Un errore nel caricamento, nel
controllo semantico, nel passaggio di lowering o nella costruzione del bundle
deve restituire fallimento senza produrre un bundle parziale pronto per la
compilazione. I percorsi relativi e i campi del manifest fanno parte del
contratto di output, non sono testo di presentazione e non devono mai essere
localizzati.

## Controlli della registrazione generata

Il packaging di BindGen include generazione del catalogo, compilazione della
registrazione generata e test runtime, test di importazione del catalogo C++ e
verifica dei pacchetti. Una modifica al codice C# generato o alla forma del
catalogo è incompleta finché tutti i consumer della registrazione generata non
compilano ed eseguono correttamente.

## Transpilazione dei sorgenti

`VeroScript.CSharpTranspiler` e `VeroScript.CSharpTranspiler.Tool` forniscono
una conversione rigorosa da C# a VeroScript. La modalità progetto risolve tutti i
file sorgente come un'unica compilazione Roslyn, emette importazioni semantiche
tra file, source map e un manifest deterministico, e conferma il set di output
atomicamente. I sorgenti generati vengono compilati per impostazione predefinita
dal vero validatore VeroScript.

## Avvisi sulle dipendenze degli strumenti

Gli output di C# frontend, BindGen CLI e Transpiler CLI conservano gli avvisi originali di Roslyn in `licenses/`; anche il pacchetto NuGet del frontend ed entrambi i pacchetti .NET tool li includono. Questi integrano l'avviso MIT del progetto. Quando cambi la versione di Roslyn, aggiorna le [sorgenti degli avvisi](../../../Licenses/README.md) e preserva i file completi `Roslyn-LICENSE.txt` e `Roslyn-ThirdPartyNotices.rtf`, inclusa la codifica RTF. La verifica dei pacchetti li confronta con gli avvisi sorgente. Non localizzare il testo delle licenze upstream.

## Arità generica dei contenitori standard

Consulta [Frontend C# — Arità generica dei contenitori standard](../../User/it-IT/frontend.md#container-mapping-arity).

## Lowering degli interi e confini numerici

Il transpiler preserva addizione, sottrazione, moltiplicazione, negazione, incrementi, assegnazioni composte e cast integrali senza controllo (unchecked) predefiniti eseguendo il wrap alla larghezza risolta. I conteggi di shift vengono mascherati a 31 o 63. Le assegnazioni composte valutano una sola volta il target e il suo vecchio valore prima dell'operando destro; le proprietà automatiche vengono emesse come campi. Divisione e resto tra interi generano eccezioni script catturabili per divisori zero e overflow minimo-con-segno/-1. Le costanti `double` con valore intero mantengono il tipo in virgola mobile. I test di parità di esecuzione CLR/VeroScript coprono questi confini.

Consulta [Transpiler C# — Lowering degli interi e confini numerici](../../User/it-IT/transpiler.md#numeric-and-console-boundaries).

Il gate del pacchetto tool installa il transpiler e lo usa per generare sorgenti, validarli con il compilatore reale ed eseguirli. Verifica divisione e resto senza segno, wraparound con segno, comportamento del testo booleano e dei ritorni a capo, divisione per zero catturabile e rifiuto di costanti stringa checked non supportate anche quando la validazione è disabilitata.

Le conversioni da virgola mobile a intero di C# AOT troncano verso zero e verificano il valore binario rispetto all'intervallo di destinazione prima del cast. Preservano i valori interi a 64 bit rappresentabili senza arrotondamento decimale. I target senza segno rifiutano gli input negativi, incluse le frazioni negative; NaN, infinito e valori fuori intervallo falliscono. I controlli di regressione coprono i confini degli interi nell'esecuzione gestita e NativeAOT.

Consulta [C# AOT — Scelta tra C# AOT e C# SDK](../../User/it-IT/aot.md#aot-floating-conversions).

Il transpiler C# applica le promozioni degli operandi di Roslyn prima dei confronti misti tra interi e virgola mobile, preservando l'arrotondamento float di C# prima del confronto nel core.

I rami condizionali numerici applicano le conversioni implicite selezionate da Roslyn, preservando le larghezze intere e l'arrotondamento float; viene valutato solo il ramo selezionato. Anche le conversioni non costanti da intero a 64 bit a float vengono rifiutate all'interno dei rami condizionali.

Consulta [Runtime C# e adattatore Interop — Eliminazione dei callable trattenuti](runtime-and-interop.md#managed-marshalling-maintenance).

[Android e iOS / MAUI](../../User/it-IT/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

Il packaging abilitato per mobile usa la stessa identità di progetto e pacchetto: `VeroScriptIncludeMobile=true` include i target desktop .NET 8/9 ed entrambi i target .NET 10 Android/iOS con l'SDK nativo verificato.

Quando vengono rimosse le implementazioni inutilizzate importate tramite `core.vs`, le chiamate bytecode risolte mantengono le dipendenze eseguibili, i corpi generici mantengono le proprie dipendenze di simboli liberi e le dipendenze di tipo vengono raccolte dalle dichiarazioni ed espressioni AST con ambito, con i nomi di tipo pubblici risolti tramite la tabella degli alias del Core. Chiamate come `std::sqrt`, `std::algorithm::sort` e tipi come `std::delegate` mantengono le implementazioni richieste. I nomi locali, i nomi di membri di istanza e il contenuto di stringhe ordinarie non vengono trattati come riferimenti a funzioni globali.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](../de-DE/toolchain-and-packaging.md) · [es-ES](../es-ES/toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](../pt-BR/toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
