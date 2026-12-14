# Preprocessore

Il preprocessore viene eseguito prima dell'analisi lessicale e semantica. Supporta la compilazione condizionale, le macro di tipo oggetto, le macro di tipo funzione, la stringificazione, la concatenazione di token e l'inclusione di moduli.

## Macro di tipo oggetto

Una macro di tipo oggetto sostituisce un nome con una sequenza di token predefinita:

```VeroScript
#define VERSION 2
#define MAX_COUNT 64

int version = VERSION;
int capacity = MAX_COUNT;
```

L'espansione delle macro avviene prima che il compilatore esegua il controllo dei tipi. Una macro non ha un proprio tipo statico VeroScript; l'espressione espansa deve comunque soddisfare le normali regole sintattiche e di tipo.

## Macro di tipo funzione

Una macro di tipo funzione accetta argomenti. Racchiudi gli argomenti tra parentesi nelle espressioni composte in modo che l'espansione non ne alteri la precedenza:

```VeroScript
#define MAX(a, b) ((a) > (b) ? (a) : (b))

int value = MAX(3, 8);
```

Usa le macro per semplici sostituzioni di token. Preferisci una funzione o una funzione generica quando sono importanti il controllo dei tipi, gli overload o il comportamento di debug.

## Stringificazione e concatenazione di token

All'interno di una macro di tipo funzione, `#` converte un argomento in testo e `##` concatena token adiacenti in un unico token:

```VeroScript
#define STR(x) #x
#define CAT(a, b) a##b

int VALUE = 9;
string name = STR(hello);
int result = CAT(VAL, UE);
```

La stringificazione e la concatenazione di token avvengono durante l'espansione della macro. Il risultato concatenato deve comunque essere un token VeroScript valido.

## Macro variadiche

Una macro di tipo funzione può usare `...` per accettare argomenti aggiuntivi ed espanderli tramite `__VA_ARGS__`:

```VeroScript
#define LOG(fmt, ...) print(fmt, ##__VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

L'implementazione corrente supporta `##__VA_ARGS__` per rimuovere la virgola in eccesso quando non vengono forniti argomenti variadici. Supporta inoltre `__VA_OPT__(tokens)`: i token all'interno delle parentesi vengono emessi quando gli argomenti variadici non sono vuoti e omessi altrimenti:

```VeroScript
#define LOG(fmt, ...) print(fmt __VA_OPT__(,) __VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

`__VA_OPT__` è valido solo nella lista di sostituzione di una macro variadica e deve essere seguito da una coppia bilanciata di parentesi.

## Macro dinamiche incorporate

Il compilatore fornisce anche due macro generate dal contesto del modulo sorgente corrente:

| Macro | Espansione |
| --- | --- |
| `__FILE__` | Il percorso logico normalizzato del modulo corrente; `<memory>` per testo sorgente privo di percorso. |
| `__LINE__` | La riga sorgente fisica contenente l'invocazione della macro, a partire da `1`. |

Vengono calcolate nel contesto di preelaborazione di ciascun modulo anziché essere normali macro globali:

```VeroScript
#define REPORT(name) print("{}:{} {}", __FILE__, __LINE__, name)

int main()
{
	REPORT("ready");
	return 0;
}
```

`__FILE__`, `__LINE__`, `__VA_ARGS__` e `__VA_OPT__` sono nomi riservati. Uno script, una definizione iniziale da riga di comando, una macro predefinita dell'host o un parametro di macro funzione non può ridefinirli.

## Compilazione condizionale

Usa `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` e `#endif` per selezionare quale sorgente partecipa alla compilazione successiva:

```VeroScript
#define VERSION 2

#if VERSION >= 2
int feature_level = 2;
#else
int feature_level = 1;
#endif
```

L'insieme completo delle direttive sorgente è `#include`, `#define`, `#export define`, `#undef`, `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else`, `#endif` e `#error`. Nelle condizioni, sia `defined(NAME)` sia `defined NAME` verificano se una macro esiste. Le macro vengono espanse per prime; qualsiasi identificatore che rimane non definito viene valutato come zero.

Le espressioni `#if` utilizzano costanti intere a 64 bit (decimali, ottali con zero iniziale in stile C o esadecimali), parentesi, operatori unari `+ - ! ~`, aritmetici `* / % + -`, shift, confronti, uguaglianza, bit a bit `& ^ |`, cortocircuito `&& ||` e `?:`. Non usano le regole dei letterali di script per i prefissi binari o i separatori di cifre. La divisione per zero e l'overflow in un ramo valutato sono errori; i rami cortocircuitati non vengono valutati.

Un `#error message` attivo interrompe la preelaborazione e conserva il messaggio ripulito dagli spazi nella diagnostica; un ramo condizionale inattivo lo ignora. Il messaggio non subisce espansione di macro. `#warning`, `#line` e `#pragma` (incluso `#pragma once`) non sono supportati e vengono segnalati per nome.

Lo strumento da riga di comando può fornire una semplice macro di tipo oggetto con `-D` o `--define`. I file sorgente possono comunque definire le macro di tipo funzione e variadiche descritte sopra:

```powershell
veroscript -D ENABLE_LOGGING=1 script.vs
```

## Includere un modulo

`#include` è un alias di `export import`: espone e riesporta le dichiarazioni pubbliche e le macro pubbliche, senza inclusione testuale.

```VeroScript
#include "math.vs"

int main()
{
	print(std::clamp_int(15, 0, 10));
}
```

Usa `import` ed `export import` per esprimere le dipendenze tra moduli e le riesportazioni. Non trattare `#include` come un meccanismo di inclusione testuale in stile C++.

## Macro pubbliche

<a id="exported-macro-contract"></a>

Usa `#export define` con la stessa sintassi di tipo oggetto, di tipo funzione e variadica di `#define`. Le definizioni ordinarie restano private. Un `import` esplicito espone le macro pubbliche finali della destinazione immediatamente dopo la sua stringa di percorso; `export import` le riesporta anche. `#include` è un alias di `export import`, includendo sia le dichiarazioni pubbliche sia le macro pubbliche. Queste regole si applicano anche alle librerie `.vslib`. Anche gli import impliciti dell'host forniscono le macro pubbliche completate fin dall'inizio del sorgente consumatore, senza riesportarle. I provider e le loro dipendenze esplicite stabiliscono prima le proprie interfacce; le dipendenze tra macro di provider diversi richiedono un normale `import`. Le macro private restano private e le definizioni in conflitto seguono le normali regole di importazione. Ad esempio, `veroscript --implicit-import settings.vs main.vs` rende disponibili le macro pubbliche in `settings.vs` senza un `import` in `main.vs`.

```VeroScript
// settings.vs
#define PRIVATE_VALUE 7
#export define VALUE 21
#export define DOUBLE(x) ((x) * 2)
```

```VeroScript
// main.vs
import "settings.vs";
int main()
{
	print(DOUBLE(VALUE));
	return 0;
}
```

Un corpo di sostituzione viene espanso nell'ambiente delle macro del chiamante; le macro helper private non vengono catturate. Esporta esplicitamente gli helper quando necessario. `__FILE__` e `__LINE__` descrivono l'invocazione. Definizioni diverse con lo stesso nome entrano in conflitto, anche se hanno corpi identici. Usa `#undef` prima di sostituire una definizione importata. Importazioni ripetute della stessa definizione originale sono idempotenti; importare nuovamente dopo `#undef` la ripristina. Ridefinire con un normale `#define` rende privata la definizione finale; `#undef` la rimuove dall'interfaccia pubblica.

I cicli privi di definizioni di macro pubbliche restano supportati. Una chiusura ciclica di sorgenti contenente qualsiasi `#export define`, inclusa una direttiva inattiva, viene rifiutata perché non è possibile determinarne l'interfaccia pubblica. Rimuovi il ciclo di importazione nei sorgenti. Le librerie congelano le esportazioni condizionali al momento della compilazione; i pacchetti applicativi non trasportano un'interfaccia di macro pubbliche.

> **Nota di migrazione (0.8.1)**: La grafia legacy `#define_export` è stata rimossa nella versione 0.8.1 e viene rifiutata in fase di compilazione (anche all'interno di rami `#if 0` inattivi). Sostituisci tutte le occorrenze con `#export define`.

<a id="preprocess-resource-limits"></a>

## Limiti di risorse della preelaborazione

Per impostazione predefinita, la preelaborazione limita l'output espanso di ciascun file, incluso il testo di sostituzione intermedio, a 32 MiB. Una compilazione condivide un budget di lavoro di 268.435.456 unità interne tra tutti i suoi file. Il superamento di uno qualsiasi dei due limiti segnala un errore di preelaborazione e rifiuta la compilazione. Le unità di lavoro non sono istruzioni VM né una garanzia temporale. Le integrazioni di embedding nativo possono fornire `FPreprocessContext::Budget` con un `FPreprocessBudget`; zero indica un limite pari a zero, non un'impostazione illimitata. Questi limiti sono separati dai budget di esecuzione delle estensioni di compilazione degli script.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/preprocessor.md) · [de-DE](../../de-DE/language-basics/preprocessor.md) · [es-ES](../../es-ES/language-basics/preprocessor.md) · [fr-FR](../../fr-FR/language-basics/preprocessor.md) · [it-IT](preprocessor.md) · [ja-JP](../../ja-JP/language-basics/preprocessor.md) · [ko-KR](../../ko-KR/language-basics/preprocessor.md) · [pt-BR](../../pt-BR/language-basics/preprocessor.md) · [ru-RU](../../ru-RU/language-basics/preprocessor.md) · [zh-CN](../../zh-CN/language-basics/preprocessor.md) · [zh-TW](../../zh-TW/language-basics/preprocessor.md)
