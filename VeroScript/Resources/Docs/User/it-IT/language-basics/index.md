# Fondamenti del linguaggio

Questa sezione descrive le regole fondamentali del linguaggio VeroScript suddivise per argomento. Ogni pagina tratta un tema relativamente indipendente e utilizza piccoli esempi per definire sintassi e comportamento. Le API complete e i meccanismi di runtime sono documentati separatamente.

## Sorgenti, moduli e scope

- [Sintassi di base](basic-syntax.md): file sorgente, istruzioni, blocchi, identificatori e parole chiave.
- [Commenti](comments.md): commenti su una sola riga e commenti a blocchi.
- [Scope](scope.md): scope di modulo, namespace, funzione e blocco.
- [Namespace](namespaces.md): dichiarazioni di namespace, nomi qualificati e `using namespace`.
- [Il namespace `std`](standard-namespace.md): elenco completo di tipi incorporati, funzioni di runtime e alias di compatibilità.
- [Moduli](modules.md): importazioni di moduli, esportazioni, riesportazioni e importazioni di pacchetti libreria.
- [Preprocessore](preprocessor.md): macro, compilazione condizionale, stringificazione, concatenazione di token e inclusione di moduli.
- [Annotazioni e metadati sorgente](annotations.md): annotazioni prefisse su dichiarazioni, membri di enum e parametri, più metadati di riflessione.

## Valori e tipi

- [Letterali](literals.md): interi, valori in virgola mobile, stringhe, stringhe wide, booleani e valori nulli.
- [Tipi di dato](data-types.md): tipi incorporati, interi a larghezza fissa, contenitori e inferenza di tipo.
- [Tipi di utilità per valori](value-utility-types.md): valori opzionali, riferimenti deboli, handle condivisi a struct e coppie di voci di mappa.
- [Variabili](variables.md): dichiarazioni, inizializzazione, assegnazione definita, assegnazione e variabili con tipo inferito.
- [Costanti](constants.md): variabili `const`, handle `const` a due livelli e membri costanti.
- [Dichiarazioni](declarations.md): `using`, `typedef Type Alias;`, alias di tipo generici, `= default` e `= delete`.
- [Struct](structs.md): tipi valore, campi, metodi, costruzione e semantica di copia delle struct.
- [Classi](classes.md): identità condivisa, accesso ai membri, costruzione, ereditarietà e metodi virtuali.
- [Interfacce](interfaces.md): contratti di metodo, implementazioni predefinite, ereditarietà di interfacce e conversioni.
- [Enum](enums.md): enumeratori, scoping, tipi interi sottostanti e valori enum.
- [Array](arrays.md): array dinamici, array nativi a dimensione fissa, indicizzazione e iterazione su intervalli.
- [Contenitori](containers.md): mappe, set, code, stack, deque e canali.
- [Stringhe](strings.md): `string`, `wstring`, operazioni sulle stringhe e helper della libreria standard.
- [Riferimenti](references.md): parametri per riferimento, riferimenti di sola lettura e iterazione per riferimento su intervalli.
- [Riflessione](reflection.md): `type<T>`, informazioni su campi e metodi, informazioni su enum e metadati di dichiarazione.
- [Membri statici](static-members.md): tipi di utilità statici, campi a livello di tipo, metodi statici e archiviazione indipendente nei tipi generici.

## Espressioni e operatori

- [Operatori](operators.md): aritmetici, di confronto, logici, bit a bit, di assegnazione e overloading degli operatori.

## Generics, funzioni e flusso di controllo

- [Generics](generics.md): tipi generici, funzioni generiche, argomenti di tipo predefiniti e vincoli `where`.
- [Funzioni](functions.md): dichiarazioni, parametri, valori di ritorno, valori predefiniti e overload.
- [Lambda e valori funzione](lambdas.md): tipi funzione, espressioni lambda, catture e parametri per riferimento.
- [Flusso di controllo](control-flow.md): condizioni, cicli, `switch`, salti e ritorni.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/index.md) · [de-DE](../../de-DE/language-basics/index.md) · [es-ES](../../es-ES/language-basics/index.md) · [fr-FR](../../fr-FR/language-basics/index.md) · [it-IT](index.md) · [ja-JP](../../ja-JP/language-basics/index.md) · [ko-KR](../../ko-KR/language-basics/index.md) · [pt-BR](../../pt-BR/language-basics/index.md) · [ru-RU](../../ru-RU/language-basics/index.md) · [zh-CN](../../zh-CN/language-basics/index.md) · [zh-TW](../../zh-TW/language-basics/index.md)
