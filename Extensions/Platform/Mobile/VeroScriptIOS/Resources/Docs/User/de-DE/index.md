# iOS — Experimentelle mobile Einbettung

Das experimentelle statische XCFramework unterstützt iOS 15+, Geräte-`arm64` sowie Simulator-`arm64`/`x86_64`. Importieren Sie `VeroScriptIOS` und verlinken Sie Foundation/libc++; betten Sie es nicht als dynamisches Framework ein. Bewahren Sie die Verzeichnishierarchie `assets/stdlib` im App-Bundle und prüfen Sie Ressourcen-URLs. `VSMConfiguration` kopiert Einstellungen und `sourceResources`; erstellen Sie die Engine für Aktualisierungen neu. Verwenden Sie absolute Dateibezeichner passend zu den Importen sowie einen schreibbaren, der App gehörenden Cache – niemals das schreibgeschützte Bundle. Führen Sie Aufrufe auf einer Worker-Queue aus; ARC muss die Engine über Ausführung und Abbruch hinweg am Leben halten. Jeder Aufruf erzeugt einen frischen Zustand; brechen Sie laufende Aufrufe ab und warten Sie auf deren Abschluss, bevor Sie die Engine freigeben. `outputUTF8`/`diagnosticsUTF8` sind `NSData`, bewahren NUL-Bytes und können bei Kürzung mitten in einem Zeichen enden. Dieses SDK bleibt experimentell. Prüfen Sie die Integration Ihrer Anwendung auf den vorgesehenen Simulatoren und physischen Geräten vor der Auslieferung.

[Experimentelle mobile Einbettung](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md)

## Explizite mobile Lokalisierung

[Explizite mobile Lokalisierung](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md)

## Verwaltete Byte-Speicherlimits

`VSMConfiguration.maxBufferBytes` begrenzt einen einzelnen verwalteten Byte-Puffer; `VSMConfiguration.maxRetainedBytes` begrenzt den einbehaltenen zugrunde liegenden Speicher. Die Standardwerte betragen 16 MiB beziehungsweise 32 MiB; Null deaktiviert das jeweilige Limit. Setzen Sie diese Werte vor dem Erstellen von `VSMEngine`; die Engine kopiert ihre Konfiguration.

## Gesteuerte native Ausführung und statisches AOT

Siehe [Experimentelle mobile Einbettung — Gesteuerte native Ausführung und statisches AOT](../../../../../VeroScriptMobile/Resources/Docs/User/de-DE/index.md#mobile-jit-selection).

Siehe [Experimentelle mobile Einbettung — Gesteuerte native Ausführung und statisches AOT](../../../../../VeroScriptMobile/Resources/Docs/User/de-DE/index.md#mobile-core-aot).

<a id="ios-native-selection"></a>

Erstellen Sie unter iOS ein Programm über `VSMAotProgram.programWithFactory:error:` und konfigurieren Sie `VSMConfiguration.aotPrograms` / `aotProgramId`; führen Sie das generierte Paket mit `executePackage` aus. Kataloge behalten ihre Programme; der Einstiegscode muss statisch gelinkt bleiben, und IDs enthalten niemals Funktionsadressen. `VSMAotProgramFactory` erhält Nicht-Null-Ausgabezeiger, deren Programm- oder Fehlerzeiger selbst Null sein können. Die Factory meldet `vs_interop_status`; die Objective-C-Methode gibt ein nullbares Programm zurück und kann über den optionalen Fehlerparameter ein `NSError` liefern. Prüfen Sie das zurückgegebene Programm vor der Verwendung; ist es `nil`, werten Sie das `NSError` aus, sofern ein Fehlerausgabeparameter übergeben wurde.

## Bundle-Ressourcen und Ausführung

<a id="ios-application-resources"></a>

Verwenden Sie für eine kompilierte Anwendung die passende Desktop-CLI, um den öffentlichen `.vsapp`-Container zu erzeugen. Bündeln Sie ihn mit der App und übergeben Sie seine Bytes als `NSData` auf der Worker-Queue an `executePackage:fileLabel:error:`. Verwenden Sie einen absoluten Dateibezeichner. Siehe [Pakete und Distribution](../../../../../../../../VeroScriptCli/Resources/Docs/User/de-DE/packages.md).

Verlinken Sie das statische `VeroScriptIOS.xcframework` mit Foundation/libc++; sein Modul stellt für C-ABI-Konsumenten zudem `VeroScriptInterop.h` bereit. Kopieren Sie die Standardbibliothek, ohne deren Verzeichnisstruktur abzuflachen. Im Beispiel ist `stdlibURL` die geprüfte URL dieses bereitgestellten Verzeichnisses und `cacheURL` ein vorhandenes, schreibbares, der App gehörendes Verzeichnis. Führen Sie den Aufruf auf einer Host-Worker-Queue aus. Die Engine kopiert die Konfiguration einschließlich `sourceResources`; absolute virtuelle Bezeichner müssen mit den Importen übereinstimmen. Erstellen Sie die Engine neu, wenn sich Ressourcen ändern.

```objc
@import VeroScriptIOS;

// Call on a host worker queue after validating both URLs.
static VSMExecutionResult* RunExample(NSURL* stdlibURL, NSURL* cacheURL, NSError** error)
{
	VSMConfiguration* config = [VSMConfiguration new];
	config.stdlibDirectory = stdlibURL.path;
	config.cacheDirectory = cacheURL.path;
	VSMEngine* engine = [[VSMEngine alloc] initWithConfiguration:config error:error];
	if (!engine)
	{
		return nil;
	}
	NSData* source = [@"void main(){print(42);}" dataUsingEncoding:NSUTF8StringEncoding];
	return [engine executeSource:source fileLabel:@"/veroscript/scripts/main.vs" error:error];
}
```

Für diesen Quellcode hat ein erfolgreiches Ergebnis `success == YES`, den Exit-Code `0` und die `outputUTF8`-Bytes `0x34 0x32 0x0A`. Ein `nil`-Ergebnis ist ein API-Fehler: werten Sie bei Anforderung das `NSError` aus. Ein Nicht-`nil`-Ergebnis mit `success == NO` enthält Skriptdiagnosen beziehungsweise Fehlerinformationen. Behalten Sie die Ausgabe als `NSData` bei, wenn die Erhaltung von NUL-Bytes oder eines abgeschnittenen UTF-8-Suffixes wichtig ist. Diese Beispiele beschreiben das erwartete Verhalten und ersetzen keine Anwendungsabnahme.

## Optionale P2P-, DataChannel- und Mobile-GUI-SDKs

- **P2P & DataChannel (`MOBILE-01`)**: Das optionale iOS-P2P/DataChannel-Mobile-SDK liefert ein statisches 3-Slice-XCFramework (`arm64` Gerät, `arm64` Simulator, `x86_64` Simulator), das mit `VeroScriptIOS` und der Bytecode-VM kompatibel ist.
- **Mobile GUI / RmlUi / SDL3 App (`MOBILE-03`)**: iOS-GUI-Apps integrieren die mobilen RmlUi/SDL3-Slices über das Host-Target `VeroScriptIOSGuiApp`. Cross-Build-Validierung, iOS-Simulator-Ausführung und Ausführung auf physischen Geräten werden getrennt nachverfolgt (`MOBILE-02`).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
