# Pacchetti, reflection e localizzazione C#

## Proprietà e attendibilità dei pacchetti

Consulta [Interop SDK — Pacchetti e hot reload](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#package-container-format).

`VeroScriptPackage` analizza un pacchetto applicazione o libreria ed espone
tipo, nome, versione, metadati e byte canonici firmati. `GetMetadata()`
restituisce record di metadati proprietari, `HasCompiledModule` indica se il
pacchetto analizzato può ancora trasferire il proprio modulo compilato e
`GetCanonicalSignedBytes()` restituisce i byte coperti dalla firma dell'editore.
L'analisi convalida il formato del contenitore, non l'autenticità dell'editore:

```CSharp
using var package = VeroScriptPackage.Read(packageBytes);
Console.WriteLine(package.Name);
Console.WriteLine(package.GetCanonicalSignedBytes().Length);

var loaded = session.LoadPackage(package);
```

Una chiamata riuscita a `LoadPackage` o `ReloadPackage` trasferisce il modulo
compilato nella sessione. I metadati del pacchetto e i byte canonici rimangono
leggibili, ma la stessa istanza di pacchetto non può trasferire il proprio
modulo compilato una seconda volta. Analizza nuovamente i byte originali quando
è necessario un altro trasferimento. Verifica la firma dell'editore su
`GetCanonicalSignedBytes()` prima di caricare un pacchetto non attendibile.

`BuildPackageFile` restituisce i byte del pacchetto e un `VeroScriptRunResult`.
Le opzioni del pacchetto controllano il tipo applicazione/libreria, il nome, la
versione, i metadati e se le informazioni di debug vengono rimosse.

## JSON di reflection e binding

`ExportReflectionJson()` restituisce i metadati per i moduli script caricati.
`ExportBindingsJson()` restituisce i metadati dei binding host registrati.
Questi documenti JSON sono destinati al tooling e all'ispezione; non
sostituiscono l'API tipizzata di registrazione gestita.

I dati di reflection possono includere informazioni su moduli, tipi, campi,
metodi, funzioni, variabili globali, enum e annotazioni. I descrittori di
binding usano argomenti di tipo ricorsivi; non dedurre i tipi chiave/valore di
un contenitore da un nome visualizzato legacy.

## Localizzazione

`VeroScriptRuntime.CurrentLanguage` seleziona la lingua della diagnostica a
livello di processo. Usa `GetAvailableLanguagesJson()` per popolare un selettore
di lingua e carica o unisci i cataloghi tramite
`VeroScriptRuntime.LoadCatalogDirectory` o
`VeroScriptRuntime.MergeCatalogDirectory`. Il primo sostituisce la radice dei
cataloghi; il secondo unisce i cataloghi dell'applicazione e può facoltativamente
sovrascrivere le voci esistenti. La diagnostica runtime conserva ID di messaggio
stabili e argomenti segnaposto; `FormatDiagnostic` utilizza il catalogo
selezionato per produrre il testo visualizzato.

```CSharp
using System.Text.Json;

foreach (var language in JsonSerializer.Deserialize<string[]>(
	VeroScriptRuntime.GetAvailableLanguagesJson()) ?? [])
	Console.WriteLine(language);
VeroScriptRuntime.CurrentLanguage = "fr-FR";
```

La modifica della lingua è thread-safe nel runtime nativo, ma un host dovrebbe
definire quando è consentita una modifica della lingua a livello di processo in
modo che operazioni UI concorrenti non mescolino lingue diverse. I controlli
sugli argomenti o sul ciclo di vita dell'SDK possono generare eccezioni in
inglese; la selezione della lingua si applica alla diagnostica del runtime.

## Capacità e compatibilità

Verifica `VeroScriptRuntime.Capabilities` prima di utilizzare pacchetti
opzionali, hot reload, binding, reflection, intercettazione, callback di
mutazione, enumerazione di contenitori, callable trattenuti, tipi host generici,
serializzazione, governance dell'esecuzione o diagnostica JIT. La governance
dell'esecuzione copre i limiti cooperativi di istruzioni/tempo, l'annullamento e
la policy delle capacità della libreria standard.
`VeroScriptRuntime.AbiVersion` deve corrispondere esattamente all'ABI dell'adattatore `0x00000102` (0.1.2). Distribuisci il pacchetto gestito, la libreria nativa Interop e i cataloghi runtime da release corrispondenti.

Consulta [Valori e proprietà C# — Valori in prestito e callable](values.md#managed-call-lifetime).

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
