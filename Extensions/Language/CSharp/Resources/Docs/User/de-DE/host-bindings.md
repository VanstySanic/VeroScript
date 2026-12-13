# C#-Host-Bindungen

Registrieren Sie Host-Deklarationen, bevor Sie Quellcode laden, der sie verwendet. Die verwaltete API beschreibt Signaturen rekursiv mit `VeroScriptNativeType`; Callback-Annotationen oder C#-Reflexion ersetzen keine explizite VeroScript-Signatur.

## Native Typbeschreibungen

`VeroScriptNativeType` unterstützt `Void`, alle Ganzzahl- und Gleitkommatypen fester Breite, `Bool`, `String`, `HostObject`, `Enum`, Container und `Function`. Container- und Funktionstypen verwenden `TypeArguments`. Funktionsnamen an der nativen Grenze verwenden kanonische Signaturen wie `fn(int)->int`, während VeroScript-Quellcode denselben Typ als `function(int)->int` schreibt.

`VeroScriptNativeParameter` kombiniert einen Typ mit `None`, `Ref` oder `ConstRef`. Verwenden Sie `Ref` nur, wenn der Callback in den Skriptspeicher zurückschreibt.

Die Registrierungsoberfläche umfasst die kompakte `RegisterFunction`-API sowie die metadatenorientierten Methoden `RegisterHostFunction`, `RegisterAnnotation`, `RegisterHostType`, `RegisterHostMember`, `RegisterHostProtocol`, `RegisterTypeAlias`, `RegisterGenericHostTypeTemplate` und `InstantiateGenericHostType`. Registrieren Sie Deklarationen, bevor Sie Quellcode laden, der auf sie verweist.

## Funktionen und Callbacks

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

Der Callback erhält einen `VeroScriptCallContext` und einen entliehenen Rückgabewert. Verwenden Sie `GetArgument` für schreibgeschützte Argumente und `GetMutableArgument` für eine deklarierte veränderliche Referenz. `InvokeFunction` und `InvokeCallable` können aus einem Callback heraus Skriptziele aufrufen. `ArgumentCount`, `ProgramGeneration` und `GetHostThis` stellen den Callback-Kontext bereit; schreiben Sie den Rückgabewert in die bereitgestellte Ansicht und rufen Sie für einen bewussten Fehler `context.SetError(...)` auf. Verwaltete Ausnahmen werden in Callback-Fehler übersetzt.

Wenn ein verschachteltes Skript `exit(code)` aufruft, werfen `InvokeFunction` und `InvokeCallable` eine `VeroScriptExitException` mit genau diesem `ExitCode`, einschließlich Null. Die äußere Sitzung meldet dasselbe Beenden in ihrem `VeroScriptRunResult`. Das Beenden bewahrt die `ref`-Argument-Slots des verschachtelten Aufrufs.

Für umfangreichere Metadaten verwenden Sie `VeroScriptHostFunctionDefinition`, einschließlich Dokumentation, Parameternamen und -dokumentation, Annotationen, Typparametern und generischen Host-Objekt-Flags.

## Host-Typen und Member

`VeroScriptHostTypeDefinition` beschreibt Enum-, Struct- und Klassen-Host-Typen. `VeroScriptHostMemberDefinition` registriert Konstruktoren, Methoden, statische Methoden, Eigenschaften, Felder, statische Konstanten, Enum-Member und Operatoren. Member können `const`-Methoden, veränderliche Empfänger, Parametermetadaten, Annotationen und Rückgabedokumentation beschreiben.

Generische Host-Typen verwenden `VeroScriptGenericHostTypeContext`. Eine Factory erhält die konkreten Typargumente und kann Member hinzufügen oder Klon-, Gleichheits-, Hash- und Unterklassenprotokolle installieren. Protokoll-Callbacks werden von der Sitzung beibehalten. Der Factory-Kontext stellt `ArgumentCount`, `GetArgument`, `SetType`, `AddMember`, `SetProtocol` und `SetError` bereit; seine entliehenen Argumente sind nur während des Factory-Callbacks gültig.

## Abfangen (Interception) und Mutation

Ein Instanz-Interceptor erhält eine aufgelöste Methode und Argumente. Installieren Sie ihn mit `SetInstanceCallInterceptor`. Er kann `Unhandled` zurückgeben, ein Ersatzergebnis liefern, `Proceed` aufrufen oder `Failed` zurückgeben. Verwenden Sie `CallMethodBypassingInterceptor`, wenn eine Host-Operation den Interceptor umgehen muss. `VeroScriptInterceptContext` stellt `Receiver`, `ArgumentCount`, `GetTarget`, `GetArgument`, `Proceed` und `SetError` bereit; sein Empfänger und seine Argumente sind für den Callback-Bereich entliehen.

Mutations-Handler werden mit `SetMutationHandler` installiert und beobachten Feldzuweisungen sowie Container-Hinzufügungen, -Entfernungen, -Zuweisungen und -Löschungen. Mutationsansichten sind callback-gebundene entliehene Werte. Eine Benachrichtigung kann eine bereits abgeschlossene Mutation nicht rückgängig machen.

## Serialisierung und Referenzen

`RegisterExternalSerializer` installiert externe Persistenz-Callbacks. `SerializeObject` und `DeserializeObject` tauschen eine beliebige Byte-Nutzlast mit einer Kodierungsversion aus, während `ApplyClassDefaults` registrierte Standardwerte nach dem Erstellen oder Laden eines Objekts anwendet. `EnumerateObjectReferences` besucht Skript- und Host-Referenzen; entliehene Werte laufen nach jedem Besucher-Callback ab. `RetainCallable` erstellt einen eigenen Callable-Wrapper für eine Skriptfunktion oder ein Closure. Serialisierungs-Callbacks verwenden `TypeName`, `MutationVersion`, `FieldCount`, `GetField` und `SetBytes` auf der Serialisierungsseite sowie `EncodedVersion`, `GetBytes`, `AddField` und `SetError` auf der Deserialisierungsseite.

Diese Funktionen dienen der Persistenz und der Objektgraph-Verwaltung. Sie machen Paketbytes oder Host-Bibliotheken nicht vertrauenswürdig; prüfen Sie die erwartete Paketidentität und die Herkunft nativer Bibliotheken separat.

## Richtlinie für Annotationsnamen

`RegisterAnnotation` verwendet standardmäßig `VeroScriptAnnotationDefinition.CaseSensitive = true`. Setzen Sie den Wert auf `false`, um ASCII-Buchstaben im Namen einer Annotation zusammenzufalten (Case-Folding). Argumentnamen und Metadatenschlüssel bleiben exakt, und die Reflexion behält die Quellschreibweise bei. Sich überschneidende exakte und gefaltete Registrierungen schlagen fehl, ohne den Katalog zu verändern; `ExportBindingsJson()` bewahrt `caseSensitive`. Die Registrierung liefert außerdem Dokumentation für Kompilierung, Reflexion und Werkzeuge; Prozessoren werden separat installiert. Stellen Sie den Adapter zusammen mit dem passenden aktuellen nativen SDK bereit, dessen Annotationsdeskriptor das Namensrichtlinien-Feld enthält.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/host-bindings.md) · [de-DE](host-bindings.md) · [es-ES](../es-ES/host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](../it-IT/host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](../pt-BR/host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
