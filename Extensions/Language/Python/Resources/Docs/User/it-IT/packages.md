# Pacchetti, reflection e localizzazione Python

## Pacchetti

Consulta [Interop SDK — Pacchetti e hot reload](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#package-container-format).

`Package.from_file(path)` analizza un pacchetto da disco e `package_kind`
identifica se si tratta di un pacchetto applicazione o libreria. La proprietà
`canonical_signed_bytes` restituisce l'esatta sequenza canonica di byte su cui
applicare la firma dell'editore. Una sessione può caricare, ricaricare o
compilare pacchetti tramite `load_package`, `reload_package` e
`build_package_file`.

Un `Package` analizzato è un'istantanea immutabile. Crea un nuovo oggetto per
leggere byte diversi; chiamare nuovamente `__init__` genera `veroscript.Error`.

`Session.build_package_file` restituisce i byte del pacchetto e un `RunResult`:

```Python
from veroscript import Package, PackageKind, Session

with Session() as builder:
	data, result = builder.build_package_file(
		"main.vs",
		kind=PackageKind.APPLICATION,
		package_name="example",
		package_version=1,
		metadata={"build": b"release"},
	)
	if not result.success:
		raise RuntimeError(result.diagnostics)

package = Package(data)
with Session() as runner:
	loaded = runner.load_package(package)
	if loaded.success:
		runner.run()
```

`PackageKind.APPLICATION` crea un pacchetto applicazione eseguibile;
`PackageKind.LIBRARY` crea un pacchetto libreria. Un pacchetto analizzato
possiede il proprio handle nativo e può sopravvivere alla sessione che ne ha
creato i byte. L'analisi del pacchetto convalida la struttura del contenitore,
non l'autenticità dell'editore. Verifica la firma dell'editore sui byte
canonici firmati del pacchetto prima di caricare dati non attendibili.

## Metadati di reflection e binding

`session.reflection()` restituisce il JSON di reflection runtime decodificato
in mappature Python. `session.bindings()` restituisce i metadati per i binding
host registrati. Questi oggetti descrivono dichiarazioni e metadati per il
tooling; non sono l'implementazione runtime dei tipi corrispondenti.

Gli overlay dei sorgenti sono utili nei flussi di lavoro con reflection ed
editor:

```Python
with Session(source_overlays={
	"virtual/helper.vs": "export int Answer() { return 42; }",
}) as session:
	session.load_source(
		'import "helper.vs"; int main() { print(Answer()); return 0; }',
		"virtual/main.vs",
	)
	metadata = session.reflection()
```

## Riferimenti a oggetti

`enumerate_object_references(instance)` accetta un `Value` oggetto script e deve essere chiamato sul thread creatore della sessione mentre la sessione è inattiva. Restituisce una tupla di record `ExternalReference`. Ogni `kind` è `ExternalReferenceKind.SCRIPT_OBJECT` o `ExternalReferenceKind.HOST_OBJECT`; ogni `value` possiede un wrapper `Value` clonato. Ciò copia il riferimento preservando l'identità dell'oggetto, non il grafo degli oggetti. La tupla e i suoi valori possono essere trattenuti dopo l'enumerazione e non sono viste in prestito di callback. Continuano ad applicarsi le normali regole di valori, sessione, eliminazione e threading.

## Localizzazione della diagnostica

```Python
from veroscript import available_languages, get_language, set_language

print(available_languages())
set_language("zh-CN")
print(get_language())
```

La selezione della lingua è a livello di processo. La diagnostica runtime usa
il catalogo selezionato e ricade sul testo inglese autorevole quando un
catalogo o una traduzione è assente. Usa `merge_catalog_directory(directory,
override_existing=False)` per aggiungere cataloghi applicativi senza sostituire
l'albero dei cataloghi runtime.

## Compatibilità e prestazioni

`ABI_VERSION`, `RUNTIME_VERSION` e `CAPABILITIES` identificano il runtime
nativo caricato. Controlla le capacità prima di fare affidamento su funzionalità
opzionali come pacchetti, reflection, valori contenitore, diagnostica JIT, hot
reload o governance dell'esecuzione. La governance dell'esecuzione copre i
limiti cooperativi di istruzioni/tempo, l'annullamento e la policy delle
capacità della libreria standard.

Le statistiche JIT espongono contatori di compilazione, dispatch, fallback,
budget e fast-path. Il contatore `direct_native_calls` registra le chiamate JIT
nell'ambito della generazione che hanno raggiunto un altro punto di ingresso
nativo senza passare attraverso il bridge dei valori della VM. Questi valori
costituiscono evidenze diagnostiche per una specifica sessione, non una promessa
di accelerazione fissa. Per le misurazioni, usa un'esecuzione normale, un carico
di lavoro rappresentativo, backend e input fissi e un warm-up controllato.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
