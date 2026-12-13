# iOS — Integración móvil experimental

El XCFramework estático experimental apunta a iOS 15+, arm64 de dispositivo y arm64/x86_64 de simulador. Importa `VeroScriptIOS` y enlaza Foundation/libc++; no lo integres como un framework dinámico. Conserva la jerarquía `assets/stdlib` en el paquete de la aplicación y comprueba las URL de recursos. `VSMConfiguration` copia los ajustes y `sourceResources`; vuelve a crear el motor para aplicar actualizaciones. Usa etiquetas de archivo absolutas que coincidan con las importaciones y una caché escribible propiedad de la aplicación, nunca el paquete de solo lectura. Ejecuta en una cola de trabajo; ARC debe mantener el motor vivo durante la ejecución y la cancelación. Cada llamada crea un estado nuevo; cancela y espera a que finalice antes de liberarlo. `outputUTF8`/`diagnosticsUTF8` son `NSData`, preservan NUL y pueden terminar a mitad de un carácter si se truncan. Este SDK sigue siendo experimental. Verifica la integración de tu aplicación en los simuladores y dispositivos físicos previstos antes del despliegue.

[Integración móvil experimental](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md)

## Localización móvil explícita

[Localización móvil explícita](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md)

## Límites de almacenamiento de bytes gestionado

`VSMConfiguration.maxBufferBytes` limita un único búfer de bytes gestionado; `VSMConfiguration.maxRetainedBytes` limita el almacenamiento de respaldo retenido. Sus valores predeterminados son 16 MiB y 32 MiB respectivamente; cero deshabilita el límite correspondiente. Establécelos antes de crear `VSMEngine`; el motor copia su configuración.

## Ejecución nativa controlada y AOT estático

Consulta [Integración móvil experimental — Ejecución nativa controlada y AOT estático](../../../../../VeroScriptMobile/Resources/Docs/User/es-ES/index.md#mobile-jit-selection).

Consulta [Integración móvil experimental — Ejecución nativa controlada y AOT estático](../../../../../VeroScriptMobile/Resources/Docs/User/es-ES/index.md#mobile-core-aot).

<a id="ios-native-selection"></a>

En iOS, crea un programa mediante `VSMAotProgram.programWithFactory:error:` y configura `VSMConfiguration.aotPrograms` / `aotProgramId`; ejecuta el paquete generado con `executePackage`. Los catálogos retienen sus programas; el código de entrada debe permanecer enlazado estáticamente, y los ID nunca contienen direcciones de función. `VSMAotProgramFactory` recibe punteros de salida no nulos cuyos valores apuntados de programa/error pueden ser nulos. La fábrica informa `vs_interop_status`; el método de Objective-C devuelve un programa anulable y puede proporcionar un NSError a través del parámetro opcional de error. Comprueba el programa devuelto antes de usarlo; si es nil, inspecciona el NSError cuando se haya proporcionado una salida de error.

## Recursos del paquete y ejecución

<a id="ios-application-resources"></a>

Para una aplicación compilada, usa la CLI de escritorio correspondiente para crear el contenedor público `.vsapp`. Inclúyelo en el paquete de la aplicación y pasa sus bytes como `NSData` a `executePackage:fileLabel:error:` en la cola de trabajo. Usa una etiqueta de archivo absoluta. Consulta [Paquetes y distribución](../../../../../../../../VeroScriptCli/Resources/Docs/User/es-ES/packages.md).

Enlaza el `VeroScriptIOS.xcframework` estático con Foundation/libc++; su módulo también expone `VeroScriptInterop.h` para consumidores de la ABI de C. Copia la biblioteca estándar sin aplanar sus directorios. En el ejemplo, `stdlibURL` es la URL verificada de ese directorio desplegado y `cacheURL` es un directorio existente, escribible y propiedad de la aplicación. Llama desde una cola de trabajo del host. El motor copia la configuración, incluido `sourceResources`; las etiquetas virtuales absolutas deben coincidir con las importaciones. Vuelve a crear el motor cuando cambien los recursos.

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

Para este código fuente, un resultado correcto tiene `success == YES`, código de salida 0 y bytes `outputUTF8` `0x34 0x32 0x0A`. Un resultado nil es un fallo de API: inspecciona el NSError cuando se solicite. Un resultado no nil con `success == NO` transporta diagnósticos o información de error del script. Mantén la salida como NSData cuando importe preservar NUL o un sufijo UTF-8 truncado. Estos ejemplos describen el comportamiento esperado y no sustituyen la aceptación de la aplicación.

## SDK opcionales de P2P, DataChannel y GUI móvil

- **P2P y DataChannel (`MOBILE-01`)**: el SDK móvil opcional de P2P/DataChannel para iOS incluye un XCFramework estático de 3 porciones (`arm64` de dispositivo, `arm64` de simulador, `x86_64` de simulador) compatible con `VeroScriptIOS` y la VM de bytecode.
- **Aplicación GUI móvil / RmlUi / SDL3 (`MOBILE-03`)**: las aplicaciones GUI de iOS integran las porciones móviles de RmlUi/SDL3 mediante el destino host `VeroScriptIOSGuiApp`. La validación de compilación cruzada, la ejecución en simulador de iOS y la ejecución en dispositivo físico se rastrean por separado (`MOBILE-02`).

<!-- docs-navigation -->

---

[Documentación para usuarios](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
