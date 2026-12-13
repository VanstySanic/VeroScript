# SDK Python

`VeroScriptPython` è l'adattatore CPython per l'ABI Interop di VeroScript.
Consente a un'applicazione Python di caricare ed eseguire VeroScript, chiamare
funzioni script, esporre callback e classi Python tipizzate, ispezionare
metadati e lavorare con pacchetti e valori senza usare tipi runtime C++ privati.

Il pacchetto supporta esecuzione VM, mixed e JIT; diagnostica strutturata;
valori scalari e contenitori tipizzati; funzioni e classi host; overlay dei
sorgenti; hot reload; policy e statistiche JIT; reflection; operazioni sui
pacchetti; callable trattenuti; serializzazione esterna; eventi di mutazione e
localizzazione.

## Installazione e confine di runtime

Installa il wheel pubblicato con:

```text
python -m pip install veroscript
```

L'estensione richiede una corrispondenza esatta con l'ABI Interop nativa: `0x00000102` (0.1.2). Una discrepanza genera `ImportError` durante l'importazione di `veroscript`. Mantieni insieme le librerie native del wheel; non sostituire la sua libreria Interop con una proveniente da un'altra release. Dopo un'importazione riuscita, `veroscript.ABI_VERSION` segnala l'ABI e `veroscript.RUNTIME_VERSION` segnala la versione del runtime.

Il wheel contiene l'estensione Python, la libreria Interop corrispondente, i
cataloghi runtime, le informazioni di tipizzazione e i file della libreria
standard. Il runtime Python è fornito dall'applicazione host. L'estensione
nativa è specifica per la versione minore di CPython, quindi installa un wheel
corrispondente alla versione Python e all'architettura in esecuzione.

Il pacchetto è tipizzato: `py.typed` e il contratto nativo `_veroscript.pyi`
sono inclusi per gli strumenti di controllo statico dei tipi. I callback host
Python riacquisiscono il GIL; le eccezioni nei callback vengono segnalate come
`CallbackError` anziché propagarsi attraverso l'ABI C.

I wheel pubblicati supportano CPython standard 3.11–3.15 con GIL abilitato; gli interpreti di debug e free-threaded non sono supportati. Scegli un wheel corrispondente al sistema operativo, all'architettura del processo e alla versione minore di CPython. I wheel Linux mantengono la compatibilità con la propria piattaforma nativa; non dare per scontato che un wheel compilato su un'altra distribuzione Linux funzioni sulla tua.

Il modulo nativo in un archivio o installer dell'SDK Python corrisponde solo alla versione minore di CPython utilizzata per quel pacchetto. Per utilizzare una diversa versione minore supportata, installa il relativo wheel nell'ambiente di quell'interprete.

## Esecuzione minimale

```Python
from veroscript import Backend, Session

source = """
int main(string[] args)
{
	print("arguments={}", len(args));
	return 0;
}
"""

with Session(backend=Backend.MIXED, script_args=("one", "two")) as session:
	result = session.load_source(source, "main.vs")
	if not result.success:
		raise RuntimeError(result.diagnostics)
	result = session.run()
	if not result.success:
		raise RuntimeError(result.diagnostics)
```

## Mappa della documentazione

- [Sessioni ed esecuzione](session.md): configurazione, caricamento, chiamate, risultati, backend, policy JIT, hot reload e threading.
- [Valori e contenitori](values.md): valori scalari, contenitori tipizzati, canali, proprietà e callable trattenuti.
- [Binding host](host-bindings.md): funzioni tipizzate, decoratori, classi Python, callback e gestione delle mutazioni.
- [Pacchetti, reflection e localizzazione](packages.md): pacchetti, metadati, reflection, serializzazione, riferimenti e cataloghi di lingua.
- [Python AOT](aot.md): generazione Python standalone, bundle sorgente, semantica supportata ed esclusioni deliberate.
- [Frontend Python](frontend.md): analisi statica di Python tipizzato e AST delle dichiarazioni.
- [Python BindGen](bindgen.md): dichiarazioni Python tipizzate verso Binding Catalog v1 e artefatti di progetto.
- [Transpiler Python](transpiler.md): conversione rigorosa di sorgenti Python tipizzati in VeroScript validato.

Il riferimento del linguaggio rimane la fonte di verità per la sintassi e la
semantica di VeroScript. Questo modulo documenta il confine Python e non
trasforma la sintassi Python in sintassi VeroScript.

[Python su Android e iOS](mobile.md)

## Memoria gestita

API host: `session.memory` / `current_memory()` / `set_memory_limits`. Consulta il riferimento [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md) per proprietà, quote, scadenza delle viste e lease.

- [Memoria gestita dall'host](memory.md)

## variant

Consulta [Interop SDK — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#exported-value-lifetime).

```python
from veroscript import Session, Value
with Session() as session:
	payload = Value(42, kind="int32")
	box = session.variant("int", payload)
	assert box.variant_has_value()
	assert box.variant_type_name() == "int"
	extracted = box.variant_get()
	assert extracted.value == 42
```

Carica un'applicazione con `Session.load_application(absolute_path, options=...)` e verificane il risultato prima di chiamare `run()`. I percorsi nelle opzioni dell'host devono essere assoluti. Segui il [contratto di caricamento delle applicazioni](../../../../../../../VeroScriptApplication/Resources/Docs/User/it-IT/index.md) per la configurazione di ambiente, firma e fiducia.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
