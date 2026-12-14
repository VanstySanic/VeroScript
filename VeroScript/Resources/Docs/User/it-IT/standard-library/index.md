# Riferimento della libreria standard

La libreria standard di VeroScript fornisce moduli per algoritmi comuni, aggregazione numerica, stato casuale deterministico, stringhe, matematica, file, percorsi, concorrenza ed eventi. Uno script può importare `core.vs` per l'intera libreria runtime aggregata oppure importare solo i moduli necessari.

Quando si chiamano funzioni appartenenti a un modulo, utilizzare il namespace pubblico completo, come `std::strings::join` o `std::concurrent::spawn`. Le forme globali prive di namespace vengono rifiutate. I tipi fondamentali e le funzioni dirette come `array<T>` e `print` continuano ad accettare i rispettivi nomi canonici. Gli alias di namespace non sostituiscono l'importazione richiesta del modulo. [std](../language-basics/standard-namespace.md).

## Indice dei moduli

- [Funzioni integrate](builtins.md): output a runtime, conversioni, funzioni numeriche e d'ambiente; i wrapper di input richiedono `io.vs`.
- [Modulo di ingresso core](core.md): riesporta i moduli runtime elencati in tale riferimento; `compiler.vs` richiede un'importazione esplicita.
- [Stringhe](string.md): ricerca, estrazione di sottostringhe, suddivisione, unione, rimozione di spazi, conversione di maiuscole/minuscole, sostituzione e formattazione.
- [Matematica](math.md): trigonometria, radici quadrate, arrotondamento e limitazione di intervallo.
- [Algoritmi](algorithm.md): ordinamento generico di array, inversione, ricerca, conteggio e ricerca binaria.
- [Numerica](numeric.md): accumulazione generica, somme e medie.
- [Casuale](random.md): flussi pseudo-casuali deterministici con stato indipendente esplicito.
- [I/O](io.md): file, directory, input standard e directory di lavoro.
- [Percorsi](path.md): nomi di file, nomi di directory, estensioni e composizione di percorsi.
- [Concorrenza](concurrent.md): canali, task isolati, attesa di task e annullamento cooperativo.
- [Eventi](events.md): delegati unicast e multicast.
- [Memoria gestita](memory.md): identità dei riferimenti `std::memory`, buffer binari, ordine dei byte e viste condivise.
- [Attributi e metodi chiamabili](attribute.md): valori osservabili `std::attribute<T>` e metodi chiamabili `std::bind_method<F>`.
- [Internazionalizzazione delle applicazioni — std::i18n](i18n.md): cataloghi di locale `std::i18n`, ricerca di messaggi e formattazione.
- [Type traits a tempo di compilazione — std::traits](traits.md): query di tipo a tempo di compilazione e trasformazioni `*_t` di `std::traits` (`traits.vs` / `core.vs`).
- [Fondamenti della libreria standard](foundation.md): utilità runtime fondamentali, helper condivisi e convenzioni di base.
- [variant — Contenitore dinamico di valori](variant.md): contenitori di valori a tipizzazione dinamica e ispezione del tipo a runtime.
- [Estensioni di compilazione](compiler.md): API per estensioni in fase di compilazione (richiede un esplicito `import "compiler.vs";`; non riesportato da `core.vs`).

## Convenzioni di importazione

Importare la libreria completa:

```VeroScript
import "core.vs";
```

Oppure importare singoli moduli:

```VeroScript
import "string.vs";
import "path.vs";
```

Le funzioni della libreria standard sono normalmente dichiarazioni esportate. I tipi dei parametri e di ritorno sono definiti dall'implementazione del modulo corrispondente; le operazioni che coinvolgono file, thread o l'ambiente host possono inoltre dipendere dai permessi a runtime e dalla configurazione dell'host.

Importare `compiler.vs` esplicitamente in un'estensione di compilazione. Non viene riesportato da `core.vs`, e importarlo nel normale codice runtime non conferisce privilegi di compilazione.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/index.md) · [de-DE](../../de-DE/standard-library/index.md) · [es-ES](../../es-ES/standard-library/index.md) · [fr-FR](../../fr-FR/standard-library/index.md) · [it-IT](index.md) · [ja-JP](../../ja-JP/standard-library/index.md) · [ko-KR](../../ko-KR/standard-library/index.md) · [pt-BR](../../pt-BR/standard-library/index.md) · [ru-RU](../../ru-RU/standard-library/index.md) · [zh-CN](../../zh-CN/standard-library/index.md) · [zh-TW](../../zh-TW/standard-library/index.md)
