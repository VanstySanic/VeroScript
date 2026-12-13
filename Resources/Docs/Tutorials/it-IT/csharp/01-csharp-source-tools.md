# 01: Generare artefatti di binding C#

Genera un catalogo di binding, un riferimento API, sorgenti di registrazione attiva e un bridge AOT dalle stesse dichiarazioni gestite. Il frontend semantico analizza i sorgenti a tempo di compilazione; non crea una sessione script.

Usare strumenti `veroscript-csharp-bindgen` e `veroscript` corrispondenti su PATH, una directory scrivibile per la lezione e un progetto host .NET compatibile con l'SDK selezionato. Eseguire ogni comando da quella directory. La generazione produce input di build; compilare l'host e registrare le callback sono passaggi separati.

L'esecuzione AOT seguente usa il progetto `net8.0` generato. Installare un SDK .NET in grado di compilare quel target e un runtime .NET corrispondente per eseguirlo.

## Passaggio 1: preparare gli input

Salvare la dichiarazione host come `HostApi.cs`:

```csharp
public sealed class HostApi
{
	public static int Add(int left, int right)
	{
		return left + right;
	}
}
```

Salvare il chiamante come `app.vs`:

```VeroScript
int main()
{
	print(HostApi::Add(20, 22));
	return 0;
}
```

## Passaggio 2: generare la registrazione attiva

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--api-reference generated/Bindings.vs.txt
veroscript bindings validate generated/bindings.json
```

Attendersi `bindings.json`, `Bindings.g.cs` e `Bindings.vs.txt`. Compilare il sorgente di registrazione con l'SDK C# gestito e `HostApi.cs` originale, e invocare il punto di ingresso di registrazione generato prima di caricare lo script. Il catalogo descrive l'interfaccia; non fornisce callback a runtime. Un host configurato che esegue questo chiamante stampa `42` e restituisce zero.

Nell'host VM configurato, invocare questo punto di ingresso generato prima di caricare `app.vs`; `session` è la `VeroScriptSession` esistente dell'host:

```csharp
VeroScript.GeneratedBindings.VeroScriptCSharpBindings.Register(session);
```

## Passaggio 3: generare un bridge AOT

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--aot-bridge generated/Bindings.Aot.g.cs
veroscript aot --target=csharp app.vs `
	--binding-catalog generated/bindings.json `
	--output-dir generated/app --bundle-name App
```

Compilare `HostApi.cs`, `Bindings.Aot.g.cs` e tutte le unità applicazione generate nello stesso progetto .NET. Il bridge esegue chiamate gestite dirette senza `VeroScriptInterop`. Mantenere le dipendenze runtime del progetto generato; la sola generazione dei sorgenti non è un eseguibile.

Il file `generated/app/App.csproj` generato imposta `EnableDefaultCompileItems=false` ed elenca esplicitamente le proprie unità generate. Aggiungere il seguente `ItemGroup` dentro l'elemento `Project` di quel progetto, mantenendo gli elementi esistenti. I percorsi sono relativi ad `App.csproj`:

```xml
<ItemGroup>
	<Compile Include="../../HostApi.cs" />
	<Compile Include="../Bindings.Aot.g.cs" />
</ItemGroup>
```

Eseguire l'applicazione gestita dalla directory della lezione. L'output atteso è `42`, con codice di uscita zero:

```powershell
dotnet run --project generated/app/App.csproj --configuration Release
```

Usare `Bindings.Aot.g.cs` in questo progetto AOT. `Bindings.g.cs` appartiene all'host VM del passaggio 2. Rigenerare il bundle sostituisce `App.csproj`; applicare nuovamente questi input aggiuntivi dopo la rigenerazione.

## Passaggio 4: generare un unico progetto

Creare `Models/State.cs` con la dichiarazione seguente; mantenere `HostApi.cs` del passaggio 1:

```csharp
public enum HostState
{
	Ready,
	Done
}
```

```powershell
veroscript-csharp-bindgen HostApi.cs Models/State.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--aot-bridge generated/Bindings.Aot.g.cs `
	--api-reference-dir generated/api `
	--manifest generated/bindings.manifest.json
```

Passare entrambi i file insieme, quindi mantenere catalogo, registrazione, bridge, riferimenti e manifest della stessa esecuzione. Le dichiarazioni parziali o correlate vengono unite prima dell'output. I file con lo stesso nome base ricevono suffissi stabili basati sull'hash del percorso.

Se si ricompila l'applicazione AOT dopo questo passaggio di generazione di progetto, ripetere prima il comando AOT del passaggio 3 con il nuovo catalogo unificato. Aggiungere nuovamente gli input del progetto, incluso `<Compile Include="../../Models/State.cs" />`, prima di compilare. Mantenere catalogo, bridge, dichiarazioni host e applicazione generata dallo stesso insieme di input.

## Passaggio 5: verificare il confine

Confrontare nomi di funzione e firme del catalogo con il sorgente host e ispezionare il riferimento API generato. Le dichiarazioni pubbliche sono considerate per impostazione predefinita. Per selezionare i tipi contrassegnati, definire/usare `[VeroScriptBinding]` e passare `--require-attribute`; `[VeroScriptIgnore]` esclude una dichiarazione. Firme nullable, puntatori o specifiche dell'adattatore non supportate falliscono con diagnostica. Usare un wrapper esplicito invece di modificare i metadati generati per nascondere una discrepanza.

## Esercizi

1. Aggiungere una proprietà di sola lettura supportata e ispezionarne il contratto generato.
2. Definire un attributo di binding, contrassegnare un tipo e confrontare l'output con `--require-attribute`.
3. Spiegare quale host consuma la registrazione attiva e quale consuma il bridge AOT.
4. Aggiungere una firma nullable non supportata, leggere la diagnostica, quindi ripristinare l'API supportata.

[Riferimento BindGen](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/bindgen.md) · [AOT C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/aot.md) · [Conversione sorgenti C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/transpiler.md) · [Valori runtime e proprietà](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/index.md)

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/csharp/01-csharp-source-tools.md) · [de-DE](../../de-DE/csharp/01-csharp-source-tools.md) · [es-ES](../../es-ES/csharp/01-csharp-source-tools.md) · [fr-FR](../../fr-FR/csharp/01-csharp-source-tools.md) · [it-IT](01-csharp-source-tools.md) · [ja-JP](../../ja-JP/csharp/01-csharp-source-tools.md) · [ko-KR](../../ko-KR/csharp/01-csharp-source-tools.md) · [pt-BR](../../pt-BR/csharp/01-csharp-source-tools.md) · [ru-RU](../../ru-RU/csharp/01-csharp-source-tools.md) · [zh-CN](../../zh-CN/csharp/01-csharp-source-tools.md) · [zh-TW](../../zh-TW/csharp/01-csharp-source-tools.md)
