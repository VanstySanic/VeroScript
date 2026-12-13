# C#-SDK

`VeroScriptCSharp` ist der NativeAOT-freundliche .NET-Adapter für die stabile VeroScript-Interop-C-ABI. Er stellt verwaltete Sitzungen, Werte, Callbacks, Host-Bindungen, Pakete, Reflexion, Lokalisierung und JIT-Diagnosen bereit, ohne Compiler oder VM zu duplizieren.

Das verwaltete Paket zielt auf Anwendungen mit .NET 8 oder .NET 9. Die native Bibliothek `VeroScriptInterop` ist eine separate vertrauenswürdige Bereitstellungseingabe und muss zur Prozessarchitektur passen. VeroScript-Quellcode und -Pakete hängen nicht von C# oder .NET ab.

Die aktuelle Interop-ABI ist `0x00000102` (ABI 0.1.2). Der verwaltete Adapter erfordert eine exakte Übereinstimmung der ABI-Version. Prüfen Sie `VeroScriptRuntime.AbiVersion`, bevor Sie eine Sitzung erstellen, und stellen Sie das verwaltete Paket und die native Interop-Bibliothek aus zueinander passenden Releases bereit.

## Minimaler Host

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

`VeroScriptSessionOptions.Print` empfängt Ausgabezeilen des Skripts und `VeroScriptSessionOptions.Diagnostic` empfängt Diagnosezeilen. Beide sind optional. Siehe [Callback-Lebensdauer bei der Freigabe](session.md#session-disposal).

## Dokumentationsübersicht

- [Sitzungen und Laufzeit](session.md): Bereitstellung, Konfiguration, Ausführung, Diagnosen, JIT-Richtlinie und Threading.
- [Werte und Besitzmodell](values.md): Skalare Werte, Container, entliehene Callback-Ansichten und Callables.
- [Host-Bindungen](host-bindings.md): Native Typen, Funktionen, Klassen, Protokolle, Abfangen und Mutations-Callbacks.
- [Pakete, Reflexion und Lokalisierung](packages.md): Paketübertragung, Vertrauensgrenzen, Metadaten, Serialisierung und Kataloge.
- [C# AOT](aot.md): Generierter C#-Quellcode, deterministische Bündel, NativeAOT-Bereitstellung und nicht unterstützte Konstrukte.
- [C#-Frontend](frontend.md): Roslyn-gestützte semantische Deklarationen und Typabbildung.
- [C# BindGen](bindgen.md): Binding Catalogs, Live-Registrierungsquellcode, API-Referenzen und AOT-Brücken.
- [C#-Transpiler](transpiler.md): Semantische Konvertierung der unterstützten C#-Teilmenge in VeroScript-Quellcode.

Verwenden Sie die Sprachreferenz für die VeroScript-Syntax. Dieses Modul dokumentiert die verwaltete C#-Grenze und die durch die Interop-ABI vorgegebenen Lebensdauerregeln.

- [Android und iOS / MAUI](mobile.md)

## Verwalteter Speicher

Die geladene Laufzeit muss `VeroScriptCapabilities.Memory` ankündigen; ältere kompatible Laufzeiten werfen `NotSupportedException` vor nativen Aufrufen oder dem Pinnen. Verwenden Sie `context.Memory` in Callbacks und `session.Memory` im Leerlauf. Benutzerdefinierte `Memory<byte>`-Manager müssen `Pin` unterstützen und `Unpin` auf dem endgültig freigebenden Thread erlauben; eine fehlgeschlagene Registrierung gibt das Pinning frei.

Callback-Speicheroperationen und `GetArgumentAddress` müssen auf dem verwalteten Thread des Callbacks laufen; Thread-übergreifender Zugriff meldet `WrongThread`. Ein Lease darf nach dem Ende seiner Verwendung auf einem anderen Thread freigegeben werden.

Host-API: `session.Memory` / `SetMemoryLimits`. Siehe die Referenz zu [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md) für Besitzmodell, Kontingente, Ablauf von Ansichten und Leases.

- [Verwalteter Speicher vom Host aus](memory.md)

## Diagnosesprache der Quellcode-Werkzeuge

Das C#-Frontend sowie die Werkzeuge C# BindGen und Transpiler geben ihre eigene Hilfe und Diagnosen derzeit auf Englisch aus; Roslyn-Diagnosen werden mit invarianter Kultur erfasst. Die BindGen-/Transpiler-CLIs akzeptieren kein `--lang`. `--language-version` wählt die C#-Syntaxversion, nicht die Anzeigesprache. Die über `VeroScriptRuntime.CurrentLanguage` konfigurierte Diagnosesprache der nativen Laufzeit ist eine separate Einstellung.

## variant

Siehe [Interop-SDK — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#exported-value-lifetime).

```csharp
using var payload = new VeroScriptValue();
payload.Set(42);
using var box = session.CreateVariant("int", payload);
string type = box.VariantTypeName;
using var extracted = box.GetVariantValue();
```

Laden Sie eine Anwendung mit `VeroScriptSession.LoadApplication(absolutePath, optionsJson)` und prüfen Sie das Ergebnis, bevor Sie `Run()` aufrufen. Pfade in den Host-Optionen müssen absolut sein. Folgen Sie dem [Anwendungsladevertrag](../../../../../../../VeroScriptApplication/Resources/Docs/User/de-DE/index.md) für Umgebung, Signatur und Vertrauenskonfiguration.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
