# constexpr

`constexpr` richiede un valore scalare a tempo di compilazione. Implica `const` e supporta variabili locali, di modulo e di namespace, oltre a campi esplicitamente `static constexpr`.

Funzioni libere, funzioni di namespace e metodi statici possono essere `constexpr`, inclusi i template supportati. I parametri e il valore di ritorno non-`void` devono essere `bool`, interi a larghezza fissa, `char` o enumerazioni. Le funzioni supportano variabili locali scalari inizializzate, assegnazioni, rami, cicli, `switch` e ricorsione limitata. Una chiamata ordinaria con argomenti a runtime rimane una chiamata ordinaria.

Tutti i rami delle istruzioni `if` ordinarie vengono verificati; `if constexpr` verifica solo il ramo selezionato. L'esecuzione a tempo di compilazione non può chiamare callback nativi, accedere a stato globale mutabile, costruire oggetti o usare riferimenti, valori in virgola mobile, stringhe, contenitori, eccezioni o task asincroni. I parametri ordinari di funzione non possono inizializzare una variabile locale esplicitamente `constexpr`.

Inizializzatori costanti, argomenti/valori predefiniti di parametri template di valore, lunghezze di array fissi, etichette `case` intere/enum e valori enum utilizzano lo stesso valutatore esatto. Overflow, conversioni non valide, divisione per zero e budget esauriti sono errori; non eseguono fallback sull'inizializzazione a runtime. La valutazione a corto circuito salta l'aritmetica nei rami non selezionati.

Le dichiarazioni `constexpr` esportate utilizzano le normali importazioni. Compila i file `.vslib` privi di sorgente tramite i servizi core di compilazione/pacchettizzazione in modo da conservare il contesto di definizione originale e le dipendenze helper private. Il caricamento di tale libreria non riesegue i processori di compilazione.

Gli host configurano `FCompileOptions::ConstantEvaluationLimits`; gli utenti diretti del compilatore possono usare `SetConstantEvaluationLimits`. I valori predefiniti sono 1.000.000 unità di lavoro, 64 chiamate, profondità di espressione/nativa 256, 16 MiB di memoria temporanea e 8 MiB di cache. Sono richiesti limiti positivi; una dimensione di cache pari a zero disabilita la cache. La cancellazione dell'analisi e le scadenze rimangono attive. I limiti della VM a runtime sono separati.

`is_constexpr()` sui descrittori di reflection per campi, metodi, funzioni e variabili globali interroga il qualificatore compilato. Le viste di dichiarazione `std::compiler` espongono `is_constexpr`. Le interrogazioni non eseguono funzioni costanti. Core AOT usa lo stesso bytecode; gli esportatori standalone abbassano le costanti accettate a letterali tipizzati e mantengono le restrizioni esistenti sui template.

```VeroScript
constexpr int square(int value)
{
	return value * value;
}
constexpr int capacity = square(8);

int main()
{
	constexpr int count = capacity + 1;
	int input = 3;
	print(count);         // 65
	print(square(input)); // 9
	return 0;
}
```

[constexpr.vs](../../../../Scripts/examples/constexpr.vs)

Gli esportatori standalone mantengono i propri confini di funzionalità esistenti. C++ riceve le dimensioni risolte degli array chiusi; gli array fissi rifiutati da C# o Python e le costanti generiche dipendenti dall'istanza utilizzano Core AOT. I valori predefiniti delle funzioni mantengono le restrizioni esistenti su letterali/valori template.

## Rami if constexpr

La condizione deve essere una costante `bool`, integrale, `char` o enum senza scope; le enum con scope richiedono una conversione esplicita. Le chiamate `constexpr` e i valori template sono supportati; i parametri ordinari a runtime non sono condizioni costanti. Ogni istanza di template seleziona il ramo in modo indipendente. Entrambi i rami devono essere sintatticamente validi, ma solo il ramo selezionato viene sottoposto a controllo dei tipi, ulteriore istanziazione, analisi dei percorsi di ritorno e analisi delle catture lambda. Mantiene il proprio scope di blocco. Le funzioni ordinarie seguono la stessa regola; `if` ordinario continua a verificare entrambi i rami.

```VeroScript
template<int N>
int sum()
{
	if constexpr (N == 0)
		return 0;
	else
		return N + sum<N - 1>();
}
```

Anche le funzioni `constexpr` supportano questa istruzione, ma i parametri ordinari non possono diventarne la condizione nemmeno durante una chiamata costante. VM, JIT e Core AOT consumano lo stesso risultato selezionato. Le esportazioni di sorgenti generici dipendenti dall'istanza mantengono il requisito Core AOT esistente.

Anche i membri semplici delle enum locali senza scope sono condizioni costanti e seguono lo shadowing lessicale ordinario. Un inizializzatore `const` valutato in modo lazy mantiene il proprio ambiente di dichiarazione, non influenzato da dichiarazioni successive. Le lambda possono usare costanti enum racchiuse senza catturare spazio di archiviazione a runtime; le enum locali nei template vengono valutate per ciascuna istanza concreta.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-reference/constexpr.md) · [de-DE](../../de-DE/language-reference/constexpr.md) · [es-ES](../../es-ES/language-reference/constexpr.md) · [fr-FR](../../fr-FR/language-reference/constexpr.md) · [it-IT](constexpr.md) · [ja-JP](../../ja-JP/language-reference/constexpr.md) · [ko-KR](../../ko-KR/language-reference/constexpr.md) · [pt-BR](../../pt-BR/language-reference/constexpr.md) · [ru-RU](../../ru-RU/language-reference/constexpr.md) · [zh-CN](../../zh-CN/language-reference/constexpr.md) · [zh-TW](../../zh-TW/language-reference/constexpr.md)
