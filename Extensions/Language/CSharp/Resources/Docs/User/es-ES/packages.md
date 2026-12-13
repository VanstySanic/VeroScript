# Paquetes, reflexión y localización en C#

## Propiedad y confianza de paquetes

Consulta [SDK de Interop — Paquetes y recarga en caliente](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#package-container-format).

`VeroScriptPackage` analiza un paquete de aplicación o biblioteca y expone su tipo, nombre, versión, metadatos y bytes firmados canónicos. `GetMetadata()` devuelve registros de metadatos propietarios, `HasCompiledModule` indica si el paquete analizado aún puede transferir su módulo compilado y `GetCanonicalSignedBytes()` devuelve los bytes cubiertos por la firma del editor. El análisis valida el formato del contenedor, no la autenticidad del editor:

```CSharp
using var package = VeroScriptPackage.Read(packageBytes);
Console.WriteLine(package.Name);
Console.WriteLine(package.GetCanonicalSignedBytes().Length);

var loaded = session.LoadPackage(package);
```

Una llamada exitosa a `LoadPackage` o `ReloadPackage` transfiere el módulo compilado a la sesión. Los metadatos del paquete y los bytes canónicos siguen siendo legibles, pero la misma instancia del paquete no puede transferir su módulo compilado una segunda vez. Vuelve a analizar los bytes originales cuando se necesite otra transferencia. Verifica la firma del editor sobre `GetCanonicalSignedBytes()` antes de cargar un paquete que no sea de confianza.

`BuildPackageFile` devuelve los bytes del paquete y un `VeroScriptRunResult`. Las opciones del paquete controlan el tipo de aplicación/biblioteca, el nombre, la versión, los metadatos y si se elimina la información de depuración.

## JSON de reflexión y de enlaces

`ExportReflectionJson()` devuelve metadatos de los módulos de script cargados. `ExportBindingsJson()` devuelve metadatos de los enlaces del host registrados. Estos documentos JSON están pensados para herramientas e inspección; no reemplazan la API administrada tipada de registro.

Los datos de reflexión pueden incluir información de módulos, tipos, campos, métodos, funciones, variables globales, enumeraciones y anotaciones. Los descriptores de enlaces usan argumentos de tipo recursivos; no infieras los tipos de clave/valor de un contenedor a partir de un nombre de visualización heredado.

## Localización

`VeroScriptRuntime.CurrentLanguage` selecciona el idioma de los diagnósticos para todo el proceso. Usa `GetAvailableLanguagesJson()` para poblar un selector de idioma y carga o fusiona catálogos mediante `VeroScriptRuntime.LoadCatalogDirectory` o `VeroScriptRuntime.MergeCatalogDirectory`. El primero reemplaza la raíz de catálogos; el segundo fusiona catálogos de aplicación y puede opcionalmente sobrescribir entradas existentes. Los diagnósticos del tiempo de ejecución conservan identificadores de mensaje estables y argumentos de marcadores de posición; `FormatDiagnostic` usa el catálogo seleccionado para producir el texto mostrado.

```CSharp
using System.Text.Json;

foreach (var language in JsonSerializer.Deserialize<string[]>(
	VeroScriptRuntime.GetAvailableLanguagesJson()) ?? [])
	Console.WriteLine(language);
VeroScriptRuntime.CurrentLanguage = "fr-FR";
```

Cambiar el idioma es seguro entre hilos en el tiempo de ejecución nativo, pero un host debe definir cuándo se permite un cambio de idioma a nivel de proceso para que el trabajo concurrente de la interfaz de usuario no mezcle idiomas. Las comprobaciones de argumentos o de ciclo de vida del SDK pueden lanzar excepciones en inglés; la selección de idioma se aplica a los diagnósticos del tiempo de ejecución.

## Capacidades y compatibilidad

Comprueba `VeroScriptRuntime.Capabilities` antes de usar paquetes opcionales, recarga en caliente, enlaces, reflexión, interceptación, callbacks de mutación, enumeración de contenedores, invocables retenidos, tipos genéricos del host, serialización, gobierno de ejecución o diagnósticos del JIT. El gobierno de ejecución cubre los límites cooperativos de instrucciones y tiempo, la cancelación y la política de capacidades de la biblioteca estándar. `VeroScriptRuntime.AbiVersion` debe coincidir exactamente con la ABI del adaptador `0x00000102` (0.1.2). Despliega el paquete administrado, la biblioteca nativa de Interop y los catálogos del tiempo de ejecución desde versiones coincidentes.

Consulta [Valores y propiedad en C# — Valores prestados e invocables](values.md#managed-call-lifetime).

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
