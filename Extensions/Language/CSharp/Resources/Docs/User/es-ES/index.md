# SDK de C#

`VeroScriptCSharp` es el adaptador .NET compatible con NativeAOT para la ABI C estable de VeroScript Interop. Proporciona sesiones administradas, valores, callbacks, enlaces del host, paquetes, reflexión, localización y diagnósticos del JIT sin duplicar el compilador ni la VM.

El paquete administrado está dirigido a aplicaciones que utilizan .NET 8 o .NET 9. La biblioteca nativa `VeroScriptInterop` es una entrada de despliegue de confianza independiente y debe coincidir con la arquitectura del proceso. El código fuente y los paquetes de VeroScript no dependen de C# ni de .NET.

La ABI de Interop actual es `0x00000102` (ABI 0.1.2). El adaptador administrado requiere una coincidencia exacta de la versión de ABI. Comprueba `VeroScriptRuntime.AbiVersion` antes de crear una sesión y despliega el paquete administrado y la biblioteca nativa de Interop desde versiones coincidentes.

## Host mínimo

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

`VeroScriptSessionOptions.Print` recibe las líneas de salida del script y `VeroScriptSessionOptions.Diagnostic` recibe las líneas de diagnóstico. Ambos son opcionales. Consulta [ciclo de vida de callbacks durante la liberación](session.md#session-disposal).

## Mapa de documentación

- [Sesiones y tiempo de ejecución](session.md): despliegue, configuración, ejecución, diagnósticos, política JIT y concurrencia.
- [Valores y propiedad](values.md): valores escalares, contenedores, vistas prestadas en callbacks e invocables.
- [Enlaces del host](host-bindings.md): tipos nativos, funciones, clases, protocolos, interceptación y callbacks de mutación.
- [Paquetes, reflexión y localización](packages.md): transferencia de paquetes, límites de confianza, metadatos, serialización y catálogos.
- [C# AOT](aot.md): código fuente C# generado, paquetes fuente deterministas, despliegue NativeAOT y construcciones no admitidas.
- [Frontend de C#](frontend.md): declaraciones semánticas respaldadas por Roslyn y mapeo de tipos.
- [C# BindGen](bindgen.md): catálogos de enlaces (Binding Catalogs), código fuente de registro en vivo, referencias de API y puentes AOT.
- [Transpilador de C#](transpiler.md): conversión semántica del subconjunto de C# admitido a código fuente VeroScript.

Usa la referencia del lenguaje para la sintaxis de VeroScript. Este módulo documenta la frontera administrada de C# y las reglas de ciclo de vida impuestas por la ABI de Interop.

- [Android e iOS / MAUI](mobile.md)

## Memoria administrada

El tiempo de ejecución cargado debe anunciar `VeroScriptCapabilities.Memory`; los tiempos de ejecución compatibles más antiguos lanzan `NotSupportedException` antes de realizar llamadas nativas o fijar memoria. Usa `context.Memory` en callbacks y `session.Memory` en estado inactivo. Los administradores personalizados de `Memory<byte>` deben admitir `Pin` y permitir `Unpin` en el hilo que realiza la liberación final; un fallo en el registro libera el fijado.

Las operaciones de memoria en callbacks y `GetArgumentAddress` deben ejecutarse en el hilo administrado del callback; el acceso entre hilos informa `WrongThread`. Una concesión puede liberarse en otro hilo una vez concluido su uso.

API del host: `session.Memory` / `SetMemoryLimits`. Consulta la referencia de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md) para propiedad, cuotas, expiración de vistas y concesiones.

- [Memoria administrada desde el host](memory.md)

## Idioma de diagnósticos de las herramientas de código fuente

El frontend de C# y las herramientas C# BindGen/Transpiler actualmente emiten su ayuda y sus diagnósticos en inglés; los diagnósticos de Roslyn se capturan con cultura invariante. Las CLI de BindGen/Transpiler no aceptan `--lang`. `--language-version` selecciona la versión de sintaxis de C#, no el idioma de visualización. El idioma de los diagnósticos nativos del tiempo de ejecución configurado mediante `VeroScriptRuntime.CurrentLanguage` es un ajuste independiente.

## variant

Consulta [SDK de Interop — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#exported-value-lifetime).

```csharp
using var payload = new VeroScriptValue();
payload.Set(42);
using var box = session.CreateVariant("int", payload);
string type = box.VariantTypeName;
using var extracted = box.GetVariantValue();
```

Carga una aplicación con `VeroScriptSession.LoadApplication(absolutePath, optionsJson)` y comprueba su resultado antes de llamar a `Run()`. Las rutas en las opciones del host deben ser absolutas. Sigue el [contrato de carga de aplicaciones](../../../../../../../VeroScriptApplication/Resources/Docs/User/es-ES/index.md) para la configuración del entorno, firmas y confianza.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
