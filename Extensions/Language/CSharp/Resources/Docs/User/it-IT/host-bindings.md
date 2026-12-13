# Binding host C#

Registra le dichiarazioni host prima di caricare il sorgente che le utilizza.
L'API gestita descrive le firme ricorsivamente tramite `VeroScriptNativeType`;
le annotazioni dei callback o la reflection C# non sostituiscono una firma
VeroScript esplicita.

## Descrizioni dei tipi nativi

`VeroScriptNativeType` supporta `Void`, tutti i tipi interi a larghezza fissa e
in virgola mobile, `Bool`, `String`, `HostObject`, `Enum`, contenitori e
`Function`. I tipi contenitore e funzione usano `TypeArguments`. I nomi di
funzione al confine nativo utilizzano firme canoniche come `fn(int)->int`,
mentre il sorgente VeroScript scrive lo stesso tipo come `function(int)->int`.

`VeroScriptNativeParameter` combina un tipo con `None`, `Ref` o `ConstRef`. Usa
`Ref` solo quando il callback scrive indietro nell'archiviazione dello script.

La superficie di registrazione include l'API compatta `RegisterFunction` e i
metodi orientati ai metadati `RegisterHostFunction`, `RegisterAnnotation`,
`RegisterHostType`, `RegisterHostMember`, `RegisterHostProtocol`,
`RegisterTypeAlias`, `RegisterGenericHostTypeTemplate` e
`InstantiateGenericHostType`. Registra le dichiarazioni prima di caricare il
sorgente che vi fa riferimento.

## Funzioni e callback

```CSharp
session.RegisterFunction(
	"host_double",
	VeroScriptNativeType.Int32,
	[VeroScriptNativeType.Int32],
	(context, result) =>
	{
		result.Set(context.GetArgument(0).GetInt32() * 2);
	});
```

Il callback riceve un `VeroScriptCallContext` e un valore di ritorno in
prestito. Usa `GetArgument` per gli argomenti di sola lettura e
`GetMutableArgument` per un riferimento mutabile dichiarato. `InvokeFunction` e
`InvokeCallable` possono chiamare target script da un callback. `ArgumentCount`,
`ProgramGeneration` e `GetHostThis` espongono il contesto del callback; scrivi
il valore di ritorno nella vista fornita e chiama `context.SetError(...)` per
un errore deliberato. Le eccezioni gestite vengono tradotte in errori del
callback.

Quando uno script annidato chiama `exit(code)`, `InvokeFunction` e `InvokeCallable` generano `VeroScriptExitException` con l'esatto `ExitCode`, incluso zero. La sessione esterna segnala la stessa uscita nel proprio `VeroScriptRunResult`. L'uscita preserva gli slot degli argomenti ref della chiamata annidata.

Per metadati più ricchi usa `VeroScriptHostFunctionDefinition`, inclusi
documentazione, nomi e documentazione dei parametri, annotazioni, parametri di
tipo e flag per oggetti host generici.

## Tipi e membri host

`VeroScriptHostTypeDefinition` descrive tipi host enum, struct e class.
`VeroScriptHostMemberDefinition` registra costruttori, metodi, metodi statici,
proprietà, campi, costanti statiche, membri enum e operatori. I membri possono
descrivere metodi const, ricevitori mutabili, metadati dei parametri,
annotazioni e documentazione del valore di ritorno.

I tipi host generici utilizzano `VeroScriptGenericHostTypeContext`. Una factory
riceve gli argomenti di tipo concreti e può aggiungere membri o installare
protocolli di clone, uguaglianza, hash e sottoclasse. I callback dei protocolli
sono trattenuti dalla sessione. Il contesto della factory espone
`ArgumentCount`, `GetArgument`, `SetType`, `AddMember`, `SetProtocol` e
`SetError`; i suoi argomenti in prestito sono validi solo durante il callback
della factory.

## Intercettazione e mutazione

Un intercettore di istanza riceve un metodo risolto e gli argomenti. Installalo
con `SetInstanceCallInterceptor`. Può restituire `Unhandled`, fornire un
risultato sostitutivo, chiamare `Proceed` o restituire `Failed`. Usa
`CallMethodBypassingInterceptor` quando un'operazione host deve evitare
l'intercettore. `VeroScriptInterceptContext` espone `Receiver`, `ArgumentCount`,
`GetTarget`, `GetArgument`, `Proceed` e `SetError`; il ricevitore e gli
argomenti sono in prestito per l'ambito del callback.

I gestori di mutazione vengono installati con `SetMutationHandler` e osservano
scritture di campi e aggiunte, rimozioni, impostazioni e svuotamenti dei
contenitori. Le viste di mutazione sono valori in prestito con ambito di
callback. Una notifica non può annullare una mutazione già completata.

## Serializzazione e riferimenti

`RegisterExternalSerializer` installa callback di persistenza esterna.
`SerializeObject` e `DeserializeObject` scambiano un payload binario arbitrario
con una versione di codifica, mentre `ApplyClassDefaults` applica i valori
predefiniti registrati dopo la creazione o il caricamento di un oggetto.
`EnumerateObjectReferences` visita i riferimenti script e host; i valori in
prestito scadono dopo ogni callback visitor. `RetainCallable` crea un wrapper
callable proprietario per una funzione o chiusura script. I callback di
serializzazione usano `TypeName`, `MutationVersion`, `FieldCount`, `GetField` e
`SetBytes` lato serializzazione, ed `EncodedVersion`, `GetBytes`, `AddField` e
`SetError` lato deserializzazione.

Queste funzionalità servono alla persistenza e alla gestione del grafo di
oggetti. Non rendono attendibili i byte dei pacchetti o le librerie host; valida
separatamente l'identità prevista del pacchetto e la provenienza delle librerie
native.

## Policy sui nomi delle annotazioni

`RegisterAnnotation` usa `VeroScriptAnnotationDefinition.CaseSensitive = true`
per impostazione predefinita. Impostalo su `false` per normalizzare le lettere
ASCII nel nome di una singola annotazione. I nomi degli argomenti e le chiavi
dei metadati rimangono esatti e la reflection conserva la grafia del sorgente.
Registrazioni sovrapposte esatte e normalizzate falliscono senza modificare il
catalogo; `ExportBindingsJson()` preserva `caseSensitive`. La registrazione
fornisce anche documentazione per compilazione, reflection e tooling; i
processori vengono installati separatamente. Distribuisci l'adattatore con
l'SDK nativo corrente corrispondente, il cui descrittore di annotazione include
il campo della policy sul nome.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/host-bindings.md) · [de-DE](../de-DE/host-bindings.md) · [es-ES](../es-ES/host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](../pt-BR/host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
