# SDK C#

`VeroScriptCSharp` è l'adattatore .NET compatibile con NativeAOT per l'ABI C
stabile di VeroScript Interop. Fornisce sessioni gestite, valori, callback,
binding host, pacchetti, reflection, localizzazione e diagnostica JIT senza
duplicare il compilatore o la VM.

Il pacchetto gestito è destinato ad applicazioni che utilizzano .NET 8 o .NET 9.
La libreria nativa `VeroScriptInterop` è un input di distribuzione separato e
attendibile e deve corrispondere all'architettura del processo. I sorgenti e i
pacchetti VeroScript non dipendono da C# o .NET.

L'ABI Interop attuale è `0x00000102` (ABI 0.1.2). L'adattatore gestito richiede una corrispondenza esatta della versione ABI. Verifica `VeroScriptRuntime.AbiVersion` prima di creare una sessione e distribuisci il pacchetto gestito e la libreria nativa Interop da release corrispondenti.

## Host minimale

```CSharp
using System;
using VeroScript;

using var session = new VeroScriptSession(new()
{
	Print = Console.WriteLine,
	Diagnostic = Console.Error.WriteLine,
});
session.ApplyConfiguration(new VeroScriptConfiguration
{
	ExecutionBackend = VeroScriptExecutionBackend.Mixed,
});

var loaded = session.LoadSource("""
    int Add(int left, int right)
    {
        return left + right;
    }

    int main()
    {
        print(Add(20, 22));
        return 0;
    }
    """, "main.vs");
if (!loaded.Success)
{
	throw new VeroScriptException(VeroScriptStatus.EngineError, "load failed");
}

var run = session.Run();
if (!run.Success)
{
	throw new VeroScriptException(VeroScriptStatus.EngineError, "execution failed");
}
```

`VeroScriptSessionOptions.Print` riceve le righe di output dello script e `VeroScriptSessionOptions.Diagnostic` riceve le righe di diagnostica. Entrambi sono opzionali. Consulta [ciclo di vita dei callback durante l'eliminazione](session.md#session-disposal).

## Mappa della documentazione

- [Sessioni e runtime](session.md): distribuzione, configurazione, esecuzione, diagnostica, policy JIT e threading.
- [Valori e proprietà](values.md): valori scalari, contenitori, viste in prestito nei callback e callable.
- [Binding host](host-bindings.md): tipi nativi, funzioni, classi, protocolli, intercettazione e callback di mutazione.
- [Pacchetti, reflection e localizzazione](packages.md): trasferimento dei pacchetti, confini di fiducia, metadati, serializzazione e cataloghi.
- [C# AOT](aot.md): sorgenti C# generati, bundle deterministici, distribuzione NativeAOT e costrutti non supportati.
- [Frontend C#](frontend.md): dichiarazioni semantiche basate su Roslyn e mappatura dei tipi.
- [C# BindGen](bindgen.md): Binding Catalog, sorgenti di registrazione live, riferimenti API e bridge AOT.
- [Transpiler C#](transpiler.md): conversione semantica dal sottoinsieme C# supportato a sorgenti VeroScript.

Utilizza il riferimento del linguaggio per la sintassi di VeroScript. Questo
modulo documenta il confine gestito C# e le regole del ciclo di vita imposte
dall'ABI Interop.

- [Android e iOS / MAUI](mobile.md)

## Memoria gestita

Il runtime caricato deve annunciare `VeroScriptCapabilities.Memory`; i runtime compatibili più vecchi generano `NotSupportedException` prima delle chiamate native o del pinning. Usa `context.Memory` nei callback e `session.Memory` quando la sessione è inattiva. I gestori personalizzati di `Memory<byte>` devono supportare `Pin` e consentire `Unpin` sul thread di rilascio finale; una registrazione fallita rilascia il pin.

Le operazioni di memoria nei callback e `GetArgumentAddress` devono essere eseguite sul thread gestito del callback; l'accesso cross-thread segnala `WrongThread`. Un lease può essere eliminato su un altro thread dopo che il suo utilizzo è terminato.

API host: `session.Memory` / `SetMemoryLimits`. Consulta il riferimento [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md) per proprietà, quote, scadenza delle viste e lease.

- [Memoria gestita dall'host](memory.md)

## Lingua della diagnostica degli strumenti sorgente

Il frontend C# e gli strumenti C# BindGen/Transpiler emettono attualmente la propria guida e la propria diagnostica in inglese; la diagnostica di Roslyn viene acquisita con cultura invariante. Le CLI di BindGen e Transpiler non accettano `--lang`. `--language-version` seleziona la versione della sintassi C#, non la lingua di visualizzazione. La lingua della diagnostica del runtime nativo configurata tramite `VeroScriptRuntime.CurrentLanguage` è un'impostazione separata.

## variant

Consulta [Interop SDK — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#exported-value-lifetime).

```csharp
using var payload = new VeroScriptValue();
payload.Set(42);
using var box = session.CreateVariant("int", payload);
string type = box.VariantTypeName;
using var extracted = box.GetVariantValue();
```

Carica un'applicazione con `VeroScriptSession.LoadApplication(absolutePath, optionsJson)` e verificane il risultato prima di chiamare `Run()`. I percorsi nelle opzioni dell'host devono essere assoluti. Segui il [contratto di caricamento delle applicazioni](../../../../../../../VeroScriptApplication/Resources/Docs/User/it-IT/index.md) per la configurazione di ambiente, firma e fiducia.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
