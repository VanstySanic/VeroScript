# Frontend C#

`VeroScriptCSharpFrontend` è il frontend semantico delle dichiarazioni C#
utilizzato dal generatore di binding C#. Utilizza Roslyn internamente ma
pubblica un modello di dichiarazioni di proprietà di VeroScript, in modo che i
consumer non dipendano dalla sintassi di Roslyn o dai cicli di vita degli
oggetti semantici al proprio confine pubblico.

## Modello di dichiarazioni

Il frontend accetta più file sorgente e registra dichiarazioni parziali,
namespace, classi, struct, interfacce, record, enum, delegati, campi, proprietà,
eventi, costruttori, metodi, operatori, attributi, documentazione XML, forma dei
tipi generici, posizioni nel sorgente e metadati di parametri e ritorni
`ref`/`in`/`out`. Gli ID diagnostici di Roslyn e le posizioni nel sorgente
vengono preservati per gli strumenti downstream.

La mappatura dei tipi copre primitive C#, array monodimensionali, `List<T>`,
`Dictionary<TKey,TValue>`, `SortedDictionary<TKey,TValue>`, `HashSet<T>`,
`Queue<T>`, `Stack<T>`, enum dichiarati e tipi host esplicitamente noti. Tipi
nullable, puntatori, delegati, `dynamic`, tipi non risolti e parametri di tipo
aperti falliscono in modo sicuro (fail closed) anziché perdere la propria
semantica.

L'accessibilità delle proprietà e dei tipi annidati viene valutata
indipendentemente. I tipi base CLR impliciti vengono distinti dall'ereditarietà
scritta dall'utente in modo che un consumer di binding non esponga mutazioni
private né confonda `System.ValueType` con una classe base host.

## Relazione con BindGen e Transpiler

Questo modulo è una libreria semantica di build-time, non l'SDK runtime gestito
e non un motore di esecuzione VeroScript. `VeroScriptCSharpBindGen` consuma il
suo modello per produrre Binding Catalog, sorgenti di registrazione live e
sorgenti bridge AOT. `VeroScriptCSharpTranspiler` consuma lo stesso modello per
la conversione rigorosa da sorgenti C# a VeroScript e per le source map. Roslyn
è una dipendenza di build/tooling del solo frontend; l'SDK runtime rimane privo
di dipendenze e compatibile con NativeAOT.

Usa direttamente il frontend quando uno strumento di build necessita della
struttura delle dichiarazioni o della diagnostica sul sorgente. Usa la CLI di
BindGen quando il risultato deve essere consumato dalla compilazione VeroScript
o dalla registrazione host.

## Arità generica dei contenitori standard

<a id="container-mapping-arity"></a>

La mappatura dei contenitori standard richiede l'arità generica dichiarata: un argomento per `List<T>`, `HashSet<T>`, `Queue<T>` e `Stack<T>`, e due per `Dictionary<TKey,TValue>` e `SortedDictionary<TKey,TValue>`. Un tipo personalizzato con lo stesso nome ma arità diversa non viene convertito in un contenitore integrato malformato; richiede una mappatura esplicita di tipo host noto oppure fallisce con `VSCF2008`.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
