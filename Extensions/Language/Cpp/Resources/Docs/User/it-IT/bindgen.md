# C++ BindGen

`VeroScriptCppBindGen` converte il sottoinsieme supportato di dichiarazioni C++ in un VeroScript Binding Catalog. Il catalogo contiene metadati per il compilatore e gli strumenti. Non è un'implementazione runtime e gli stub di callback generati sono stub di catalogo sicuri anziché thunk di invocazione nativi; l'adattatore host deve comunque registrare le effettive funzioni C++.

## Input e output

Il generatore fornisce `GenerateBindings` per un AST e `GenerateBindingsFromSource`, `GenerateBindingsFromFile` e `GenerateBindingsFromFiles` per gli input sorgente. `GenerateBindingProject` fonde più file e restituisce:

- un unico `CatalogJson` autorevole;
- `ApiReferences` opzionali per ciascun input destinate alla documentazione leggibile;
- un `ManifestJson` deterministico;
- diagnostiche e un risultato `Succeeded()`.

`FBindGenOptions::bEmitApiReference` controlla il riferimento API opzionale. Catalogo, riferimenti e manifest vengono consolidati in un'unica transazione. I nomi base di input in collisione ricevono hash deterministici del percorso, in modo che l'output non dipenda dall'ordine di scansione.

`FBindGenProjectLayout` specifica il catalogo unificato, la directory dei riferimenti API e il manifest di progetto. Mantenere il catalogo unificato come fonte autorevole per compilatore e IDE; i riferimenti per singolo input sono viste documentali e non sostituiscono l'insieme unificato delle dichiarazioni.

Il manifest di progetto utilizza questi campi stabili:

```json
{
	"version": 1,
	"kind": "veroscript.cpp-binding-project",
	"catalogRole": "merged",
	"catalog": "bindings.json",
	"inputs": ["Include/Types.hpp"],
	"apiReferences": [
		{
			"input": "Include/Types.hpp",
			"path": "api/Types.vs.txt"
		}
	]
}
```

Il catalogo unificato viene emesso una sola volta. I riferimenti API sono viste opzionali leggibili; le rispettive voci `input` e `path` descrivono la relazione generata.

## Utilizzo da riga di comando

```powershell
VeroScriptCppBindGen Resources/Examples/BindingInput.hpp Resources/Examples/BindingExtras.hpp `
  --catalog build/BindingInput.bindings.json `
  --api-reference build/BindingInput.vs.txt
```

Per un catalogo a livello di progetto e un file di riferimento per ciascun input:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

Il catalogo unificato è l'input autorevole per il compilatore. I file di riferimento API sono destinati alle persone e alla documentazione; non compilarli come implementazione.

Le opzioni CLI sono `--catalog <output.json>` (obbligatoria), `--api-reference <output.vs.txt>` per un singolo riferimento, `--api-reference-dir <directory>` per un riferimento per input, `--manifest <output.json>` per il manifest di progetto, `--version` e `--help`. `--api-reference` e `--api-reference-dir` si escludono a vicenda.

## Dichiarazioni preservate e rifiutate

BindGen preserva nomi qualificati, identità e tipi sottostanti degli enum, tipologie dei membri, costruttori, operatori, metodi `const`, parametri `ref`/`const ref`, alias di tipo ordinari e template di alias con parametri di tipo. I valori predefiniti sugli alias vengono rifiutati perché non sono rappresentabili nello schema del catalogo. Accetta espressioni enum intere e a singolo carattere portabile che usano raggruppamenti, enumeratori precedenti, operatori unari, aritmetici, di shift, bit a bit, booleani, logici, relazionali e di uguaglianza, con validazione controllata dell'intervallo.

Gli attributi C++ su tipi, enum, enumeratori, campi, funzioni e parametri vengono scritti come annotazioni strutturate. Sono accettati attributi senza ambito e i namespace riservati `veroscript::`/`vero::`; i namespace di fornitori estranei devono essere mappati oppure vengono rifiutati. Gli attributi senza valore rimangono argomenti flag e i valori di attributo con nome vengono preservati fedelmente (round-trip) nel catalogo.

Vengono rifiutati puntatori grezzi, riferimenti in ritorno, ereditarietà host-verso-host, membri eliminati (`= delete`), campi statici mutabili, overload di metodi con nome, funzioni libere in overload, argomenti predefiniti, variabili globali libere, campi riferimento, funzioni libere con linkage interno e valori enum esterni all'intervallo del tipo sottostante dichiarato. Il catalogo contiene solo metadati; l'adattatore host deve comunque registrare le effettive implementazioni native.

Vedere [Binding host](bindings.md) per il riferimento completo ai campi del catalogo e il confine di registrazione a runtime.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
