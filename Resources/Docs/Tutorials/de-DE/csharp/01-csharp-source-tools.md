# 01: C#-Bindungsartefakte generieren

Generieren Sie einen Bindungskatalog, eine API-Referenz, Live-Registrierungsquellcode und eine AOT-Brücke aus denselben verwalteten Deklarationen. Das semantische Frontend analysiert Quellcode zur Build-Zeit; es erstellt keine Skriptsitzung.

Verwenden Sie passende Werkzeuge `veroscript-csharp-bindgen` und `veroscript` im `PATH`, ein beschreibbares Übungsverzeichnis und ein mit dem ausgewählten SDK kompatibles .NET-Hostprojekt. Führen Sie jeden Befehl in diesem Verzeichnis aus. Die Generierung erzeugt Build-Eingaben; das Kompilieren des Hosts und das Registrieren von Callbacks sind getrennte Schritte.

Der folgende AOT-Lauf verwendet das generierte `net8.0`-Projekt. Installieren Sie ein .NET-SDK, das dieses Ziel bauen kann, sowie eine passende .NET-Runtime zur Ausführung.

## Schritt 1: Eingaben vorbereiten

Speichern Sie die Host-Deklaration als `HostApi.cs`:

```csharp
public sealed class HostApi
{
	public static int Add(int left, int right)
	{
		return left + right;
	}
}
```

Speichern Sie den Aufrufer als `app.vs`:

```VeroScript
int main()
{
	print(HostApi::Add(20, 22));
	return 0;
}
```

## Schritt 2: Live-Registrierung generieren

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--api-reference generated/Bindings.vs.txt
veroscript bindings validate generated/bindings.json
```

Erwarten Sie `bindings.json`, `Bindings.g.cs` und `Bindings.vs.txt`. Kompilieren Sie den Registrierungsquellcode mit dem verwalteten C#-SDK und der ursprünglichen `HostApi.cs` und rufen Sie den generierten Registrierungseinstieg vor dem Laden des Skripts auf. Der Katalog beschreibt die Schnittstelle; er liefert keine Laufzeit-Callbacks. Ein konfigurierter Host, der diesen Aufrufer ausführt, gibt `42` aus und kehrt mit Null zurück.

Rufen Sie im konfigurierten VM-Host diesen generierten Einstieg vor dem Laden von `app.vs` auf; `session` ist die vorhandene `VeroScriptSession` des Hosts:

```csharp
VeroScript.GeneratedBindings.VeroScriptCSharpBindings.Register(session);
```

## Schritt 3: Eine AOT-Brücke generieren

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--aot-bridge generated/Bindings.Aot.g.cs
veroscript aot --target=csharp app.vs `
	--binding-catalog generated/bindings.json `
	--output-dir generated/app --bundle-name App
```

Kompilieren Sie `HostApi.cs`, `Bindings.Aot.g.cs` und alle generierten Anwendungseinheiten im selben .NET-Projekt. Die Brücke führt direkte verwaltete Aufrufe ohne `VeroScriptInterop` aus. Behalten Sie die Laufzeitabhängigkeiten des generierten Projekts bei; Quellgenerierung allein ist noch keine ausführbare Datei.

Die generierte Datei `generated/app/App.csproj` setzt `EnableDefaultCompileItems=false` und listet ihre generierten Einheiten explizit auf. Fügen Sie die folgende `ItemGroup` innerhalb des `Project`-Elements dieses Projekts hinzu und behalten Sie die vorhandenen Einträge bei. Pfade sind relativ zu `App.csproj`:

```xml
<ItemGroup>
	<Compile Include="../../HostApi.cs" />
	<Compile Include="../Bindings.Aot.g.cs" />
</ItemGroup>
```

Führen Sie die verwaltete Anwendung aus dem Übungsverzeichnis aus. Die erwartete Ausgabe ist `42` mit Exit-Code Null:

```powershell
dotnet run --project generated/app/App.csproj --configuration Release
```

Verwenden Sie `Bindings.Aot.g.cs` in diesem AOT-Projekt. `Bindings.g.cs` gehört zum VM-Host aus Schritt 2. Ein erneutes Generieren des Bündels ersetzt `App.csproj`; fügen Sie diese zusätzlichen Eingaben nach der Neugenerierung erneut hinzu.

## Schritt 4: Ein Projekt generieren

Erstellen Sie `Models/State.cs` mit der folgenden Deklaration und behalten Sie `HostApi.cs` aus Schritt 1 bei:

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

Übergeben Sie beide Dateien gemeinsam und behalten Sie Katalog, Registrierung, Brücke, Referenzen und Manifest aus demselben Lauf zusammen. Partielle bzw. zusammengehörige Deklarationen werden vor der Ausgabe zusammengeführt. Dateien mit gleichem Stammnamen erhalten stabile Pfad-Hash-Suffixe.

Wenn Sie die AOT-Anwendung nach diesem Projektgenerierungsschritt neu bauen, wiederholen Sie zuerst den AOT-Befehl aus Schritt 3 mit dem neuen zusammengeführten Katalog. Fügen Sie seine Projekteingaben erneut hinzu, einschließlich `<Compile Include="../../Models/State.cs" />`, bevor Sie bauen. Halten Sie Katalog, Brücke, Host-Deklarationen und generierte Anwendung aus demselben Eingabesatz zusammen.

## Schritt 5: Die Grenze prüfen

Vergleichen Sie Funktionsnamen und Signaturen des Katalogs mit dem Host-Quellcode und prüfen Sie die generierte API-Referenz. Öffentliche Deklarationen werden standardmäßig berücksichtigt. Um markierte Typen auszuwählen, definieren bzw. verwenden Sie `[VeroScriptBinding]` und übergeben `--require-attribute`; `[VeroScriptIgnore]` schließt eine Deklaration aus. Nicht unterstützte Nullable-, Zeiger- oder adapterspezifische Signaturen schlagen mit Diagnosen fehl. Verwenden Sie einen expliziten Wrapper, statt generierte Metadaten zu bearbeiten, um eine Abweichung zu verbergen.

## Übungen

1. Fügen Sie eine unterstützte schreibgeschützte Eigenschaft hinzu und prüfen Sie ihren generierten Vertrag.
2. Definieren Sie ein Bindungsattribut, markieren Sie einen Typ und vergleichen Sie die Ausgabe mit `--require-attribute`.
3. Erklären Sie, welcher Host die Live-Registrierung und welcher die AOT-Brücke verwendet.
4. Fügen Sie eine nicht unterstützte Nullable-Signatur hinzu, lesen Sie die Diagnose und stellen Sie anschließend die unterstützte API wieder her.

[BindGen-Referenz](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/bindgen.md) · [C#-AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/aot.md) · [C#-Quellkonvertierung](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/transpiler.md) · [Laufzeitwerte und Eigentümerschaft](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/index.md)

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/csharp/01-csharp-source-tools.md) · [de-DE](01-csharp-source-tools.md) · [es-ES](../../es-ES/csharp/01-csharp-source-tools.md) · [fr-FR](../../fr-FR/csharp/01-csharp-source-tools.md) · [it-IT](../../it-IT/csharp/01-csharp-source-tools.md) · [ja-JP](../../ja-JP/csharp/01-csharp-source-tools.md) · [ko-KR](../../ko-KR/csharp/01-csharp-source-tools.md) · [pt-BR](../../pt-BR/csharp/01-csharp-source-tools.md) · [ru-RU](../../ru-RU/csharp/01-csharp-source-tools.md) · [zh-CN](../../zh-CN/csharp/01-csharp-source-tools.md) · [zh-TW](../../zh-TW/csharp/01-csharp-source-tools.md)
